// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronic/circuit.hpp"
#include "freelectronic/spice_engine.hpp"

#include <map>
#include <string>
#include <vector>

namespace freelectronic {

/// Motor de lógica combinacional para compuertas 74XX/CMOS (fase 1: sin retardo).
class DigitalEngine {
public:
    explicit DigitalEngine(Circuit circuit);

    struct Result {
        bool ok = false;
        std::string error;
        std::size_t iterations = 0;
        std::map<std::string, bool> levels;  ///< red -> nivel lógico
        SimulationResult simulation;          ///< vectores v(red) para probe_read
    };

    /// Evalúa el grafo hasta punto fijo (máximo 1000 iteraciones).
    Result run(double step_s = 1e-6) const;

private:
    Circuit circuit_;
};

/// Tipos de componente lógico reconocidos por el catálogo.
bool is_logic_gate(std::string_view type);

}  // namespace freelectronic
