// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics/circuit.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace freelectronics {
namespace {

const Json& require(const Json& j, std::string_view key, std::string_view where) {
    if (!j.is_object() || !j.contains(key)) {
        throw std::invalid_argument(std::string(where) + ": falta '" + std::string(key) + "'");
    }
    return j.at(key);
}

std::string require_string(const Json& j, std::string_view key, std::string_view where) {
    const auto& value = require(j, key, where);
    if (!value.is_string()) {
        throw std::invalid_argument(std::string(where) + ": '" + std::string(key) + "' debe ser string");
    }
    return value.get<std::string>();
}

}  // namespace

std::string PinRef::str() const {
    return component + "." + pin;
}

std::optional<PinRef> PinRef::parse(std::string_view text) {
    const auto pos = text.rfind('.');
    if (pos == std::string_view::npos || pos == 0 || pos + 1 == text.size()) {
        return std::nullopt;
    }
    return PinRef{std::string(text.substr(0, pos)), std::string(text.substr(pos + 1))};
}

Json to_json(const PinRef& pin) {
    return Json(pin.str());
}

void from_json(const Json& j, PinRef& pin) {
    const auto text = j.get<std::string>();
    auto parsed = PinRef::parse(text);
    if (!parsed) {
        throw std::invalid_argument("pin inválido: '" + text + "' (se espera COMP.PIN)");
    }
    pin = *parsed;
}

void from_json(const Json& j, Component::Ui& ui) {
    ui.x = j.value("x", 0);
    ui.y = j.value("y", 0);
    ui.rotation = j.value("rotation", 0);
}

void from_json(const Json& j, Component& component) {
    component.id = require_string(j, "id", "component");
    component.type = require_string(j, "type", "component");
    if (j.contains("params")) {
        if (!j.at("params").is_object()) {
            throw std::invalid_argument("component '" + component.id + "': params debe ser object");
        }
        component.params = j.at("params");
    } else {
        component.params = Json::object();
    }
    if (j.contains("ui")) {
        component.ui = j.at("ui").get<Component::Ui>();
    }
}

void from_json(const Json& j, Net& net) {
    net.name = require_string(j, "name", "net");
    const auto& pins = require(j, "pins", "net");
    if (!pins.is_array()) {
        throw std::invalid_argument("net '" + net.name + "': pins debe ser array");
    }
    for (const auto& item : pins) {
        net.pins.push_back(item.get<PinRef>());
    }
}

void from_json(const Json& j, Probe& probe) {
    probe.id = require_string(j, "id", "probe");
    probe.target = require_string(j, "target", "probe");
    probe.type = j.value("type", std::string("mixed"));
}

void from_json(const Json& j, SimSettings& settings) {
    settings.step_us = j.value("step_us", 1.0);
    settings.logic_family = j.value("logic_family", std::string("CMOS_5V"));
}

Json Circuit::to_json() const {
    Json j = {
        {"generator", generator},
        {"schema_version", schema_version},
        {"metadata", {{"name", name}, {"sim_settings", {
            {"step_us", sim_settings.step_us},
            {"logic_family", sim_settings.logic_family},
        }}}},
        {"components", Json::array()},
        {"nets", Json::array()},
        {"probes", Json::array()},
    };

    for (const auto& component : components) {
        Json c = {{"id", component.id}, {"type", component.type}, {"params", component.params}};
        if (component.ui) {
            c["ui"] = {{"x", component.ui->x}, {"y", component.ui->y}, {"rotation", component.ui->rotation}};
        }
        j["components"].push_back(std::move(c));
    }
    for (const auto& net : nets) {
        Json n = {{"name", net.name}, {"pins", Json::array()}};
        for (const auto& pin : net.pins) {
            n["pins"].push_back(pin.str());
        }
        j["nets"].push_back(std::move(n));
    }
    for (const auto& probe : probes) {
        j["probes"].push_back({{"id", probe.id}, {"target", probe.target}, {"type", probe.type}});
    }
    return j;
}

