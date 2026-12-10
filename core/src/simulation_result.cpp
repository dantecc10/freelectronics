// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics/spice_engine.hpp"

namespace freelectronics {

const std::vector<double>* SimulationResult::vector(std::string_view name) const {
    const auto it = vectors.find(std::string(name));
    return it == vectors.end() ? nullptr : &it->second;
}

std::vector<double> SimulationResult::time() const {
    const auto* values = vector("time");
    return values != nullptr ? *values : std::vector<double>{};
}

}  // namespace freelectronics
