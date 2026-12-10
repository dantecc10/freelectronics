// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics/coordinator.hpp"

#include "freelectronics/netlist.hpp"
#include "freelectronics/spice_engine.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <sstream>

namespace freelectronics {
namespace {

std::string spice_identifier(std::string_view text) {
    std::string result;
    result.reserve(text.size());
    for (const unsigned char c : text) {
        if (std::isalnum(c) != 0) {
            result.push_back(static_cast<char>(c));
        } else {
            result.push_back('_');
        }
    }
    if (result.empty() || std::isdigit(static_cast<unsigned char>(result.front())) != 0) {
        result.insert(result.begin(), 'n');
    }
    return result;
}

std::string pwl_source(const std::string& name, const std::string& node,
                       const std::vector<PinTransition>& transitions,
                       double duration_s, double step_s, double vlow, double vhigh) {
    // Cada cambio digital se emite como un escalón (dos puntos muy cercanos);
    // de lo contrario PWL interpolaría una rampa entre transiciones.
    const double epsilon = std::min(step_s * 0.01, 1e-9);
    std::vector<std::pair<double, double>> points;
    double level = transitions.empty() || transitions.front().level ? vhigh : vlow;
    points.emplace_back(0.0, level);
    for (const auto& transition : transitions) {
        const double next = transition.level ? vhigh : vlow;
        const double at = std::clamp(transition.time_s, 0.0, duration_s);
        points.emplace_back(std::max(0.0, at - epsilon), level);
        points.emplace_back(std::min(duration_s, at + epsilon), next);
        level = next;
    }
    if (points.back().first < duration_s) {
        points.emplace_back(duration_s, level);
    }

    std::ostringstream out;
    out << "V" << name << " " << node << " 0 PWL(";
    bool first = true;
    for (const auto& [time, voltage] : points) {
        if (!first) {
            out << ' ';
        }
        first = false;
        out << std::format("{:.12g},{:.6g}", time, voltage);
    }
    out << ")";
    return out.str();
}

}  // namespace

Coordinator::Coordinator(Circuit circuit) : circuit_(std::move(circuit)) {}

void Coordinator::add_mcu(McuBinding binding) {
    mcus_.push_back(std::move(binding));
}

std::string Coordinator::deck() const {
    return last_deck_;
}

CoSimulationResult Coordinator::run(double duration_s, double step_s) {
    CoSimulationResult result;
    if (duration_s <= 0.0 || step_s <= 0.0) {
        result.error = "duration_s y step_s deben ser positivos";
        return result;
    }

    const std::size_t steps = static_cast<std::size_t>(std::ceil(duration_s / step_s));

    // 1. Dominio digital: avanzar cada MCU y recolectar transiciones de salida.
    for (auto& binding : mcus_) {
        if (binding.mcu == nullptr) {
            result.error = "binding de MCU sin emulador";
            return result;
        }
        for (std::size_t i = 1; i <= steps; ++i) {
            const double now = std::min(static_cast<double>(i) * step_s, duration_s);
            std::vector<PinTransition> step_transitions;
            std::string error;
            if (!binding.mcu->advance_to(now, &step_transitions, &error)) {
                result.error = error.empty() ? "fallo al avanzar el MCU" : error;
                return result;
            }
            for (auto& transition : step_transitions) {
                transition.pin = binding.component_id + "." + transition.pin;
                result.transitions.push_back(std::move(transition));
            }
        }
    }

    // 2. Traducir el grafo y sustituir los pines de salida del MCU por fuentes PWL.
    const auto netlist = generate_netlist(circuit_);
    if (!netlist.ok()) {
        result.error = "netlist inválida: " + netlist.errors.front();
        return result;
    }

    std::vector<std::string> lines;
    std::istringstream input(netlist.deck);
    std::string line;
    while (std::getline(input, line)) {
        if (line != ".end" && line.rfind(".END", 0) != 0) {
            lines.push_back(line);
        }
    }

    for (const auto& binding : mcus_) {
        const std::string prefix = spice_identifier(binding.component_id);
        for (const auto& [pin, net] : binding.output_nets) {
            const std::string node = node_name(net);
            if (node == "0") {
                continue;
            }
            std::vector<PinTransition> pin_transitions;
            const std::string qualified = binding.component_id + "." + pin;
            for (const auto& transition : result.transitions) {
                if (transition.pin == qualified) {
                    PinTransition copy = transition;
                    copy.pin = pin;
                    pin_transitions.push_back(std::move(copy));
                }
            }
            const std::string suffix = spice_identifier(pin);
            const std::string source_node = "mcu_" + prefix + "_" + suffix;
            const double vhigh = circuit_.sim_settings.logic_family == "TTL_5V" ? 3.5 : 5.0;
            lines.push_back(pwl_source(prefix + "_" + suffix, source_node,
                                       pin_transitions, duration_s, step_s, 0.0, vhigh));
            // Resistencia interna de salida (~25 Ω) según el plan de arquitectura.
            lines.push_back(std::format("R{}_{}_int {} {} 25", prefix, suffix,
                                        source_node, node));
        }
    }
    lines.push_back(".end");

    std::ostringstream deck;
    for (const auto& emitted : lines) {
        deck << emitted << '\n';
    }
    last_deck_ = deck.str();

    // 3. Dominio analógico.
    SpiceEngine engine;
    if (!engine.run(last_deck_, duration_s, step_s, &result.spice, &result.error)) {
        return result;
    }
    result.ok = true;

    // 4. Muestreo de entradas digitales (ADC / Schmitt-Trigger).
    for (const auto& binding : mcus_) {
        for (const auto& [pin, net] : binding.input_nets) {
            const std::string node = node_name(net);
            const std::string vector = "v(" + node + ")";
            const auto* samples = result.spice.vector(vector);
            if (samples == nullptr || samples->empty()) {
                continue;
            }
            const double voltage = samples->back();
            result.input_voltages[binding.component_id + "." + pin] = voltage;
            binding.mcu->set_digital_input(pin, voltage >= 3.0);
        }
    }
    return result;
}

}  // namespace freelectronics
