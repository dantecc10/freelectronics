// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_mcp/session.hpp"

namespace freelectronics::mcp {

void Session::reset_simulation() {
    last_result = SimulationResult{};
    has_result = false;
}

}  // namespace freelectronics::mcp
