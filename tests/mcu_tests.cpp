// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include <gtest/gtest.h>

#include "freelectronics/coordinator.hpp"
#include "freelectronics_mcu/simavr_mcu.hpp"

#include <algorithm>
#include <cmath>
#include <set>

#ifndef FREELECTRONICS_TEST_BLINK_ELF
    #define FREELECTRONICS_TEST_BLINK_ELF ""
#endif

using namespace freelectronics;
using namespace freelectronics::mcu;

namespace {

Json blink_circuit() {
    return Json::parse(R"({
      "generator": "freelectronics", "schema_version": "1.0.0",
      "metadata": { "name": "blink_led", "sim_settings": { "step_us": 1.0 } },
      "components": [
        { "id": "U1", "type": "mcu.atmega328p", "params": { "clock_hz": 16000000 } },
        { "id": "R1", "type": "resistor", "params": { "ohms": 330 } },
        { "id": "D1", "type": "led", "params": { "vf": 1.8, "if_max": 0.02 } }
      ],
      "nets": [
        { "name": "NET_LED", "pins": ["U1.PB5", "R1.1"] },
        { "name": "NET_ANODE", "pins": ["R1.2", "D1.anode"] },
        { "name": "GND", "pins": ["D1.cathode"] }
      ],
      "probes": [ { "id": "P_LED", "target": "NET_LED" } ]
    })");
}

}  // namespace

TEST(McuTest, SimavrLoadsBlinkFirmwareAndTogglesPb5) {
    SimAvrMcu mcu;
    std::string error;
    ASSERT_TRUE(mcu.load_firmware(FREELECTRONICS_TEST_BLINK_ELF, 16000000, &error)) << error;
    EXPECT_EQ(mcu.mcu_type(), "atmega328p");

    std::vector<PinTransition> transitions;
    ASSERT_TRUE(mcu.advance_to(0.03, &transitions, &error)) << error;
    ASSERT_FALSE(transitions.empty());
    EXPECT_TRUE(std::find(mcu.output_pins().begin(), mcu.output_pins().end(), "PB5") !=
                mcu.output_pins().end());

    std::set<bool> levels;
    for (const auto& transition : transitions) {
        if (transition.pin == "PB5") {
            levels.insert(transition.level);
        }
    }
    EXPECT_EQ(levels.size(), 2);
    EXPECT_NEAR(mcu.current_time_s(), 0.03, 1e-5);
}

TEST(McuTest, CoordinatorDrivesLedWithBlinkWaveform) {
    Circuit circuit = Circuit::from_json(blink_circuit());
    ASSERT_TRUE(circuit.validate().empty());

    auto mcu = std::make_shared<SimAvrMcu>();
    std::string error;
    ASSERT_TRUE(mcu->load_firmware(FREELECTRONICS_TEST_BLINK_ELF, 16000000, &error)) << error;

    McuBinding binding;
    binding.component_id = "U1";
    binding.mcu = mcu;
    binding.output_nets["PB5"] = "NET_LED";

    Coordinator coordinator(circuit);
    coordinator.add_mcu(std::move(binding));

    const auto result = coordinator.run(0.03, 1e-6);
    ASSERT_TRUE(result.ok) << result.error;
    ASSERT_FALSE(result.transitions.empty());
    const auto* drive = result.spice.vector("v(n_net_led)");
    ASSERT_NE(drive, nullptr);
    ASSERT_FALSE(drive->empty());

    const auto min = *std::min_element(drive->begin(), drive->end());
    const auto max = *std::max_element(drive->begin(), drive->end());
    EXPECT_LT(min, 0.5);
    EXPECT_GT(max, 3.0);
    EXPECT_TRUE(coordinator.deck().find("PWL(") != std::string::npos);
    EXPECT_TRUE(coordinator.deck().find("25") != std::string::npos);
}
