// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include <gtest/gtest.h>

#include "freelectronics/digital_engine.hpp"
#include "freelectronics_mcp/server.hpp"

#include <array>
#include <cctype>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace freelectronics;
using namespace freelectronics::mcp;

namespace {

struct GateDef {
    std::string id;
    std::string type;
    std::string a;
    std::string b;
    std::string y;
};

/// Cableado pin a pin de project/esquematico_conexiones.md (29 compuertas).
std::vector<GateDef> decoder_gates() {
    return {
        {"U1N1", "logic.not", "C", "", "~C"},
        {"U1N2", "logic.not", "B", "", "~B"},
        {"U1N3", "logic.not", "A", "", "~A"},
        {"U1N4", "logic.not", "X1_RAW", "", "X1"},
        {"U1N5", "logic.not", "X2_RAW", "", "X2"},
        {"U8X1", "logic.xor", "C", "A", "X1_RAW"},
        {"U8X2", "logic.xor", "B", "A", "X2_RAW"},
        {"U8X3", "logic.xor", "C", "B", "X3"},
        {"U2A1", "logic.and", "~C", "~A", "P1"},
        {"U2A2", "logic.and", "~C", "B", "P2"},
        {"U2A3", "logic.and", "B", "~A", "P3"},
        {"U2A4", "logic.and", "C", "~B", "P4"},
        {"U3A1", "logic.and", "P4", "A", "P5"},
        {"U3A2", "logic.and", "~B", "~A", "P6"},
        {"U3A3", "logic.and", "C", "~A", "P7"},
        {"U4O1", "logic.or", "D", "B", "T1"},
        {"U4O2", "logic.or", "T1", "X1", "SEG_A"},
        {"U4O3", "logic.or", "~C", "X2", "SEG_B"},
        {"U4O4", "logic.or", "C", "~B", "T2"},
        {"U5O1", "logic.or", "T2", "A", "SEG_C"},
        {"U5O2", "logic.or", "P1", "P3", "SEG_E"},
        {"U5O3", "logic.or", "D", "SEG_E", "T3"},
        {"U5O4", "logic.or", "P2", "P5", "T4"},
        {"U6O1", "logic.or", "T3", "T4", "SEG_D"},
        {"U6O2", "logic.or", "D", "P6", "T5"},
        {"U6O3", "logic.or", "P4", "P7", "T6"},
        {"U6O4", "logic.or", "T5", "T6", "SEG_F"},
        {"U7O1", "logic.or", "D", "X3", "T7"},
        {"U7O2", "logic.or", "T7", "P3", "SEG_G"},
    };
}

Json payload(const Json& result) {
    return Json::parse(result.at("content").at(0).at("text").get<std::string>());
}

void call(Server& server, const std::string& name, Json args) {
    const Json response = server.handle({{"jsonrpc", "2.0"}, {"id", 1},
                                         {"method", "tools/call"},
                                         {"params", {{"name", name}, {"arguments", std::move(args)}}}});
    ASSERT_TRUE(response.contains("result")) << response.dump();
    ASSERT_FALSE(response.at("result").value("isError", false))
        << response.at("result").dump();
}

void connect(Server& server, const std::string& net, const std::string& pin) {
    call(server, "net_connect", {{"net_name", net}, {"pins", Json::array({pin})}});
}

void build_decoder(Server& server) {
    const auto path = std::filesystem::temp_directory_path() / "bcd_decoder.circuit.json";
    call(server, "project_load_or_create",
         {{"path", path.string()}, {"create_if_missing", true}});

    for (const std::string input : {"D", "C", "B", "A"}) {
        call(server, "component_upsert",
             {{"id", input}, {"type", "dc_source"}, {"params", {{"voltage", 0.0}}}});
        connect(server, input, input + ".pos");
        connect(server, "GND", input + ".neg");
    }

    for (const auto& gate : decoder_gates()) {
        call(server, "component_upsert",
             {{"id", gate.id}, {"type", gate.type}, {"params", Json::object()}});
        connect(server, gate.a, gate.id + ".a");
        if (!gate.b.empty()) {
            connect(server, gate.b, gate.id + ".b");
        }
        connect(server, gate.y, gate.id + ".y");
    }
}

std::string lit_segments(Server& server) {
    call(server, "sim_run", Json::object());
    std::string lit;
    for (const char segment : std::string("abcdefg")) {
        const std::string net = "SEG_" + std::string(1, static_cast<char>(std::toupper(segment)));
        const Json response = server.handle(
            {{"jsonrpc", "2.0"}, {"id", 2}, {"method", "tools/call"},
             {"params", {{"name", "probe_read"},
                         {"arguments", {{"target", net}}}}}});
        EXPECT_TRUE(response.contains("result")) << response.dump();
        if (!response.contains("result")) {
            return {};
        }
        EXPECT_FALSE(response.at("result").value("isError", false))
            << response.at("result").dump();
        if (response.at("result").value("isError", false)) {
            return {};
        }
        const auto probe = payload(response.at("result"));
        if (probe.at("logic_state") == "HIGH") {
            lit.push_back(segment);
        }
    }
    return lit;
}

}  // namespace

