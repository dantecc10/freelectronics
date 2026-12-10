// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics/digital_engine.hpp"

#include "freelectronics/netlist.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <queue>
#include <set>
#include <tuple>
#include <utility>

namespace freelectronics {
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

double scheduled_time(const Json& entry) {
    if (entry.contains("t_s") && entry.at("t_s").is_number()) {
        return entry.at("t_s").get<double>();
    }
    if (entry.contains("t_ms") && entry.at("t_ms").is_number()) {
        return entry.at("t_ms").get<double>() * 1e-3;
    }
    if (entry.contains("t_us") && entry.at("t_us").is_number()) {
        return entry.at("t_us").get<double>() * 1e-6;
    }
    if (entry.contains("t_ns") && entry.at("t_ns").is_number()) {
        return entry.at("t_ns").get<double>() * 1e-9;
    }
    return 0.0;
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

struct NetEvent {
    double time = 0.0;
    std::uint64_t sequence = 0;
    std::string net;
    bool level = false;
};

struct LaterEvent {
    bool operator()(const NetEvent& lhs, const NetEvent& rhs) const {
        return std::tie(lhs.time, lhs.sequence) > std::tie(rhs.time, rhs.sequence);
    }
};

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

std::pair<double, double> DigitalEngine::voltage_levels() const {
    return circuit_.sim_settings.logic_family == "TTL_5V"
        ? std::pair<double, double>{3.5, 0.2}
        : std::pair<double, double>{5.0, 0.0};
}

DigitalEngine::TimedResult DigitalEngine::run_timed(double duration_s, double step_s) const {
    TimedResult result;
    result.duration_s = duration_s;
    if (duration_s <= 0.0) {
        result.error = "duration_s debe ser positivo";
        return result;
    }
    for (const auto& error : circuit_.validate()) {
        result.error = error;
        return result;
    }

    const bool ttl = circuit_.sim_settings.logic_family == "TTL_5V";
    const double input_threshold = ttl ? 1.4 : 2.5;
    const double delay_default_ns = ttl ? 10.0 : 50.0;

    struct GateSpec {
        std::string out;
        std::string a;
        std::string b;
        GateKind kind;
        double delay_s;
    };
    std::vector<GateSpec> gates;
    std::map<std::string, std::vector<std::size_t>> readers;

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
        const double delay_s = component.params.value("delay_ns", delay_default_ns) * 1e-9;
        gates.push_back(GateSpec{out->name, a->name,
                                 b != nullptr ? b->name : std::string{}, kind, delay_s});
        const std::size_t index = gates.size() - 1;
        readers[a->name].push_back(index);
        if (b != nullptr) {
            readers[b->name].push_back(index);
        }
    }
    if (gates.empty()) {
        result.error = "el circuito no contiene compuertas lógicas";
        return result;
    }

    std::set<std::string> involved_nets;
    for (const auto& gate : gates) {
        involved_nets.insert(gate.out);
        involved_nets.insert(gate.a);
        if (!gate.b.empty()) {
            involved_nets.insert(gate.b);
        }
    }

    std::priority_queue<NetEvent, std::vector<NetEvent>, LaterEvent> queue;
    std::uint64_t sequence = 0;
    std::map<std::string, bool> levels;
    for (const auto& net : involved_nets) {
        levels[net] = false;
        result.waveforms[net] = {{0.0, false}};
    }

    // Entradas: valor constante o agenda de cambios (t_s/t_ms/t_us/t_ns + voltage).
    for (const auto& component : circuit_.components) {
        if (component.type != "dc_source" && component.type != "voltage_source") {
            continue;
        }
        const auto net = circuit_.net_of_pin(PinRef{component.id, "pos"});
        if (net == nullptr || !involved_nets.contains(net->name)) {
            continue;
        }
        if (component.params.contains("schedule") && component.params.at("schedule").is_array()) {
            for (const auto& entry : component.params.at("schedule")) {
                const double time = std::clamp(scheduled_time(entry), 0.0, duration_s);
                const double voltage = entry.value("voltage", 0.0);
                queue.push(NetEvent{time, sequence++, net->name, voltage >= input_threshold});
            }
        } else {
            const double voltage = component.params.value("voltage", 0.0);
            const bool level = voltage >= input_threshold;
            levels[net->name] = level;
            result.waveforms[net->name][0] = {0.0, level};
        }
    }

    // Las compuertas con entradas estáticas también deben evaluarse en t=0.
    for (const auto& gate : gates) {
        const bool a = levels.contains(gate.a) && levels.at(gate.a);
        const bool b = gate.b.empty() ? false
                                      : (levels.contains(gate.b) && levels.at(gate.b));
        const bool next = evaluate(gate.kind, a, b);
        if (next != levels[gate.out]) {
            queue.push(NetEvent{gate.delay_s, sequence++, gate.out, next});
        }
    }

    constexpr std::size_t kMaxEvents = 200000;
    while (!queue.empty() && result.event_count < kMaxEvents) {
        const NetEvent event = queue.top();
        queue.pop();
        ++result.event_count;
        if (event.time > duration_s) {
            continue;
        }
        if (levels[event.net] == event.level) {
            continue;
        }

        levels[event.net] = event.level;
        auto& waveform = result.waveforms[event.net];
        if (waveform.back().second != event.level) {
            waveform.emplace_back(event.time, event.level);
        }

        const auto readers_it = readers.find(event.net);
        if (readers_it == readers.end()) {
            continue;  // red de salida: nadie la consume
        }
        for (const std::size_t index : readers_it->second) {
            const auto& gate = gates[index];
            const bool a = levels.contains(gate.a) && levels.at(gate.a);
            const bool b = gate.b.empty() ? false
                                          : (levels.contains(gate.b) && levels.at(gate.b));
            const bool next = evaluate(gate.kind, a, b);
            const double at = std::clamp(event.time + gate.delay_s, 0.0, duration_s);
            if (levels[gate.out] != next) {
                queue.push(NetEvent{at, sequence++, gate.out, next});
            }
        }
    }
    if (result.event_count >= kMaxEvents) {
        result.error = "demasiados eventos (posible oscilación)";
        return result;
    }

    const auto [v_high, v_low] = voltage_levels();
    std::set<double> times{0.0, duration_s};
    for (const auto& [net, waveform] : result.waveforms) {
        (void)net;
        for (const auto& [time, level] : waveform) {
            times.insert(std::min(time, duration_s));
        }
    }
    result.simulation.ok = true;
    result.simulation.message = "simulación lógica con retardos completada";
    result.simulation.requested_stop_s = duration_s;
    result.simulation.final_time_s = duration_s;
    result.simulation.vectors["time"] = std::vector<double>(times.begin(), times.end());

    for (const auto& [net, waveform] : result.waveforms) {
        std::vector<double> samples;
        samples.reserve(times.size());
        std::size_t cursor = 0;
        for (const double time : times) {
            while (cursor + 1 < waveform.size() && waveform[cursor + 1].first <= time) {
                ++cursor;
            }
            samples.push_back(waveform[cursor].second ? v_high : v_low);
        }
        result.simulation.vectors["v(" + node_name(net) + ")"] = std::move(samples);
    }
    result.ok = true;
    return result;
}

}  // namespace freelectronics
