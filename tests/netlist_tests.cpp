// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include <gtest/gtest.h>

#include "freelectronic/netlist.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

using namespace freelectronic;

namespace {

Json circuit_json() {
    return Json::parse(R"({
      "generator": "freelectronic",
      "schema_version": "1.0.0",
      "metadata": { "name": "divisor", "sim_settings": { "step_us": 1.0 } },
      "components": [
        { "id": "V1", "type": "dc_source", "params": { "voltage": 5.0 } },
        { "id": "R1", "type": "resistor", "params": { "ohms": 1000 } },
        { "id": "R2", "type": "resistor", "params": { "ohms": 1000 } }
      ],
      "nets": [
        { "name": "VCC", "pins": ["V1.pos", "R1.1"] },
        { "name": "GND", "pins": ["V1.neg", "R2.2"] },
        { "name": "MID", "pins": ["R1.2", "R2.1"] }
      ],
      "probes": [ { "id": "P_MID", "target": "MID" } ]
    })");
}

bool contains(const std::string& haystack, std::string_view needle) {
    return haystack.find(needle) != std::string::npos;
}

}  // namespace

TEST(NetlistTest, DividerTranslationIsDeterministic) {
    const Circuit circuit = Circuit::from_json(circuit_json());
    const auto first = generate_netlist(circuit);
    const auto second = generate_netlist(circuit);

    ASSERT_TRUE(first.ok()) << testing::PrintToString(first.errors);
    EXPECT_TRUE(first.deck == second.deck);
    EXPECT_TRUE(contains(first.deck, "V1 n_vcc 0 DC 5"));
    EXPECT_TRUE(contains(first.deck, "R1 n_vcc n_mid 1000"));
    EXPECT_TRUE(contains(first.deck, "R2 n_mid 0 1000"));
    EXPECT_EQ(first.saved_vectors, std::vector<std::string>{"v(n_mid)"});
    EXPECT_TRUE(contains(first.deck, ".save time v(n_mid)"));
    EXPECT_TRUE(contains(first.deck, ".end"));
}

TEST(NetlistTest, GroundAliasesAndCapacitor) {
    Json j = circuit_json();
    j["components"][2] = {{"id", "C1"}, {"type", "capacitor"}, {"params", {{"farads", 1e-6}}}};
    j["nets"][1]["pins"] = Json::array({"V1.neg", "C1.2"});
    j["nets"][2]["pins"] = Json::array({"R1.2", "C1.1"});

    const auto netlist = generate_netlist(Circuit::from_json(j));
    ASSERT_TRUE(netlist.ok()) << testing::PrintToString(netlist.errors);
    EXPECT_TRUE(contains(netlist.deck, "C1 n_mid 0 1e-06"));
    EXPECT_EQ(node_name("GND"), "0");
    EXPECT_EQ(node_name("NET_LED"), "n_net_led");
}

TEST(NetlistTest, LedModelIsGeneratedFromVfAndCurrent) {
    Json j = circuit_json();
    j["components"][2] = {{"id", "D1"}, {"type", "led"},
                          {"params", {{"vf", 1.8}, {"if_max", 0.02}}}};
    j["nets"][1]["pins"] = Json::array({"V1.neg", "D1.cathode"});
    j["nets"][2]["pins"] = Json::array({"R1.2", "D1.anode"});

    const auto netlist = generate_netlist(Circuit::from_json(j));
    ASSERT_TRUE(netlist.ok()) << testing::PrintToString(netlist.errors);
    EXPECT_TRUE(contains(netlist.deck, "D1 n_mid 0 dmod_d1"));
    EXPECT_TRUE(contains(netlist.deck, ".model dmod_d1 D(IS="));
}

TEST(NetlistTest, ReportsUnsupportedTypeAndMissingParams) {
    Json j = circuit_json();
    j["components"][2] = {{"id", "X1"}, {"type", "mcu.atmega328p"}, {"params", Json::object()}};
    j["nets"][1]["pins"] = Json::array({"V1.neg"});
    j["nets"][2]["pins"] = Json::array({"R1.2"});
    auto netlist = generate_netlist(Circuit::from_json(j));
    EXPECT_FALSE(netlist.ok());
    EXPECT_TRUE(std::any_of(netlist.errors.begin(), netlist.errors.end(),
                            [](const std::string& e) { return e.find("no soportado") != std::string::npos; }));

    j = circuit_json();
    j["components"][1]["params"] = Json::object();
    netlist = generate_netlist(Circuit::from_json(j));
    EXPECT_FALSE(netlist.ok());
}
