// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include <nlohmann/json.hpp>

#include <compare>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace freelectronics {

using Json = nlohmann::json;

/// Referencia a un pin: "COMP_ID.PIN_NAME" (p. ej. "U1.PB5").
struct PinRef {
    std::string component;
    std::string pin;

    std::string str() const;

    /// Analiza "COMP.PIN". El separador permitido es el último punto.
    static std::optional<PinRef> parse(std::string_view text);

    bool operator==(const PinRef&) const = default;
    auto operator<=>(const PinRef&) const = default;
};

struct Component {
    struct Ui {
        int x = 0;
        int y = 0;
        int rotation = 0;
    };

    std::string id;
    std::string type;
    Json params = Json::object();
    std::optional<Ui> ui;
};

struct Net {
    std::string name;
    std::vector<PinRef> pins;
};

struct Probe {
    std::string id;
    std::string target;
    std::string type = "mixed";
};

struct SimSettings {
    double step_us = 1.0;
    std::string logic_family = "CMOS_5V";
};

/// Única fuente de verdad de un proyecto: .circuit.json.
class Circuit {
public:
    std::string generator = "freelectronics";
    std::string schema_version = "1.0.0";
    std::string name;
    SimSettings sim_settings;
    std::vector<Component> components;
    std::vector<Net> nets;
    std::vector<Probe> probes;

    /// Deserializa y valida la estructura mínima. Lanza std::invalid_argument si falla.
    static Circuit from_json(const Json& j);

    Json to_json() const;

    static Circuit load(const std::filesystem::path& path);
    void save(const std::filesystem::path& path) const;

    const Component* find_component(std::string_view id) const;
    const Net* find_net(std::string_view name) const;

    /// Devuelve la red a la que pertenece un pin, o nullptr si está suelto.
    const Net* net_of_pin(const PinRef& pin) const;

    /// Errores de consistencia (ids duplicados, pines repetidos, referencias rotas...).
    std::vector<std::string> validate() const;

    /// Nombres de nets en orden determinista (el orden de 'nets' se respeta).
    std::vector<std::string> net_names() const;
};

Json to_json(const PinRef& pin);
void from_json(const Json& j, PinRef& pin);
void from_json(const Json& j, Component& component);
void from_json(const Json& j, Component::Ui& ui);
void from_json(const Json& j, Net& net);
void from_json(const Json& j, Probe& probe);
void from_json(const Json& j, SimSettings& settings);

}  // namespace freelectronics
