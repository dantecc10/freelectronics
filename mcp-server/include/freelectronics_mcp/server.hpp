// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"
#include "freelectronics_mcp/session.hpp"

namespace freelectronics::mcp {

/// Servidor MCP sobre JSON-RPC 2.0. El transporte (stdio) vive en main.cpp.
class Server {
public:
    Server();

    /// Maneja una petición JSON-RPC y devuelve la respuesta (o Json::null para notificaciones).
    Json handle(const Json& request);

    Session& session() noexcept { return session_; }
    const Session& session() const noexcept { return session_; }

    static constexpr const char* protocol_version = "2024-11-05";

private:
    Session session_;

    Json tools_list() const;
    Json resources_list() const;
    Json call_tool(const std::string& name, const Json& arguments);
    Json read_resource(const std::string& uri) const;

    Json tool_project_load_or_create(const Json& args);
    Json tool_component_upsert(const Json& args);
    Json tool_net_connect(const Json& args);
    Json tool_net_disconnect(const Json& args);
    Json tool_mcu_flash(const Json& args);
    Json tool_sim_run(const Json& args);
    Json tool_probe_read(const Json& args) const;

    Json circuit_state_resource() const;
    Json catalog_resource() const;
};

}  // namespace freelectronics::mcp
