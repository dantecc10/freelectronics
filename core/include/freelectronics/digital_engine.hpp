// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"
#include "freelectronics/spice_engine.hpp"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace freelectronics {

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

    /// Forma de onda de una red: pares (tiempo_s, nivel).
    using Waveform = std::vector<std::pair<double, bool>>;

    /// Simulación de eventos discretos con retardos de propagación.
    struct TimedResult {
        bool ok = false;
        std::string error;
        double duration_s = 0.0;
        std::size_t event_count = 0;
        std::map<std::string, Waveform> waveforms;  ///< red -> cambios de nivel
        SimulationResult simulation;                ///< time + v(red) escalonados
    };

    TimedResult run_timed(double duration_s, double step_s = 1e-9) const;

    /// Niveles eléctricos según logic_family (TTL_5V -> 3.5/0.2 V).
    std::pair<double, double> voltage_levels() const;

private:
    Circuit circuit_;
};

/// Tipos de componente lógico reconocidos por el catálogo.
bool is_logic_gate(std::string_view type);

}  // namespace freelectronics
