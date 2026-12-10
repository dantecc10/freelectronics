// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics/circuit.hpp"
#include "freelectronics/netlist.hpp"
#include "freelectronics/spice_engine.hpp"

#include <algorithm>
#include <format>
#include <iostream>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>

namespace {

struct Options {
    std::filesystem::path circuit;
    bool netlist_only = false;
    double duration_ms = 10.0;
    double step_us = 1.0;
    std::string library;
};

void usage(std::string_view program) {
    std::cerr << "Uso: " << program << " --circuit <archivo.circuit.json> [opciones]\n"
              << "  --netlist-only          Solo imprime el deck SPICE y sale\n"
              << "  --duration <ms>         Duración de la simulación (por defecto 10 ms)\n"
              << "  --step <us>             Paso transitorio (por defecto 1 us)\n"
              << "  --library <ruta>        Ruta explícita a libngspice\n"
              << "  --help                  Muestra esta ayuda\n";
}

std::optional<Options> parse(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        auto next = [&]() -> std::string_view {
            if (i + 1 >= argc) {
                throw std::runtime_error("falta valor para " + std::string(arg));
            }
            return argv[++i];
        };
        if (arg == "--circuit") {
            options.circuit = std::string(next());
        } else if (arg == "--netlist-only") {
            options.netlist_only = true;
        } else if (arg == "--duration") {
            options.duration_ms = std::stod(std::string(next()));
        } else if (arg == "--step") {
            options.step_us = std::stod(std::string(next()));
        } else if (arg == "--library") {
            options.library = std::string(next());
        } else if (arg == "--help") {
            usage(argv[0]);
            return std::nullopt;
        } else {
            throw std::runtime_error("opción desconocida: " + std::string(arg));
        }
    }
    if (options.circuit.empty()) {
        throw std::runtime_error("se requiere --circuit");
    }
    return options;
}

struct Summary {
    double min = 0.0;
    double max = 0.0;
    double avg = 0.0;
    std::size_t samples = 0;
};

Summary summarize(const std::vector<double>& values) {
    Summary summary;
    if (values.empty()) {
        return summary;
    }
    summary.min = *std::min_element(values.begin(), values.end());
    summary.max = *std::max_element(values.begin(), values.end());
    summary.avg = std::accumulate(values.begin(), values.end(), 0.0) / values.size();
    summary.samples = values.size();
    return summary;
}

}  // namespace

int main(int argc, char** argv) {
    using namespace freelectronics;

    try {
        const auto parsed = parse(argc, argv);
        if (!parsed) {
            return 0;
        }
        const auto& options = *parsed;

        const Circuit circuit = Circuit::load(options.circuit);
        for (const auto& error : circuit.validate()) {
            std::cerr << "error de circuito: " << error << '\n';
        }
        if (!circuit.validate().empty()) {
            return 1;
        }

        const auto netlist = generate_netlist(circuit);
        for (const auto& error : netlist.errors) {
            std::cerr << "error de netlist: " << error << '\n';
        }
        if (!netlist.ok()) {
            return 1;
        }

        if (options.netlist_only) {
            std::cout << netlist.deck;
            return 0;
        }

        SpiceEngine engine;
        if (!options.library.empty()) {
            engine.set_library_path(options.library);
        }
        SimulationResult result;
        std::string error;
        const double step_s = options.step_us * 1e-6;
        if (!engine.run(netlist.deck, options.duration_ms * 1e-3, step_s, &result, &error)) {
            std::cerr << "error de simulación: " << error << '\n';
            return 2;
        }

        std::cout << std::format("tiempo simulado: {:.6g} s ({} muestras)\n",
                                 result.final_time_s, result.time().size());
        for (const auto& probe : circuit.probes) {
            const auto pin = PinRef::parse(probe.target);
            const Net* net = pin ? circuit.net_of_pin(*pin) : circuit.find_net(probe.target);
            if (net == nullptr) {
                continue;
            }
            const std::string vector = "v(" + node_name(net->name) + ")";
            const auto* samples = result.vector(vector);
            if (samples == nullptr) {
                std::cout << std::format("sonda {}: sin datos ({})\n", probe.id, vector);
                continue;
            }
            const auto s = summarize(*samples);
            std::cout << std::format("sonda {} [{}]: min={:.6g} V max={:.6g} V avg={:.6g} V "
                                     "(n={})\n",
                                     probe.id, vector, s.min, s.max, s.avg, s.samples);
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        usage(argv[0]);
        return 1;
    }
}
