// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronic/circuit.hpp"
#include "freelectronic/spice_engine.hpp"

#include <filesystem>
#include <string>
#include <unordered_map>

namespace freelectronic::mcp {

/// Estado compartido entre tools y resources del servidor MCP.
struct Session {
    Circuit circuit;
    std::filesystem::path project_path;
    bool has_project = false;

    std::unordered_map<std::string, std::filesystem::path> flashed_firmware;

    SimulationResult last_result;
    bool has_result = false;

    void reset_simulation();
};

}  // namespace freelectronic::mcp
