// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics/mixed_coordinator.hpp"

#include "freelectronics/netlist.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <set>
#include <sstream>

namespace freelectronics {
namespace {

std::string identifier(std::string_view text) {
    std::string result;
    for (const unsigned char c : text) {
        result.push_back(std::isalnum(c) != 0 ? static_cast<char>(c) : '_');
    }
    if (result.empty() || std::isdigit(static_cast<unsigned char>(result.front())) != 0) {
        result.insert(result.begin(), 'n');
    }
    return result;
}

std::string pwl(const std::string& name, const std::string& node,
                const DigitalEngine::Waveform& waveform, double duration_s,
                double v_low, double v_high) {
    const double epsilon = std::min(duration_s * 1e-6, 1e-9);
    std::ostringstream out;
    out << "V" << name << " " << node << " 0 PWL(" << std::format("{:.12g},{:.6g}", 0.0,
                                                                   waveform.front().second ? v_high
                                                                                            : v_low);
    for (const auto& [time, level] : waveform) {
        if (time <= 0.0 || time > duration_s) {
            continue;
        }
        const double voltage = level ? v_high : v_low;
        out << ' ' << std::format("{:.12g},{:.6g}", std::max(0.0, time - epsilon), voltage)
            << ' ' << std::format("{:.12g},{:.6g}", std::min(duration_s, time + epsilon), voltage);
    }
    out << ")";
    return out.str();
}

bool is_analog_load(std::string_view type) {
    return type == "resistor" || type == "capacitor" || type == "inductor" ||
           type == "led" || type == "diode";
}

}  // namespace

MixedSignalCoordinator::MixedSignalCoordinator(Circuit circuit) : circuit_(std::move(circuit)) {}

MixedSignalCoordinator::Result MixedSignalCoordinator::run(double duration_s, double step_s,
                                                           double spice_step_s) const {
    Result result;
    result.duration_s = duration_s;

    const DigitalEngine digital_engine(circuit_);
    result.digital = digital_engine.run_timed(duration_s, step_s);
    if (!result.digital.ok) {
        result.error = result.digital.error;
        return result;
    }

    bool has_analog = false;
    std::set<std::string> driven_nets;
    for (const auto& component : circuit_.components) {
        if (is_analog_load(component.type)) {
            has_analog = true;
        }
        if (!is_logic_gate(component.type)) {
            continue;
        }
        const auto net = circuit_.net_of_pin(PinRef{component.id, "y"});
        if (net != nullptr) {
            driven_nets.insert(net->name);
        }
    }
    if (!has_analog) {
        result.ok = true;
        result.spice = result.digital.simulation;
        return result;
    }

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

    const auto [v_high, v_low] = digital_engine.voltage_levels();
    for (const auto& net_name : driven_nets) {
        const auto waveform = result.digital.waveforms.find(net_name);
        if (waveform == result.digital.waveforms.end()) {
            continue;
        }
        const std::string node = node_name(net_name);
        if (node == "0") {
            continue;
        }
        const std::string suffix = identifier(net_name);
        const std::string source_node = "logic_" + suffix;
        lines.push_back(pwl(suffix, source_node, waveform->second, duration_s, v_low, v_high));
        lines.push_back(std::format("R{}_out {} {} 25", suffix, source_node, node));
    }
    lines.push_back(".end");

    std::ostringstream deck;
    for (const auto& emitted : lines) {
        deck << emitted << '\n';
    }
    result.deck = deck.str();

    SpiceEngine engine;
    if (!engine.run(result.deck, duration_s, spice_step_s, &result.spice, &result.error)) {
        return result;
    }
    result.ok = true;
    return result;
}

}  // namespace freelectronics
