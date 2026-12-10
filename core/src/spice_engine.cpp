// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronic/spice_engine.hpp"

#include "freelectronic/dynamic_library.hpp"

#include <ngspice/sharedspice.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <format>
#include <mutex>
#include <vector>

namespace freelectronic {
namespace {

const char* kSymbolInit = "ngSpice_Init";
const char* kSymbolCommand = "ngSpice_Command";
const char* kSymbolCirc = "ngSpice_Circ";
const char* kSymbolVecInfo = "ngGet_Vec_Info";
const char* kSymbolCurPlot = "ngSpice_CurPlot";
const char* kSymbolAllVecs = "ngSpice_AllVecs";
const char* kSymbolRunning = "ngSpice_running";

std::vector<std::filesystem::path> library_candidates() {
    std::vector<std::filesystem::path> candidates;
    if (const char* env = std::getenv("FREELECTRON_NGSPICE_LIBRARY")) {
        candidates.emplace_back(env);
    }
    candidates.emplace_back("libngspice" + DynamicLibrary::default_extension());
#if defined(__APPLE__)
    candidates.emplace_back("/opt/homebrew/lib/libngspice.dylib");
    candidates.emplace_back("/usr/local/lib/libngspice.dylib");
#elif !defined(_WIN32)
    candidates.emplace_back("/usr/lib/x86_64-linux-gnu/libngspice.so");
    candidates.emplace_back("/usr/lib/libngspice.so");
    candidates.emplace_back("/usr/local/lib/libngspice.so");
#endif
    return candidates;
}

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::vector<std::string> insert_tran(const std::string& deck, double stop_s, double step_s) {
    // UIC: arranca desde condiciones iniciales cero para que los circuitos RC
    // muestren la carga transitoria en lugar del punto de operación DC.
    const std::string card = std::format(".tran {} {} UIC", step_s, stop_s);
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= deck.size()) {
        const auto end = deck.find('\n', start);
        const std::string line = deck.substr(start, end == std::string::npos ? std::string::npos
                                                                              : end - start);
        lines.push_back(line);
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }

    std::vector<std::string> out;
    bool inserted = false;
    for (const auto& line : lines) {
        const std::string stripped = trim(line);
        std::string lower;
        lower.reserve(stripped.size());
        std::transform(stripped.begin(), stripped.end(), std::back_inserter(lower),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (!inserted && lower.rfind(".end", 0) == 0) {
            out.push_back(card);
            inserted = true;
        }
        out.push_back(line);
    }
    if (!inserted) {
        out.push_back(card);
        out.push_back(".end");
    }
    return out;
}

}  // namespace

struct SpiceEngine::Impl {
    std::mutex mutex;
    DynamicLibrary library{std::filesystem::path{}};
    std::filesystem::path library_path;

    int (*init)(SendChar*, SendStat*, ControlledExit*, SendData*, SendInitData*,
                BGThreadRunning*, void*) = nullptr;
    int (*command)(char*) = nullptr;
    int (*circ)(char**) = nullptr;
    pvector_info (*vec_info)(char*) = nullptr;
    char* (*cur_plot)() = nullptr;
    char** (*all_vecs)(char*) = nullptr;
    NG_BOOL (*running)() = nullptr;

    bool initialized = false;
    std::string output_log;

    static int on_send_char(char* text, int, void* user) {
        auto* self = static_cast<Impl*>(user);
        if (self != nullptr && text != nullptr) {
            self->output_log += text;
        }
        return 0;
    }
    static int on_send_stat(char*, int, void*) { return 0; }
    static int on_exit(int, NG_BOOL, NG_BOOL, int, void*) { return 0; }
    static int on_data(pvecvaluesall, int, int, void*) { return 0; }
    static int on_init_data(pvecinfoall, int, void*) { return 0; }
    static int on_bg(NG_BOOL, int, void*) { return 0; }

    static Impl& shared() {
        static Impl instance;
        return instance;
    }

    std::string load(const std::filesystem::path& requested) {
        std::lock_guard lock(mutex);
        if (initialized) {
            return {};
        }

        std::vector<std::filesystem::path> candidates;
        if (!requested.empty()) {
            candidates.push_back(requested);
        }
        const auto discovered = library_candidates();
        candidates.insert(candidates.end(), discovered.begin(), discovered.end());

        std::string last_error;
        for (const auto& candidate : candidates) {
            DynamicLibrary attempt(candidate);
            if (!attempt.is_open()) {
                last_error = attempt.last_error();
                continue;
            }
            auto init_fn = attempt.symbol<decltype(init)>(kSymbolInit);
            auto command_fn = attempt.symbol<decltype(command)>(kSymbolCommand);
            auto circ_fn = attempt.symbol<decltype(circ)>(kSymbolCirc);
            auto vec_fn = attempt.symbol<decltype(vec_info)>(kSymbolVecInfo);
            auto plot_fn = attempt.symbol<decltype(cur_plot)>(kSymbolCurPlot);
            auto vecs_fn = attempt.symbol<decltype(all_vecs)>(kSymbolAllVecs);
            auto running_fn = attempt.symbol<decltype(running)>(kSymbolRunning);
            if (init_fn == nullptr || command_fn == nullptr || circ_fn == nullptr ||
                vec_fn == nullptr || plot_fn == nullptr || vecs_fn == nullptr ||
                running_fn == nullptr) {
                last_error = "a '" + candidate.string() + "' le faltan símbolos de la API compartida";
                continue;
            }

            library = std::move(attempt);
            library_path = candidate;
            init = init_fn;
            command = command_fn;
            circ = circ_fn;
            vec_info = vec_fn;
            cur_plot = plot_fn;
            all_vecs = vecs_fn;
            running = running_fn;

            const int rc = init(&on_send_char, &on_send_stat, &on_exit, &on_data,
                                &on_init_data, &on_bg, this);
            if (rc != 0) {
                last_error = std::format("ngSpice_Init devolvió {}", rc);
                library = DynamicLibrary{std::filesystem::path{}};
                continue;
            }
            initialized = true;
            return {};
        }
        return "no se pudo cargar libngspice: " + last_error;
    }

