// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"

#include <string>
#include <vector>

namespace freelectronics {

struct NetlistResult {
    std::string deck;
    std::vector<std::string> errors;
    /// Vectores SPICE de interés (p. ej. "v(net_led)").
    std::vector<std::string> saved_vectors;

    bool ok() const noexcept { return errors.empty(); }
};

/// Traduce el grafo JSON en un deck SPICE determinista.
/// No lanza excepciones: los problemas de traducción se devuelven en 'errors'.
NetlistResult generate_netlist(const Circuit& circuit);

/// Nombre de nodo SPICE para una red (GND -> "0").
std::string node_name(std::string_view net_name);

}  // namespace freelectronics
