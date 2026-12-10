// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include <gtest/gtest.h>

#include "freelectronics_mcp/server.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

using namespace freelectronics;
using namespace freelectronics::mcp;

namespace {

Json request(Server& server, const std::string& method, Json params = Json::object()) {
    const Json response = server.handle({{"jsonrpc", "2.0"}, {"id", 1},
                                         {"method", method}, {"params", std::move(params)}});
    EXPECT_TRUE(response.contains("result")) << response.dump();
    return response.at("result");
}

Json call_tool(Server& server, const std::string& name, Json args = Json::object()) {
    return request(server, "tools/call", {{"name", name}, {"arguments", std::move(args)}});
}

std::string tool_text(const Json& result) {
    EXPECT_TRUE(result.contains("content"));
    EXPECT_FALSE(result.at("content").empty());
    return result.at("content").at(0).at("text").get<std::string>();
}

Json tool_payload(const Json& result) {
    return Json::parse(tool_text(result));
}

std::filesystem::path temp_project() {
    const auto dir = std::filesystem::temp_directory_path() / "freelectronics_mcp_sprint2";
    std::filesystem::create_directories(dir);
    return dir / "test.circuit.json";
}

void build_divider(Server& server) {
    auto r = call_tool(server, "project_load_or_create",
                       {{"path", temp_project().string()}, {"create_if_missing", true}});
    EXPECT_FALSE(r.value("isError", false)) << r.dump();

    r = call_tool(server, "component_upsert",
                  {{"id", "V1"}, {"type", "dc_source"}, {"params", {{"voltage", 5.0}}}});
    EXPECT_FALSE(r.value("isError", false)) << r.dump();
    r = call_tool(server, "component_upsert",
                  {{"id", "R1"}, {"type", "resistor"}, {"params", {{"ohms", 1000}}}});
    EXPECT_FALSE(r.value("isError", false)) << r.dump();
    r = call_tool(server, "component_upsert",
                  {{"id", "R2"}, {"type", "resistor"}, {"params", {{"ohms", 3000}}}});
    EXPECT_FALSE(r.value("isError", false)) << r.dump();

    r = call_tool(server, "net_connect",
                  {{"net_name", "VCC"}, {"pins", Json::array({"V1.pos", "R1.1"})}});
    EXPECT_FALSE(r.value("isError", false)) << r.dump();
    r = call_tool(server, "net_connect",
                  {{"net_name", "GND"}, {"pins", Json::array({"V1.neg", "R2.2"})}});
    EXPECT_FALSE(r.value("isError", false)) << r.dump();
    r = call_tool(server, "net_connect",
                  {{"net_name", "MID"}, {"pins", Json::array({"R1.2", "R2.1"})}});
    EXPECT_FALSE(r.value("isError", false)) << r.dump();
}

}  // namespace

TEST(McpTest, InitializeAdvertisesToolsAndResources) {
    Server server;
    const auto result = request(server, "initialize");
    EXPECT_EQ(result.at("protocolVersion"), Server::protocol_version);
    EXPECT_EQ(result.at("serverInfo").at("name"), "freelectronics-mcp");
    EXPECT_TRUE(result.at("capabilities").contains("tools"));
    EXPECT_TRUE(result.at("capabilities").contains("resources"));
}

TEST(McpTest, ListsSevenToolsAndTwoResources) {
    Server server;
    const auto tools = request(server, "tools/list").at("tools");
    EXPECT_EQ(tools.size(), 7);
    std::vector<std::string> names;
    for (const auto& tool : tools) {
        names.push_back(tool.at("name").get<std::string>());
    }
    for (const auto* expected : {"project_load_or_create", "component_upsert", "net_connect",
                                 "net_disconnect", "mcu_flash", "sim_run", "probe_read"}) {
        EXPECT_TRUE(std::find(names.begin(), names.end(), expected) != names.end()) << expected;
    }

    const auto resources = request(server, "resources/list").at("resources");
    ASSERT_EQ(resources.size(), 2);
    EXPECT_EQ(resources.at(0).at("uri"), "freelectronics://circuit/state");
    EXPECT_EQ(resources.at(1).at("uri"), "freelectronics://catalog/components");
}

