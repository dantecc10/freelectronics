// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace freelectronics {

struct SimulationResult {
    bool ok = false;
    std::string message;
    double requested_stop_s = 0.0;
    double final_time_s = 0.0;
    /// Nombre de vector SPICE -> muestras (por ejemplo "time", "v(n_vcc)").
    std::unordered_map<std::string, std::vector<double>> vectors;

    const std::vector<double>* vector(std::string_view name) const;
    std::vector<double> time() const;
};

/// Wrapper de libngspice cargada dinámicamente (sin enlazado en tiempo de compilación).
class SpiceEngine {
public:
    SpiceEngine();
    ~SpiceEngine();

    SpiceEngine(const SpiceEngine&) = delete;
    SpiceEngine& operator=(const SpiceEngine&) = delete;
    SpiceEngine(SpiceEngine&&) noexcept;
    SpiceEngine& operator=(SpiceEngine&&) noexcept;

    /// Ruta explícita; si está vacía se busca en FREELECTRONICS_NGSPICE_LIBRARY y en el sistema.
    void set_library_path(std::filesystem::path path);

    /// Carga la librería y enlaza los símbolos. Idempotente.
    bool initialize(std::string* error = nullptr);

    bool is_initialized() const noexcept;

    /// Ejecuta una simulación transitoria del deck. Inserta '.tran' antes de '.end'.
    bool run(const std::string& netlist, double stop_s, double step_s,
             SimulationResult* result, std::string* error = nullptr);

    /// Salida acumulada de ngspice (printf/fprintf) de la última simulación.
    std::string output() const;

private:
    struct Impl;
    Impl* impl_;
};

}  // namespace freelectronics
