// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics/netlist.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <map>
#include <optional>
#include <set>

namespace freelectronics {
namespace {

std::string sanitize_impl(std::string_view text, bool lowercase) {
    std::string result;
    result.reserve(text.size());
    for (unsigned char c : text) {
        if (std::isalnum(c) != 0) {
            result.push_back(lowercase ? static_cast<char>(std::tolower(c))
                                       : static_cast<char>(c));
        } else {
            result.push_back('_');
        }
    }
    while (!result.empty() && result.front() == '_') {
        result.erase(result.begin());
    }
    if (result.empty()) {
        result = "nc";
    }
    if (std::isdigit(static_cast<unsigned char>(result.front())) != 0) {
        result.insert(result.begin(), 'n');
    }
    return result;
}

/// Nodos en minúsculas para que el deck sea estable entre plataformas.
std::string sanitize(std::string_view text) {
    return sanitize_impl(text, true);
}

/// Los ids de componentes conservan su grafía original (SPICE no distingue mayúsculas).
std::string sanitize_id(std::string_view text) {
    return sanitize_impl(text, false);
}

std::optional<double> number(const Json& params, std::initializer_list<std::string_view> keys) {
    for (auto key : keys) {
        if (params.contains(key) && params.at(key).is_number()) {
            return params.at(key).get<double>();
        }
    }
    return std::nullopt;
}

std::string fmt(double value) {
    return std::format("{:.12g}", value);
}

/// SPICE exige que el nombre del elemento empiece por su letra de tipo.
std::string element_name(char prefix, std::string_view id) {
    if (!id.empty()) {
        const unsigned char first = static_cast<unsigned char>(id.front());
        if (std::toupper(first) == std::toupper(static_cast<unsigned char>(prefix))) {
            return std::string(id);
        }
    }
    return std::string(1, prefix) + std::string(id);
}

/// Orden de terminales por tipo. Los pines alias se documentan en 'resolve'.
std::vector<std::string_view> terminals_for(std::string_view type) {
    if (type == "dc_source" || type == "pulse_source" || type == "sin_source" ||
        type == "voltage_source") {
        return {"pos", "neg"};
    }
    if (type == "resistor" || type == "capacitor" || type == "inductor" ||
        type == "switch" || type == "generic") {
        return {"1", "2"};
    }
    if (type == "led" || type == "diode") {
        return {"anode", "cathode"};
    }
    if (type == "ground") {
        return {"node"};
    }
    return {"1", "2"};
}

bool is_ground_name(std::string_view name) {
    std::string lower(name);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return lower == "gnd" || lower == "ground" || lower == "0" || lower == "vss";
}

}  // namespace

std::string node_name(std::string_view net_name) {
    return is_ground_name(net_name) ? "0" : "n_" + sanitize(net_name);
}

NetlistResult generate_netlist(const Circuit& circuit) {
    NetlistResult result;

    // 1. Validación estructural básica.
    for (const auto& error : circuit.validate()) {
        result.errors.push_back(error);
    }
    if (!result.errors.empty()) {
        return result;
    }

    // 2. Mapa pin -> nodo SPICE.
    std::map<PinRef, std::string> pin_node;
    std::set<std::string> ground_components;
    for (const auto& net : circuit.nets) {
        const std::string node = node_name(net.name);
        for (const auto& pin : net.pins) {
            pin_node[pin] = node;
            if (node == "0" && circuit.find_component(pin.component) &&
                circuit.find_component(pin.component)->type != "ground") {
                // El pin está a masa; no hace falta marcar el componente como ground.
            }
        }
    }
    for (const auto& component : circuit.components) {
        if (component.type == "ground") {
            ground_components.insert(component.id);
        }
    }

    auto resolve = [&](const Component& component, std::string_view pin_name) -> std::string {
        if (ground_components.contains(component.id)) {
            return "0";
        }
        PinRef ref{component.id, std::string(pin_name)};
        if (const auto it = pin_node.find(ref); it != pin_node.end()) {
            return it->second;
        }
        // Pin suelto: nodo privado para que SPICE pueda construir la matriz.
        return "nc_" + sanitize(component.id) + "_" + sanitize(pin_name);
    };

    // 3. Emitir elementos.
    std::vector<std::string> lines;
    lines.push_back("* freelectronics " + circuit.generator + " schema " + circuit.schema_version);
    lines.push_back("* project: " + circuit.name);

    auto terminal = [&](const Component& component, std::string_view canonical,
                        std::string* error) -> std::optional<std::string> {
        const auto terminals = terminals_for(component.type);
        if (std::find(terminals.begin(), terminals.end(), canonical) == terminals.end()) {
            *error = "terminal desconocida '" + std::string(canonical) + "' en '" + component.id + "'";
            return std::nullopt;
        }
        return resolve(component, canonical);
    };

    std::string error;
    for (const auto& component : circuit.components) {
        error.clear();
        const auto& params = component.params;
        const std::string id = sanitize_id(component.id);
        const std::string type = component.type;

        // Los MCU se modelan como fuentes PWL inyectadas por el Coordinator.
        if (type == "ground" || type.rfind("mcu.", 0) == 0 ||
            type.rfind("logic.", 0) == 0) {
            continue;
        }
        if (type == "dc_source" || type == "voltage_source") {
            const auto voltage = number(params, {"voltage", "v", "dc"});
            if (!voltage) {
                result.errors.push_back("'" + component.id + "': falta param 'voltage'");
                continue;
            }
            const auto pos = terminal(component, "pos", &error);
            const auto neg = terminal(component, "neg", &error);
            if (!error.empty()) { result.errors.push_back(error); continue; }
            lines.push_back(std::format("{} {} {} DC {}", element_name('V', id), *pos, *neg, fmt(*voltage)));
        } else if (type == "pulse_source") {
            const auto v1 = number(params, {"v1", "initial"});
            const auto v2 = number(params, {"v2", "pulse"});
            if (!v1 || !v2) {
                result.errors.push_back("'" + component.id + "': pulse_source requiere v1 y v2");
                continue;
            }
            const double delay = number(params, {"delay", "td"}).value_or(0.0);
            const double rise = number(params, {"rise", "tr"}).value_or(1e-9);
            const double fall = number(params, {"fall", "tf"}).value_or(1e-9);
            const double width = number(params, {"width", "pw"}).value_or(1e-3);
            const double period = number(params, {"period", "per"}).value_or(2e-3);
            const auto pos = terminal(component, "pos", &error);
            const auto neg = terminal(component, "neg", &error);
            if (!error.empty()) { result.errors.push_back(error); continue; }
            lines.push_back(std::format("{} {} {} PULSE({} {} {} {} {} {} {})", element_name('V', id), *pos, *neg,
                                        fmt(*v1), fmt(*v2), fmt(delay), fmt(rise), fmt(fall),
                                        fmt(width), fmt(period)));
        } else if (type == "sin_source") {
            const auto amplitude = number(params, {"amplitude", "v", "voltage"});
            if (!amplitude) {
                result.errors.push_back("'" + component.id + "': sin_source requiere 'amplitude'");
                continue;
            }
            const double offset = number(params, {"offset", "dc"}).value_or(0.0);
            const double frequency = number(params, {"frequency", "freq"}).value_or(1000.0);
            const auto pos = terminal(component, "pos", &error);
            const auto neg = terminal(component, "neg", &error);
            if (!error.empty()) { result.errors.push_back(error); continue; }
            lines.push_back(std::format("{} {} {} SIN({} {} {} 0 0)", element_name('V', id), *pos, *neg,
                                        fmt(offset), fmt(*amplitude), fmt(frequency)));
        } else if (type == "resistor") {
            const auto ohms = number(params, {"ohms", "resistance", "r", "value"});
            if (!ohms) {
                result.errors.push_back("'" + component.id + "': falta param 'ohms'");
                continue;
            }
            const auto a = terminal(component, "1", &error);
            const auto b = terminal(component, "2", &error);
            if (!error.empty()) { result.errors.push_back(error); continue; }
            lines.push_back(std::format("{} {} {} {}", element_name('R', id), *a, *b, fmt(*ohms)));
        } else if (type == "capacitor") {
            const auto farads = number(params, {"farads", "capacitance", "c", "value"});
            if (!farads) {
                result.errors.push_back("'" + component.id + "': falta param 'farads'");
                continue;
            }
            const auto a = terminal(component, "1", &error);
            const auto b = terminal(component, "2", &error);
            if (!error.empty()) { result.errors.push_back(error); continue; }
            lines.push_back(std::format("{} {} {} {}", element_name('C', id), *a, *b, fmt(*farads)));
        } else if (type == "inductor") {
            const auto henries = number(params, {"henries", "inductance", "l", "value"});
            if (!henries) {
                result.errors.push_back("'" + component.id + "': falta param 'henries'");
                continue;
            }
            const auto a = terminal(component, "1", &error);
            const auto b = terminal(component, "2", &error);
            if (!error.empty()) { result.errors.push_back(error); continue; }
            lines.push_back(std::format("{} {} {} {}", element_name('L', id), *a, *b, fmt(*henries)));
        } else if (type == "led" || type == "diode") {
            const double vf = number(params, {"vf", "forward_voltage"}).value_or(1.8);
            const double if_max = number(params, {"if_max", "current", "if"}).value_or(0.02);
            const double n = number(params, {"n", "ideality"}).value_or(2.0);
            constexpr double thermal_voltage = 0.02585;  // 300 K
            const double saturation = (if_max > 0.0)
                ? if_max / std::exp(vf / (n * thermal_voltage))
                : 1e-18;
            const auto anode = terminal(component, "anode", &error);
            const auto cathode = terminal(component, "cathode", &error);
            if (!error.empty()) { result.errors.push_back(error); continue; }
            const std::string model = "dmod_" + sanitize(component.id);
            lines.push_back(std::format("{} {} {} {}", element_name('D', id), *anode, *cathode, model));
            lines.push_back(std::format(".model {} D(IS={:.6g} N={:.6g})", model, saturation, n));
        } else {
            result.errors.push_back("'" + component.id + "': tipo no soportado '" + type + "'");
        }
    }

    // 4. Resolver vectores solicitados por las sondas.
    std::vector<std::string> saved;
    for (const auto& probe : circuit.probes) {
        std::string node;
        if (const auto pin = PinRef::parse(probe.target)) {
            if (const auto net = circuit.net_of_pin(*pin)) {
                node = node_name(net->name);
            }
        } else if (circuit.find_net(probe.target)) {
            node = node_name(probe.target);
        }
        if (!node.empty() && node != "0") {
            saved.push_back("v(" + node + ")");
        }
    }
    std::sort(saved.begin(), saved.end());
    saved.erase(std::unique(saved.begin(), saved.end()), saved.end());
    result.saved_vectors = saved;
    if (!saved.empty()) {
        lines.push_back(".save " + [&] {
            std::string joined = "time";
            for (const auto& vector : saved) {
                joined += " " + vector;
            }
            return joined;
        }());
    }

    lines.push_back(".end");

    for (const auto& line : lines) {
        result.deck += line + '\n';
    }
    return result;
}

}  // namespace freelectronics