Circuit Circuit::from_json(const Json& j) {
    if (!j.is_object()) {
        throw std::invalid_argument("circuit: la raíz debe ser un object");
    }

    Circuit circuit;
    circuit.generator = j.value("generator", std::string("freelectronics"));
    circuit.schema_version = j.value("schema_version", std::string("1.0.0"));

    if (j.contains("metadata") && j.at("metadata").is_object()) {
        const auto& metadata = j.at("metadata");
        circuit.name = metadata.value("name", std::string{});
        if (metadata.contains("sim_settings")) {
            circuit.sim_settings = metadata.at("sim_settings").get<SimSettings>();
        }
    }

    if (j.contains("components")) {
        if (!j.at("components").is_array()) {
            throw std::invalid_argument("circuit: components debe ser array");
        }
        for (const auto& item : j.at("components")) {
            circuit.components.push_back(item.get<Component>());
        }
    }
    if (j.contains("nets")) {
        if (!j.at("nets").is_array()) {
            throw std::invalid_argument("circuit: nets debe ser array");
        }
        for (const auto& item : j.at("nets")) {
            circuit.nets.push_back(item.get<Net>());
        }
    }
    if (j.contains("probes")) {
        if (!j.at("probes").is_array()) {
            throw std::invalid_argument("circuit: probes debe ser array");
        }
        for (const auto& item : j.at("probes")) {
            circuit.probes.push_back(item.get<Probe>());
        }
    }
    return circuit;
}

Circuit Circuit::load(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("no se puede abrir: " + path.string());
    }
    Json j;
    input >> j;
    return from_json(j);
}

void Circuit::save(const std::filesystem::path& path) const {
    std::ofstream output(path);
    if (!output) {
        throw std::runtime_error("no se puede escribir: " + path.string());
    }
    output << to_json().dump(2) << '\n';
}

const Component* Circuit::find_component(std::string_view id) const {
    const auto it = std::find_if(components.begin(), components.end(),
                                 [&](const Component& c) { return c.id == id; });
    return it == components.end() ? nullptr : &*it;
}

const Net* Circuit::find_net(std::string_view name) const {
    const auto it = std::find_if(nets.begin(), nets.end(),
                                 [&](const Net& n) { return n.name == name; });
    return it == nets.end() ? nullptr : &*it;
}

const Net* Circuit::net_of_pin(const PinRef& pin) const {
    for (const auto& net : nets) {
        if (std::find(net.pins.begin(), net.pins.end(), pin) != net.pins.end()) {
            return &net;
        }
    }
    return nullptr;
}

std::vector<std::string> Circuit::validate() const {
    std::vector<std::string> errors;

    for (const auto& component : components) {
        if (component.id.empty()) {
            errors.push_back("componente sin id");
        }
        if (component.type.empty()) {
            errors.push_back("componente '" + component.id + "' sin type");
        }
    }
    for (std::size_t i = 0; i < components.size(); ++i) {
        for (std::size_t j = i + 1; j < components.size(); ++j) {
            if (components[i].id == components[j].id) {
                errors.push_back("id de componente duplicado: '" + components[i].id + "'");
            }
        }
    }

    for (std::size_t i = 0; i < nets.size(); ++i) {
        if (nets[i].name.empty()) {
            errors.push_back("red sin nombre");
        }
        for (std::size_t j = i + 1; j < nets.size(); ++j) {
            if (nets[i].name == nets[j].name) {
                errors.push_back("nombre de red duplicado: '" + nets[i].name + "'");
            }
        }
        for (const auto& pin : nets[i].pins) {
            if (find_component(pin.component) == nullptr) {
                errors.push_back("pin referencia componente inexistente: '" + pin.str() + "'");
            }
            for (std::size_t j = 0; j < nets.size(); ++j) {
                if (j != i && std::find(nets[j].pins.begin(), nets[j].pins.end(), pin) != nets[j].pins.end()) {
                    errors.push_back("pin en varias redes: '" + pin.str() + "'");
                }
            }
        }
    }

    for (const auto& probe : probes) {
        if (probe.target.empty()) {
            errors.push_back("sonda '" + probe.id + "' sin target");
        } else if (PinRef::parse(probe.target)) {
            if (net_of_pin(*PinRef::parse(probe.target)) == nullptr) {
                errors.push_back("sonda '" + probe.id + "' apunta a pin no conectado: '" + probe.target + "'");
            }
        } else if (find_net(probe.target) == nullptr) {
            errors.push_back("sonda '" + probe.id + "' apunta a red inexistente: '" + probe.target + "'");
        }
    }

    return errors;
}

std::vector<std::string> Circuit::net_names() const {
    std::vector<std::string> names;
    names.reserve(nets.size());
    for (const auto& net : nets) {
        names.push_back(net.name);
    }
    return names;
}

}  // namespace freelectronics
