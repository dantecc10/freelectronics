// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include <gtest/gtest.h>

#include "freelectronics/circuit.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

using namespace freelectronics;

namespace {

Json sample_json() {
    return Json::parse(R"({
      "generator": "freelectronics",
      "schema_version": "1.0.0",
      "metadata": {
        "name": "blink_atmega328p",
        "sim_settings": { "step_us": 1.0, "logic_family": "CMOS_5V" }
      },
      "components": [
        { "id": "V1", "type": "dc_source", "params": { "voltage": 5.0 },
          "ui": { "x": 100, "y": 200, "rotation": 0 } },
        { "id": "R1", "type": "resistor", "params": { "ohms": 330 } },
        { "id": "D1", "type": "led", "params": { "color": "red", "vf": 1.8, "if_max": 0.02 } }
      ],
      "nets": [
        { "name": "VCC", "pins": ["V1.pos", "R1.1"] },
        { "name": "GND", "pins": ["V1.neg", "D1.cathode"] },
        { "name": "NET_ANODE", "pins": ["R1.2", "D1.anode"] }
      ],
      "probes": [ { "id": "P_LED", "target": "NET_ANODE", "type": "mixed" } ]
    })");
}

}  // namespace

TEST(CircuitTest, PinRefParseAndFormat) {
    const auto pin = PinRef::parse("U1.PB5");
    ASSERT_TRUE(pin.has_value());
    EXPECT_EQ(pin->component, "U1");
    EXPECT_EQ(pin->pin, "PB5");
    EXPECT_EQ(pin->str(), "U1.PB5");

    EXPECT_FALSE(PinRef::parse("sin_punto").has_value());
    EXPECT_FALSE(PinRef::parse(".pin").has_value());
    EXPECT_FALSE(PinRef::parse("comp.").has_value());
}

TEST(CircuitTest, JsonRoundTripPreservesTopologyAndUi) {
    const Circuit circuit = Circuit::from_json(sample_json());

    EXPECT_EQ(circuit.name, "blink_atmega328p");
    EXPECT_EQ(circuit.components.size(), 3);
    EXPECT_EQ(circuit.nets.size(), 3);
    EXPECT_EQ(circuit.sim_settings.logic_family, "CMOS_5V");
    ASSERT_TRUE(circuit.components.front().ui.has_value());
    EXPECT_EQ(circuit.components.front().ui->x, 100);

    const Json round_trip = circuit.to_json();
    EXPECT_EQ(round_trip.at("generator"), "freelectronics");
    EXPECT_EQ(round_trip.at("components").size(), 3);
    EXPECT_EQ(round_trip.at("nets").at(0).at("pins").at(0), "V1.pos");
    EXPECT_EQ(Circuit::from_json(round_trip).to_json(), round_trip);
}

TEST(CircuitTest, LookupHelpers) {
    const Circuit circuit = Circuit::from_json(sample_json());

    ASSERT_NE(circuit.find_component("R1"), nullptr);
    EXPECT_EQ(circuit.find_component("R1")->type, "resistor");
    EXPECT_EQ(circuit.find_component("nope"), nullptr);
    EXPECT_EQ(circuit.find_net("GND")->name, "GND");

    const auto led_anode = PinRef::parse("D1.anode");
    ASSERT_TRUE(led_anode.has_value());
    ASSERT_NE(circuit.net_of_pin(*led_anode), nullptr);
    EXPECT_EQ(circuit.net_of_pin(*led_anode)->name, "NET_ANODE");
}

TEST(CircuitTest, ValidationDetectsInconsistencies) {
    Json j = sample_json();
    j["components"].push_back({{"id", "R1"}, {"type", "resistor"}, {"params", {{"ohms", 100}}}});
    j["nets"].push_back({{"name", "OTRA"}, {"pins", Json::array({"V1.pos"})}});

    const Circuit circuit = Circuit::from_json(j);
    const auto errors = circuit.validate();
    EXPECT_TRUE(std::any_of(errors.begin(), errors.end(), [](const std::string& e) {
        return e.find("duplicado") != std::string::npos;
    }));
    EXPECT_TRUE(std::any_of(errors.begin(), errors.end(), [](const std::string& e) {
        return e.find("varias redes") != std::string::npos;
    }));
}

TEST(CircuitTest, InvalidPinThrows) {
    Json j = sample_json();
    j["nets"][0]["pins"][0] = "pin_mal_formado";
    EXPECT_THROW(Circuit::from_json(j), std::invalid_argument);
}
