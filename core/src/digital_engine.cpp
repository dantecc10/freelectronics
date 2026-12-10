// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronic/digital_engine.hpp"

#include "freelectronic/netlist.hpp"

#include <algorithm>
#include <set>

namespace freelectronic {
namespace {

enum class GateKind { Not, And, Or, Xor, Nand, Nor, Unknown };

GateKind kind_of(std::string_view type) {
    if (type == "logic.not") return GateKind::Not;
    if (type == "logic.and") return GateKind::And;
    if (type == "logic.or") return GateKind::Or;
    if (type == "logic.xor") return GateKind::Xor;
    if (type == "logic.nand") return GateKind::Nand;
    if (type == "logic.nor") return GateKind::Nor;
    return GateKind::Unknown;
}

bool evaluate(GateKind kind, bool a, bool b) {
    switch (kind) {
        case GateKind::Not:  return !a;
        case GateKind::And:  return a && b;
        case GateKind::Or:   return a || b;
        case GateKind::Xor:  return a != b;
        case GateKind::Nand: return !(a && b);
        case GateKind::Nor:  return !(a || b);
        case GateKind::Unknown: return false;
    }
    return false;
}

}  // namespace

bool is_logic_gate(std::string_view type) {
    return kind_of(type) != GateKind::Unknown;
}

DigitalEngine::DigitalEngine(Circuit circuit) : circuit_(std::move(circuit)) {}

DigitalEngine::Result DigitalEngine::run(double step_s) const {
    Result result;
    if (step_s <= 0.0) {
        result.error = "step_s debe ser positivo";
        return result;
    }

    for (const auto& error : circuit_.validate()) {
        result.error = error;
        return result;
    }

    // Entradas: fuentes DC con voltage >= 2.5 V se consideran nivel alto.
    std::map<std::string, bool> levels;
    for (const auto& component : circuit_.components) {
        if (component.type != "dc_source" && component.type != "voltage_source") {
            continue;
        }
        const auto net = circuit_.net_of_pin(PinRef{component.id, "pos"});
        if (net == nullptr) {
            continue;
        }
        const double voltage = component.params.value("voltage", 0.0);
        levels[net->name] = voltage >= 2.5;
    }

    struct GateSpec {
        std::string out_net;
        std::string a_net;
        std::string b_net;
        GateKind kind;
    };
    std::vector<GateSpec> gates;
    for (const auto& component : circuit_.components) {
        const GateKind kind = kind_of(component.type);
        if (kind == GateKind::Unknown) {
            continue;
        }
        const auto out = circuit_.net_of_pin(PinRef{component.id, "y"});
        const auto a = circuit_.net_of_pin(PinRef{component.id, "a"});
        const auto b = circuit_.net_of_pin(PinRef{component.id, "b"});
        if (out == nullptr || a == nullptr || (kind != GateKind::Not && b == nullptr)) {
            result.error = "compuerta '" + component.id + "' con pines sin conectar";
            return result;
        }
        gates.push_back(GateSpec{out->name, a->name,
                                 b != nullptr ? b->name : std::string{}, kind});
    }
    if (gates.empty()) {
        result.error = "el circuito no contiene compuertas lógicas";
        return result;
    }

    // Punto fijo: las salidas se recalculan hasta que ningún nivel cambia.
    constexpr std::size_t kMaxIterations = 1000;
    for (result.iterations = 0; result.iterations < kMaxIterations; ++result.iterations) {
        bool changed = false;
        for (const auto& gate : gates) {
            const bool a = levels.contains(gate.a_net) && levels.at(gate.a_net);
            const bool b = gate.b_net.empty()
                ? false : (levels.contains(gate.b_net) && levels.at(gate.b_net));
            const bool value = evaluate(gate.kind, a, b);
            const auto it = levels.find(gate.out_net);
            if (it == levels.end()) {
                levels[gate.out_net] = value;
                changed = true;
            } else if (it->second != value) {
                it->second = value;
                changed = true;
            }
        }
        if (!changed) {
            break;
        }
    }
    if (result.iterations == kMaxIterations) {
        result.error = "la red lógica no converge (posible oscilación)";
        return result;
    }

    result.levels = levels;
    result.ok = true;

    // Se exponen como vectores SPICE sintéticos para reutilizar probe_read.
    result.simulation.ok = true;
    result.simulation.message = "simulación lógica completada";
    result.simulation.requested_stop_s = step_s;
    result.simulation.final_time_s = step_s;
    result.simulation.vectors["time"] = {0.0, step_s};
    for (const auto& [net, level] : levels) {
        const std::string node = node_name(net);
        if (node == "0") {
            continue;
        }
        const double voltage = level ? 5.0 : 0.0;
        result.simulation.vectors["v(" + node + ")"] = {voltage, voltage};
    }
    return result;
}

}  // namespace freelectronic