TEST(DigitalTest, BcdToSevenSegmentDecoderMatchesTruthTable) {
    Server server;
    build_decoder(server);

    const std::array<std::string, 10> expected = {
        "abcdef", "bc", "abdeg", "abcdg", "bcfg",
        "acdfg", "acdefg", "abc", "abcdefg", "abcdfg"};

    for (int digit = 0; digit < 10; ++digit) {
        const int bits[4] = {(digit >> 3) & 1, (digit >> 2) & 1,
                             (digit >> 1) & 1, digit & 1};
        const std::array<std::string, 4> inputs{"D", "C", "B", "A"};
        for (int i = 0; i < 4; ++i) {
            call(server, "component_upsert",
                 {{"id", inputs[i]}, {"type", "dc_source"},
                  {"params", {{"voltage", bits[i] ? 5.0 : 0.0}}}});
        }
        EXPECT_EQ(lit_segments(server), expected[digit]) << "dígito " << digit;
    }
}

TEST(DigitalTest, CatalogExposesLogicGates) {
    Server server;
    const Json response = server.handle({{"jsonrpc", "2.0"}, {"id", 1},
                                         {"method", "resources/read"},
                                         {"params", {{"uri", "freelectronics://catalog/components"}}}});
    const auto catalog = Json::parse(response.at("result").at("contents").at(0)
                                         .at("text").get<std::string>());
    EXPECT_TRUE(catalog.at("components").contains("logic.and"));
    EXPECT_EQ(catalog.at("components").at("logic.not").at("pins").at(1), "y");
}

#ifndef FREELECTRONICS_EXAMPLE_BCD
    #define FREELECTRONICS_EXAMPLE_BCD ""
#endif

TEST(DigitalTest, ScheduledInputsAndPropagationDelay) {
    const Json j = Json::parse(R"({
      "generator": "freelectronics", "schema_version": "1.0.0",
      "metadata": { "name": "retardo", "sim_settings": { "logic_family": "TTL_5V" } },
      "components": [
        { "id": "IN", "type": "dc_source", "params": {
            "voltage": 0.0,
            "schedule": [ { "t_us": 100.0, "voltage": 5.0 } ] } },
        { "id": "G1", "type": "logic.not", "params": { "delay_ns": 50.0 } }
      ],
      "nets": [
        { "name": "IN_N", "pins": ["IN.pos", "G1.a"] },
        { "name": "OUT_N", "pins": ["G1.y"] },
        { "name": "GND", "pins": ["IN.neg"] }
      ],
      "probes": []
    })");
    const Circuit circuit = Circuit::from_json(j);
    const DigitalEngine engine(circuit);
    const auto result = engine.run_timed(0.0002, 1e-9);

    ASSERT_TRUE(result.ok) << result.error;
    EXPECT_GT(result.event_count, 2);

    const auto in = result.waveforms.at("IN_N");
    ASSERT_EQ(in.size(), 2);
    EXPECT_NEAR(in[1].first, 100e-6, 1e-9);
    EXPECT_TRUE(in[1].second);

    const auto out = result.waveforms.at("OUT_N");
    ASSERT_GE(out.size(), 2);
    EXPECT_NEAR(out[1].first, 50e-9, 1e-12);   // retardo inicial del inversor
    EXPECT_TRUE(out[1].second);
    EXPECT_NEAR(out.back().first, 100e-6 + 50e-9, 1e-12);
    EXPECT_FALSE(out.back().second);

    const auto [high, low] = engine.voltage_levels();
    EXPECT_DOUBLE_EQ(high, 3.5);
    EXPECT_DOUBLE_EQ(low, 0.2);
}

#ifdef FREELECTRONICS_HAVE_SPICE

TEST(DigitalTest, AnalogLoadsAndEsp32DividerFromRealCircuit) {
    Server server;
    const auto path = std::filesystem::path(FREELECTRONICS_EXAMPLE_BCD);
    ASSERT_TRUE(std::filesystem::exists(path)) << path.string();

    Json response = server.handle({{"jsonrpc", "2.0"}, {"id", 1},
                                   {"method", "tools/call"},
                                   {"params", {{"name", "project_load_or_create"},
                                               {"arguments", {{"path", path.string()},
                                                              {"create_if_missing", false}}}}}});
    ASSERT_FALSE(response.at("result").value("isError", false)) << response.dump();

    response = server.handle({{"jsonrpc", "2.0"}, {"id", 2},
                              {"method", "tools/call"},
                              {"params", {{"name", "sim_run"},
                                          {"arguments", {{"duration_ms", 1.0}}}}}});
    ASSERT_FALSE(response.at("result").value("isError", false)) << response.dump();
    const auto summary = payload(response.at("result"));
    EXPECT_GT(summary.at("digital_events").get<unsigned>(), 10);

    std::string lit;
    for (const char segment : std::string("ABCDEFG")) {
        response = server.handle({{"jsonrpc", "2.0"}, {"id", 3},
                                  {"method", "tools/call"},
                                  {"params", {{"name", "probe_read"},
                                              {"arguments", {{"target", "SEG_" + std::string(1, segment)}}}}}});
        const auto probe = payload(response.at("result"));
        if (probe.at("logic_state") == "HIGH") {
            lit.push_back(static_cast<char>(segment + 32));
        }
    }
    EXPECT_EQ(lit, "acdfg");

    response = server.handle({{"jsonrpc", "2.0"}, {"id", 4},
                              {"method", "tools/call"},
                              {"params", {{"name", "probe_read"},
                                          {"arguments", {{"target", "ESP_A"}}}}}});
    ASSERT_FALSE(response.at("result").value("isError", false)) << response.dump();
    const auto divider = payload(response.at("result"));
    EXPECT_NEAR(divider.at("max_v").get<double>(), 3.3, 0.3);
}
#endif
