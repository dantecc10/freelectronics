// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_mcp/catalog.hpp"

#include <cstdlib>
#include <fstream>
#include <optional>

#ifndef FREELECTRONICS_CATALOG_PATH
    #define FREELECTRONICS_CATALOG_PATH ""
#endif

namespace freelectronics::mcp {
namespace {

std::optional<Json>& cached_catalog() {
    static std::optional<Json> catalog;
    return catalog;
}

std::vector<std::filesystem::path> catalog_candidates() {
    std::vector<std::filesystem::path> candidates;
    if (const char* env = std::getenv("FREELECTRONICS_CATALOG_PATH")) {
        candidates.emplace_back(env);
    }
    candidates.emplace_back(FREELECTRONICS_CATALOG_PATH);
    candidates.emplace_back("library/catalog.json");
    candidates.emplace_back("../library/catalog.json");
    candidates.emplace_back("/usr/share/freelectronics/catalog.json");
    return candidates;
}

}  // namespace

Json load_catalog(std::string* error) {
    if (cached_catalog().has_value()) {
        return *cached_catalog();
    }

    for (const auto& candidate : catalog_candidates()) {
        if (candidate.empty() || !std::filesystem::exists(candidate)) {
            continue;
        }
        std::ifstream input(candidate);
        if (!input) {
            continue;
        }
        try {
            Json catalog;
            input >> catalog;
            if (!catalog.contains("components") || !catalog.at("components").is_object()) {
                continue;
            }
            cached_catalog() = catalog;
            return catalog;
        } catch (const Json::exception&) {
            continue;
        }
    }

    if (error != nullptr) {
        *error = "no se encontró library/catalog.json (usa FREELECTRONICS_CATALOG_PATH)";
    }
    return Json::object();
}

bool catalog_has_component(const std::string& type) {
    std::string error;
    const Json catalog = load_catalog(&error);
    return !error.empty() || catalog.at("components").contains(type);
}

std::vector<std::string> catalog_pins(const std::string& type) {
    std::vector<std::string> pins;
    std::string error;
    const Json catalog = load_catalog(&error);
    if (!error.empty()) {
        return pins;
    }
    const auto& entry = catalog.at("components");
    if (!entry.contains(type) || !entry.at(type).contains("pins")) {
        return pins;
    }
    for (const auto& pin : entry.at(type).at("pins")) {
        pins.push_back(pin.get<std::string>());
    }
    return pins;
}

std::vector<std::string> validate_params(const std::string& type, const Json& params) {
    std::vector<std::string> errors;
    std::string error;
    const Json catalog = load_catalog(&error);
    if (!error.empty()) {
        return errors;  // sin catálogo no bloqueamos el trabajo del usuario
    }
    const auto& entry = catalog.at("components");
    if (!entry.contains(type)) {
        errors.push_back("tipo desconocido: '" + type + "'");
        return errors;
    }
    if (!params.is_object()) {
        errors.push_back("params debe ser un object");
        return errors;
    }
    if (entry.at(type).contains("required")) {
        for (const auto& key : entry.at(type).at("required")) {
            if (!params.contains(key.get<std::string>())) {
                errors.push_back("falta parámetro requerido '" + key.get<std::string>() + "'");
            }
        }
    }
    if (entry.at(type).contains("params")) {
        for (auto it = params.begin(); it != params.end(); ++it) {
            const auto& declared = entry.at(type).at("params");
            if (declared.contains(it.key()) && declared.at(it.key()).contains("type")) {
                const std::string expected = declared.at(it.key()).at("type").get<std::string>();
                const bool matches = (expected == "number" && it.value().is_number()) ||
                                     (expected == "string" && it.value().is_string()) ||
                                     (expected == "boolean" && it.value().is_boolean()) ||
                                     (expected == "object" && it.value().is_object());
                if (!matches) {
                    errors.push_back("parámetro '" + it.key() + "' debe ser " + expected);
                }
            }
        }
    }
    return errors;
}

}  // namespace freelectronics::mcp
