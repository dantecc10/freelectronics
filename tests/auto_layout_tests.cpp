// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics/auto_layout.hpp"
#include "freelectronics/circuit.hpp"

#include <gtest/gtest.h>

#include <filesystem>

#ifndef FREELECTRONICS_SOURCE_DIR
#define FREELECTRONICS_SOURCE_DIR "."
#endif

using namespace freelectronics;

TEST(AutoLayoutTest, OutputPinHeuristic) {
    EXPECT_TRUE(is_output_pin("logic.and", "y"));
    EXPECT_FALSE(is_output_pin("logic.and", "a"));
    EXPECT_TRUE(is_output_pin("resistor", "2"));
    EXPECT_FALSE(is_output_pin("resistor", "1"));
    EXPECT_TRUE(is_output_pin("dc_source", "pos"));
}

TEST(AutoLayoutTest, PlacesSourcesLeftOfLogic) {
    Circuit circuit = Circuit::from_json(Json::parse(R"({
      "generator": "freelectronics",
      "schema_version": "1.0.0",
      "components": [
        {"id": "V1", "type": "dc_source", "params": {"voltage": 5.0}},
        {"id": "G1", "type": "logic.not", "params": {}},
        {"id": "G2", "type": "logic.not", "params": {}}
      ],
      "nets": [
        {"name": "N1", "pins": ["V1.pos", "G1.a"]},
        {"name": "N2", "pins": ["G1.y", "G2.a"]}
      ],
      "probes": []
    })"));

    apply_auto_layout(circuit, AutoLayoutOptions{40, 40, 190, 90});

    const auto* v1 = circuit.find_component("V1");
    const auto* g1 = circuit.find_component("G1");
    const auto* g2 = circuit.find_component("G2");
    ASSERT_NE(v1, nullptr);
    ASSERT_NE(g1, nullptr);
    ASSERT_NE(g2, nullptr);
    ASSERT_TRUE(v1->ui && g1->ui && g2->ui);

    EXPECT_EQ(v1->ui->x, 40);
    EXPECT_EQ(g1->ui->x, 230);
    EXPECT_EQ(g2->ui->x, 420);
    EXPECT_LT(v1->ui->x, g1->ui->x);
    EXPECT_LT(g1->ui->x, g2->ui->x);
}

TEST(AutoLayoutTest, PreservesRotation) {
    Circuit circuit = Circuit::from_json(Json::parse(R"({
      "generator": "freelectronics",
      "schema_version": "1.0.0",
      "components": [
        {"id": "R1", "type": "resistor", "params": {"ohms": 1000},
         "ui": {"x": 10, "y": 10, "rotation": 90}}
      ],
      "nets": [],
      "probes": []
    })"));

    apply_auto_layout(circuit);
    ASSERT_TRUE(circuit.components.front().ui);
    EXPECT_EQ(circuit.components.front().ui->rotation, 90);
}

TEST(AutoLayoutTest, RoundTripUiOnDividerFile) {
    const auto path = std::filesystem::path(FREELECTRONICS_SOURCE_DIR) / "examples" / "divider.circuit.json";
    if (!std::filesystem::exists(path)) {
        GTEST_SKIP() << "divider example missing";
    }
    Circuit circuit = Circuit::load(path);
    apply_auto_layout(circuit);
    for (const auto& component : circuit.components) {
        ASSERT_TRUE(component.ui);
        EXPECT_GE(component.ui->x, 0);
        EXPECT_GE(component.ui->y, 0);
    }
    const auto json = circuit.to_json();
    Circuit again = Circuit::from_json(json);
    ASSERT_EQ(again.components.size(), circuit.components.size());
    for (std::size_t i = 0; i < circuit.components.size(); ++i) {
        EXPECT_EQ(again.components[i].ui->x, circuit.components[i].ui->x);
        EXPECT_EQ(again.components[i].ui->y, circuit.components[i].ui->y);
    }
}