TEST(McpTest, BuildsCircuitThroughToolsAndReadsItBack) {
    Server server;
    build_divider(server);

    const auto result = request(server, "resources/read",
                                {{"uri", "freelectronics://circuit/state"}});
    const auto text = result.at("contents").at(0).at("text").get<std::string>();
    const Json state = Json::parse(text);
    EXPECT_EQ(state.at("components").size(), 3);
    EXPECT_EQ(state.at("nets").size(), 3);
    EXPECT_TRUE(state.contains("live_state"));
    EXPECT_EQ(server.session().circuit.sim_settings.step_us, 1.0);
}

TEST(McpTest, CatalogResourceExposesPinsAndParams) {
    Server server;
    const auto result = request(server, "resources/read",
                                {{"uri", "freelectronics://catalog/components"}});
    const Json catalog = Json::parse(result.at("contents").at(0).at("text").get<std::string>());
    ASSERT_TRUE(catalog.at("components").contains("resistor"));
    EXPECT_EQ(catalog.at("components").at("resistor").at("pins").at(0), "1");
    EXPECT_TRUE(catalog.at("components").at("resistor").at("params").contains("ohms"));
}

TEST(McpTest, ComponentUpsertValidatesCatalog) {
    Server server;
    call_tool(server, "project_load_or_create",
              {{"path", temp_project().string()}, {"create_if_missing", true}});

    auto result = call_tool(server, "component_upsert",
                            {{"id", "R1"}, {"type", "resistor"}, {"params", Json::object()}});
    EXPECT_TRUE(result.value("isError", false));
    EXPECT_TRUE(tool_text(result).find("ohms") != std::string::npos);

    result = call_tool(server, "component_upsert",
                       {{"id", "R1"}, {"type", "resistor"}, {"params", {{"ohms", 100}}}});
    EXPECT_FALSE(result.value("isError", false));
    EXPECT_TRUE(tool_payload(result).at("created").get<bool>());

    result = call_tool(server, "component_upsert",
                       {{"id", "R1"}, {"type", "resistor"}, {"params", {{"ohms", 220}}}});
    EXPECT_FALSE(result.value("isError", false));
    EXPECT_FALSE(tool_payload(result).at("created").get<bool>());
}

#ifdef FREELECTRONICS_HAVE_SPICE

TEST(McpTest, SimRunAndProbeReadReturnElectricalMetrics) {
    Server server;
    build_divider(server);

    auto result = call_tool(server, "sim_run", {{"duration_ms", 1.0}});
    ASSERT_FALSE(result.value("isError", false)) << result.dump();
    const auto summary = tool_payload(result);
    EXPECT_GT(summary.at("samples").get<unsigned>(), 100);

    result = call_tool(server, "probe_read", {{"target", "MID"}});
    ASSERT_FALSE(result.value("isError", false)) << result.dump();
    const auto probe = tool_payload(result);
    EXPECT_NEAR(probe.at("avg_v").get<double>(), 3.75, 0.01);
    EXPECT_EQ(probe.at("logic_state"), "HIGH");
    EXPECT_FALSE(probe.at("samples").empty());
}

TEST(McpTest, ProbeReadHonoursWindowAndPinTargets) {
    Server server;
    build_divider(server);
    call_tool(server, "sim_run", {{"duration_ms", 1.0}});

    const auto result = call_tool(server, "probe_read",
                                  {{"target", "R1.2"}, {"window_ms", 0.1}});
    ASSERT_FALSE(result.value("isError", false)) << result.dump();
    const auto probe = tool_payload(result);
    EXPECT_EQ(probe.at("node"), "n_mid");
    EXPECT_LT(probe.at("sample_count").get<unsigned>(), 200);
    EXPECT_NEAR(probe.at("max_v").get<double>(), 3.75, 0.01);
}

#endif

TEST(McpTest, NetDisconnectRemovesOnlyRequestedPins) {
    Server server;
    build_divider(server);

    const auto result = call_tool(server, "net_disconnect",
                                  {{"pins", Json::array({"R2.2"})}});
    ASSERT_FALSE(result.value("isError", false)) << result.dump();
    const auto summary = tool_payload(result);
    EXPECT_EQ(summary.at("removed"), 1);
    EXPECT_EQ(server.session().circuit.components.size(), 3);
    EXPECT_TRUE(server.session().circuit.net_of_pin(PinRef{"R2", "2"}) == nullptr);
}

