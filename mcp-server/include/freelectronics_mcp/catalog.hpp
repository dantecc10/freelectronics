// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"

#include <string>
#include <vector>

namespace freelectronics::mcp {

/// Devuelve el catálogo declarativo (library/catalog.json). Se cachea tras el primer acceso.
Json load_catalog(std::string* error = nullptr);

/// Comprueba que el tipo exista en el catálogo.
bool catalog_has_component(const std::string& type);

/// Devuelve los nombres de pines declarados para un tipo, o vacío si no existe.
std::vector<std::string> catalog_pins(const std::string& type);

/// Valida los parámetros required del tipo contra el catálogo.
std::vector<std::string> validate_params(const std::string& type, const Json& params);

}  // namespace freelectronics::mcp
