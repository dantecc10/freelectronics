// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"

namespace freelectronics {

struct AutoLayoutOptions {
    int origin_x = 40;
    int origin_y = 40;
    int col_spacing = 190;
    int row_spacing = 90;
};

/// True si el pin se trata como salida (derecha) en layout/símbolos.
bool is_output_pin(std::string_view component_type, std::string_view pin_name);

/// Asigna ui.x/y por profundidad del grafo (fuentes a la izquierda).
/// Preserva ui.rotation si ya existía; si no, deja rotation=0.
void apply_auto_layout(Circuit& circuit, const AutoLayoutOptions& options = {});

}  // namespace freelectronics
