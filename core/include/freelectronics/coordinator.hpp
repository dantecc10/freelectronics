// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"
#include "freelectronics/mcu_interface.hpp"
#include "freelectronics/spice_engine.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace freelectronics {

/// Asocia un emulador de MCU a un componente del circuito y a sus redes.
struct McuBinding {
    std::string component_id;
    std::shared_ptr<McuInterface> mcu;
    /// Pins de salida del MCU -> nombre de red del circuito.
    std::map<std::string, std::string> output_nets;
    /// Pins de entrada del MCU -> nombre de red del circuito.
    std::map<std::string, std::string> input_nets;
};

struct CoSimulationResult {
    SimulationResult spice;
    std::vector<PinTransition> transitions;
    /// Último voltaje muestreado en cada pin de entrada (para ADC / Schmitt-Trigger).
    std::map<std::string, double> input_voltages;
    bool ok = false;
    std::string error;
};

/// Coordinador de simulación mixta: reloj MCU + netlist SPICE con fuentes PWL.
class Coordinator {
public:
    explicit Coordinator(Circuit circuit);

    void add_mcu(McuBinding binding);

    /// Ejecuta 'duration_s' con pasos de 'step_s' y devuelve ambos dominios.
    CoSimulationResult run(double duration_s, double step_s);

    /// Genera el deck con las fuentes PWL inyectadas (útil para depuración).
    std::string deck() const;

private:
    Circuit circuit_;
    std::vector<McuBinding> mcus_;
    std::string last_deck_;
};

}  // namespace freelectronics
