// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"
#include "freelectronics/digital_engine.hpp"
#include "freelectronics/spice_engine.hpp"

namespace freelectronics {

/// Coordina un grafo lógico con retardos y su carga analógica (LEDs, divisores...).
class MixedSignalCoordinator {
public:
    explicit MixedSignalCoordinator(Circuit circuit);

    struct Result {
        bool ok = false;
        std::string error;
        double duration_s = 0.0;
        DigitalEngine::TimedResult digital;
        SimulationResult spice;
        std::string deck;
    };

    /// 'step_s' es la resolución de eventos digitales; 'spice_step_s' el paso transitorio.
    Result run(double duration_s, double step_s = 1e-9, double spice_step_s = 1e-6) const;

private:
    Circuit circuit_;
};

}  // namespace freelectronics
