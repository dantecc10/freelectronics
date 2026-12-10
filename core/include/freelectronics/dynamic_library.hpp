// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include <cstring>
#include <filesystem>
#include <string>

namespace freelectronics {

/// Abstracción única sobre dlopen/LoadLibrary para cargar libngspice y plugins.
class DynamicLibrary {
public:
    explicit DynamicLibrary(const std::filesystem::path& path);
    ~DynamicLibrary();

    DynamicLibrary(const DynamicLibrary&) = delete;
    DynamicLibrary& operator=(const DynamicLibrary&) = delete;
    DynamicLibrary(DynamicLibrary&& other) noexcept;
    DynamicLibrary& operator=(DynamicLibrary&& other) noexcept;

    bool is_open() const noexcept { return handle_ != nullptr; }
    const std::string& last_error() const noexcept { return error_; }

    /// Devuelve nullptr si el símbolo no existe. El puntero pertenece a la librería.
    void* raw_symbol(const char* name) const noexcept;

    /// Resuelve un símbolo como puntero a función de forma portable (sin cast void* -> T*).
    template <typename Function>
    Function symbol(const char* name) const noexcept {
        Function function{};
        const void* address = raw_symbol(name);
        if (address != nullptr) {
            std::memcpy(&function, &address, sizeof(function));
        }
        return function;
    }

    static std::string default_extension();

private:
    void* handle_ = nullptr;
    std::string error_;
};

}  // namespace freelectronics
