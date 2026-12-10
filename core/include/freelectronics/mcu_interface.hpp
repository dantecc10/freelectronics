// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace freelectronics {

/// Cambio de nivel en un pin digital del MCU, con marca de tiempo cycle-accurate.
struct PinTransition {
    std::string pin;      ///< p. ej. "PB5"
    bool level = false;
    double time_s = 0.0;
    std::uint64_t cycle = 0;
};

/// Interfaz abstracta para emuladores de MCU (simavr en la fase 1).
class McuInterface {
public:
    virtual ~McuInterface() = default;

    virtual std::string mcu_type() const = 0;

    /// Carga un .elf/.hex y configura el reloj en herzios.
    virtual bool load_firmware(const std::filesystem::path& path, double clock_hz,
                               std::string* error = nullptr) = 0;

    /// Avanza el CPU hasta 'time_s'. Registra los cambios de pins en 'transitions'.
    virtual bool advance_to(double time_s, std::vector<PinTransition>* transitions,
                            std::string* error = nullptr) = 0;

    /// Niveles aplicados a pins configurados como entrada.
    virtual void set_digital_input(std::string_view pin, bool level) = 0;

    /// Pins que el firmware ha configurado como salida digital.
    virtual std::vector<std::string> output_pins() const = 0;

    virtual double current_time_s() const = 0;
};

}  // namespace freelectronics
