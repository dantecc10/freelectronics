// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics/auto_layout.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace freelectronics {
namespace {

bool is_source_type(std::string_view type) {
    return type == "dc_source" || type == "voltage_source" || type == "pulse_source" ||
           type == "sin_source" || type == "ground";
}

}  // namespace

bool is_output_pin(std::string_view component_type, std::string_view pin_name) {
    if (pin_name == "y" || pin_name == "pos" || pin_name == "2" || pin_name == "anode" ||
        pin_name == "node") {
        return true;
    }
    if (component_type.starts_with("mcu.") &&
        (pin_name.starts_with("PB") || pin_name.starts_with("PD") || pin_name.starts_with("PC"))) {
        return true;
    }
    return false;
}

void apply_auto_layout(Circuit& circuit, const AutoLayoutOptions& options) {
    std::unordered_map<std::string, std::size_t> index;
    for (std::size_t i = 0; i < circuit.components.size(); ++i) {
        index[circuit.components[i].id] = i;
    }

    // Dependencias: A → B si una salida de A comparte red con una entrada de B.
    std::map<std::string, std::set<std::string>> deps;  // B depende de A
    for (const auto& component : circuit.components) {
        deps[component.id];  // asegura clave
    }

    for (const auto& net : circuit.nets) {
        std::vector<std::pair<std::string, std::string>> drivers;
        std::vector<std::pair<std::string, std::string>> loads;
        for (const auto& pin : net.pins) {
            const auto* component = circuit.find_component(pin.component);
            if (component == nullptr) {
                continue;
            }
            if (is_output_pin(component->type, pin.pin)) {
                drivers.emplace_back(pin.component, pin.pin);
            } else {
                loads.emplace_back(pin.component, pin.pin);
            }
        }
        for (const auto& [driver_id, driver_pin] : drivers) {
            (void)driver_pin;
            for (const auto& [load_id, load_pin] : loads) {
                (void)load_pin;
                if (driver_id != load_id) {
                    deps[load_id].insert(driver_id);
                }
            }
        }
    }

    std::unordered_map<std::string, int> depth_cache;
    auto depth_of = [&](auto&& self, const std::string& id,
                        std::set<std::string>& visiting) -> int {
        if (const auto it = depth_cache.find(id); it != depth_cache.end()) {
            return it->second;
        }
        if (visiting.count(id) != 0) {
            return 0;
        }
        const auto* component = circuit.find_component(id);
        if (component == nullptr) {
            return 0;
        }
        if (is_source_type(component->type) || deps[id].empty()) {
            depth_cache[id] = 0;
            return 0;
        }
        visiting.insert(id);
        int best = 0;
        for (const auto& parent : deps[id]) {
            best = std::max(best, self(self, parent, visiting) + 1);
        }
        visiting.erase(id);
        depth_cache[id] = best;
        return best;
    };

    std::map<int, int> row_in_column;
    for (auto& component : circuit.components) {
        std::set<std::string> visiting;
        const int col = depth_of(depth_of, component.id, visiting);
        const int row = row_in_column[col]++;
        Component::Ui ui;
        if (component.ui) {
            ui.rotation = component.ui->rotation;
        }
        ui.x = options.origin_x + col * options.col_spacing;
        ui.y = options.origin_y + row * options.row_spacing;
        component.ui = ui;
    }
}

}  // namespace freelectronics