TEST(McpTest, McuFlashRegistersFirmware) {
    Server server;
    call_tool(server, "project_load_or_create",
              {{"path", temp_project().string()}, {"create_if_missing", true}});
    call_tool(server, "component_upsert",
              {{"id", "U1"}, {"type", "mcu.atmega328p"},
               {"params", {{"clock_hz", 16000000}}}});

    const auto firmware = std::filesystem::temp_directory_path() / "blink.elf";
    { std::ofstream(firmware) << "ELF"; }

    auto result = call_tool(server, "mcu_flash",
                            {{"component_id", "U1"}, {"firmware_path", firmware.string()}});
    EXPECT_FALSE(result.value("isError", false)) << result.dump();
    EXPECT_TRUE(server.session().flashed_firmware.contains("U1"));

    result = call_tool(server, "mcu_flash",
                       {{"component_id", "V1"}, {"firmware_path", firmware.string()}});
    EXPECT_TRUE(result.value("isError", false));
}

TEST(McpTest, ProtocolErrorsAreReported) {
    Server server;

    auto response = server.handle({{"jsonrpc", "2.0"}, {"id", 7}, {"method", "unknown/method"}});
    EXPECT_EQ(response.at("error").at("code"), -32601);
    EXPECT_EQ(response.at("id"), 7);

    response = server.handle({{"jsonrpc", "1.0"}, {"id", 8}, {"method", "ping"}});
    EXPECT_EQ(response.at("error").at("code"), -32600);

    response = server.handle({{"jsonrpc", "2.0"}, {"id", 9}, {"method", "tools/call"},
                              {"params", {{"name", "no_existe"}}}});
    EXPECT_TRUE(response.at("result").at("isError").get<bool>());

    const auto notification = server.handle(
        {{"jsonrpc", "2.0"}, {"method", "notifications/initialized"}});
    EXPECT_TRUE(notification.is_null());
}

#ifdef FREELECTRONICS_HAVE_SIMAVR

TEST(McpTest, SimRunCoSimulatesFlashedBlinkFirmware) {
    Server server;
    call_tool(server, "project_load_or_create",
              {{"path", temp_project().string()}, {"create_if_missing", true}});
    call_tool(server, "component_upsert",
              {{"id", "U1"}, {"type", "mcu.atmega328p"},
               {"params", {{"clock_hz", 16000000}}}});
    call_tool(server, "component_upsert",
              {{"id", "R1"}, {"type", "resistor"}, {"params", {{"ohms", 330}}}});
    call_tool(server, "component_upsert",
              {{"id", "D1"}, {"type", "led"}, {"params", {{"vf", 1.8}, {"if_max", 0.02}}}});
    call_tool(server, "net_connect",
              {{"net_name", "NET_LED"}, {"pins", Json::array({"U1.PB5", "R1.1"})}});
    call_tool(server, "net_connect",
              {{"net_name", "NET_ANODE"}, {"pins", Json::array({"R1.2", "D1.anode"})}});
    call_tool(server, "net_connect",
              {{"net_name", "GND"}, {"pins", Json::array({"D1.cathode"})}});

    auto result = call_tool(server, "mcu_flash",
                            {{"component_id", "U1"},
                             {"firmware_path", FREELECTRONICS_BLINK_ELF}});
    ASSERT_FALSE(result.value("isError", false)) << result.dump();

    result = call_tool(server, "sim_run", {{"duration_ms", 30.0}});
    ASSERT_FALSE(result.value("isError", false)) << result.dump();
    const auto summary = tool_payload(result);
    EXPECT_GT(summary.at("mcu_transitions").get<unsigned>(), 2);

    result = call_tool(server, "probe_read", {{"target", "NET_LED"}});
    ASSERT_FALSE(result.value("isError", false)) << result.dump();
    const auto probe = tool_payload(result);
    EXPECT_LT(probe.at("min_v").get<double>(), 0.5);
    EXPECT_GT(probe.at("max_v").get<double>(), 3.0);
    EXPECT_NEAR(probe.at("frequency_hz").get<double>(), 50.0, 10.0);
}

#endif
