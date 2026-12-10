// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include <gtest/gtest.h>

#include "freelectronics/circuit.hpp"
#include "freelectronics/netlist.hpp"
#include "freelectronics/spice_engine.hpp"

#include <algorithm>
#include <cmath>
#include <string>

using namespace freelectronics;

namespace {

SpiceEngine make_engine() {
    SpiceEngine engine;
    engine.set_library_path(FREELECTRONICS_TEST_NGSPICE_LIBRARY);
    return engine;
}

SimulationResult run_circuit(const Json& j, double stop_s = 0.005, double step_s = 1e-6) {
    auto netlist = generate_netlist(Circuit::from_json(j));
    EXPECT_TRUE(netlist.ok()) << testing::PrintToString(netlist.errors);
    SimulationResult result;
    std::string error;
    EXPECT_TRUE(make_engine().run(netlist.deck, stop_s, step_s, &result, &error)) << error;
    return result;
}

Json divider_json() {
    return Json::parse(R"({
      "generator": "freelectronics", "schema_version": "1.0.0",
      "metadata": { "name": "divisor" },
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

}  // namespace

TEST(SpiceEngineTest, LoadsLibraryAndReportsVersionlessApi) {
    auto engine = make_engine();
    std::string error;
    ASSERT_TRUE(engine.initialize(&error)) << error;
    EXPECT_TRUE(engine.is_initialized());
}

TEST(SpiceEngineTest, ResistiveDividerGivesHalfSupply) {
    auto j = divider_json();
    j["components"][2]["params"]["ohms"] = 3000.0;
    const auto result = run_circuit(j);

    ASSERT_TRUE(result.ok) << result.message;
    const auto* mid = result.vector("v(n_mid)");
    ASSERT_NE(mid, nullptr) << "el engine no devolvió v(n_mid)";
    ASSERT_FALSE(mid->empty());
    EXPECT_NEAR(mid->back(), 5.0 * 3000.0 / 4000.0, 0.01);

    const auto time = result.time();
    ASSERT_FALSE(time.empty());
    EXPECT_GT(time.back(), 0.0);
    EXPECT_TRUE(std::is_sorted(time.begin(), time.end()));
    EXPECT_NEAR(result.final_time_s, time.back(), 1e-12);
}

TEST(SpiceEngineTest, RcCircuitChargesTowardsSupply) {
    Json j = divider_json();
    j["components"][2] = {{"id", "C1"}, {"type", "capacitor"}, {"params", {{"farads", 1e-6}}}};
    j["nets"][1]["pins"] = Json::array({"V1.neg", "C1.2"});
    j["nets"][2]["pins"] = Json::array({"R1.2", "C1.1"});

    const auto result = run_circuit(j, 0.005, 1e-6);
    ASSERT_TRUE(result.ok) << result.message;
    const auto* out = result.vector("v(n_mid)");
    ASSERT_NE(out, nullptr);
    ASSERT_GT(out->size(), 10);

    EXPECT_LT((*out)[1], 0.5);                 // arranca descargado
    EXPECT_NEAR(out->back(), 5.0 * (1.0 - std::exp(-5.0)), 0.05);
}

TEST(SpiceEngineTest, ReportsFailureForBrokenNetlist) {
    SimulationResult result;
    std::string error;
    auto engine = make_engine();
    EXPECT_FALSE(engine.run("* deck sin elementos\n.end\n", 0.001, 1e-6, &result, &error));
    EXPECT_TRUE(result.ok == false || result.vectors.empty());
}
