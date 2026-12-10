// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronic/spice_engine.hpp"

namespace freelectronic {

struct SpiceEngine::Impl {};

SpiceEngine::SpiceEngine() : impl_(new Impl) {}
SpiceEngine::SpiceEngine(SpiceEngine&&) noexcept = default;
SpiceEngine& SpiceEngine::operator=(SpiceEngine&&) noexcept = default;
SpiceEngine::~SpiceEngine() = default;

void SpiceEngine::set_library_path(std::filesystem::path) {}

bool SpiceEngine::initialize(std::string* error) {
    if (error != nullptr) {
        *error = "libngspice no disponible en esta compilación";
    }
    return false;
}

bool SpiceEngine::is_initialized() const noexcept {
    return false;
}

bool SpiceEngine::run(const std::string&, double, double, SimulationResult* result,
                      std::string* error) {
    if (result != nullptr) {
        *result = SimulationResult{};
    }
    if (error != nullptr) {
        *error = "libngspice no disponible en esta compilación";
    }
    return false;
}

std::string SpiceEngine::output() const {
    return {};
}

}  // namespace freelectronic