    void collect(SimulationResult* result) {
        char* plot = cur_plot != nullptr ? cur_plot() : nullptr;
        if (plot == nullptr) {
            return;
        }
        char** names = all_vecs != nullptr ? all_vecs(plot) : nullptr;
        if (names == nullptr) {
            return;
        }
        for (int i = 0; names[i] != nullptr; ++i) {
            const std::string name(names[i]);
            pvector_info info = vec_info != nullptr ? vec_info(names[i]) : nullptr;
            if (info == nullptr || info->v_realdata == nullptr || info->v_length <= 0) {
                continue;
            }
            std::vector<double> samples(info->v_realdata,
                                        info->v_realdata + info->v_length);
            result->vectors[name] = samples;
            // ngspice devuelve a veces "nodo" y a veces "v(nodo)" según la versión
            // y el uso de .save; exponemos ambos alias para que las sondas sean estables.
            if (name != "time" && name.find('(') == std::string::npos) {
                result->vectors["v(" + name + ")"] = std::move(samples);
            }
        }
    }
};

const std::vector<double>* SimulationResult::vector(std::string_view name) const {
    const auto it = vectors.find(std::string(name));
    return it == vectors.end() ? nullptr : &it->second;
}

std::vector<double> SimulationResult::time() const {
    const auto* values = vector("time");
    return values != nullptr ? *values : std::vector<double>{};
}

SpiceEngine::SpiceEngine() : impl_(&Impl::shared()) {}

SpiceEngine::SpiceEngine(SpiceEngine&&) noexcept = default;
SpiceEngine& SpiceEngine::operator=(SpiceEngine&&) noexcept = default;
SpiceEngine::~SpiceEngine() = default;

void SpiceEngine::set_library_path(std::filesystem::path path) {
    std::lock_guard lock(impl_->mutex);
    impl_->library_path = std::move(path);
}

bool SpiceEngine::is_initialized() const noexcept {
    std::lock_guard lock(impl_->mutex);
    return impl_->initialized;
}

bool SpiceEngine::initialize(std::string* error) {
    const std::string message = impl_->load(impl_->library_path);
    if (!message.empty() && error != nullptr) {
        *error = message;
    }
    return message.empty();
}

bool SpiceEngine::run(const std::string& netlist, double stop_s, double step_s,
                      SimulationResult* result, std::string* error) {
    if (result == nullptr) {
        if (error != nullptr) {
            *error = "result es nullptr";
        }
        return false;
    }
    *result = SimulationResult{};
    result->requested_stop_s = stop_s;

    const std::string load_error = impl_->load(impl_->library_path);
    if (!load_error.empty()) {
        result->message = load_error;
        if (error != nullptr) {
            *error = load_error;
        }
        return false;
    }

    std::lock_guard lock(impl_->mutex);
    impl_->output_log.clear();

    const auto lines = insert_tran(netlist, stop_s, step_s);
    std::vector<std::string> storage = lines;
    std::vector<char*> pointers;
    pointers.reserve(storage.size() + 1);
    for (auto& line : storage) {
        pointers.push_back(line.data());
    }
    pointers.push_back(nullptr);

    if (impl_->circ(pointers.data()) != 0) {
        result->message = "ngSpice_Circ rechazó el netlist:\n" + impl_->output_log;
        if (error != nullptr) {
            *error = result->message;
        }
        return false;
    }

    char run_command[] = "run";
    if (impl_->command(run_command) != 0) {
        result->message = "ngSpice_Command(\"run\") falló:\n" + impl_->output_log;
        if (error != nullptr) {
            *error = result->message;
        }
        return false;
    }

    impl_->collect(result);

    const auto time = result->time();
    if (!time.empty()) {
        result->final_time_s = time.back();
    }
    const bool has_signal = std::any_of(result->vectors.begin(), result->vectors.end(),
                                        [](const auto& entry) { return entry.first != "time"; });
    result->ok = has_signal;
    result->message = result->ok ? "simulación completada" : "ngspice no devolvió señales";
    if (!result->ok && error != nullptr) {
        *error = result->message + "\n" + impl_->output_log;
    }
    return result->ok;
}

std::string SpiceEngine::output() const {
    std::lock_guard lock(impl_->mutex);
    return impl_->output_log;
}

}  // namespace freelectronic
