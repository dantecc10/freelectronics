// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/mcu_interface.hpp"

#include <memory>
#include <string>

namespace freelectronics::mcu {

/// Backend de emulación AVR basado en simavr (AVR / ATmega328P).
class SimAvrMcu final : public McuInterface {
public:
    explicit SimAvrMcu(std::string default_mcu = "atmega328p");
    ~SimAvrMcu() override;

    SimAvrMcu(const SimAvrMcu&) = delete;
    SimAvrMcu& operator=(const SimAvrMcu&) = delete;

    std::string mcu_type() const override;
    bool load_firmware(const std::filesystem::path& path, double clock_hz,
                       std::string* error = nullptr) override;
    bool advance_to(double time_s, std::vector<PinTransition>* transitions,
                    std::string* error = nullptr) override;
    void set_digital_input(std::string_view pin, bool level) override;
    std::vector<std::string> output_pins() const override;
    double current_time_s() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace freelectronics::mcu
