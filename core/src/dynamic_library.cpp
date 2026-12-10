// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics/dynamic_library.hpp"

#ifdef _WIN32
    #include <windows.h>
#else
    #include <dlfcn.h>
#endif

namespace freelectronics {

DynamicLibrary::DynamicLibrary(const std::filesystem::path& path) {
#ifdef _WIN32
    handle_ = reinterpret_cast<void*>(LoadLibraryW(path.wstring().c_str()));
    if (handle_ == nullptr) {
        error_ = "LoadLibraryW falló para '" + path.string() + "' (error " +
                 std::to_string(GetLastError()) + ")";
    }
#else
    handle_ = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle_ == nullptr) {
        const char* message = dlerror();
        error_ = message != nullptr ? message : "dlopen falló para '" + path.string() + "'";
    }
#endif
}

DynamicLibrary::~DynamicLibrary() {
    if (handle_ != nullptr) {
#ifdef _WIN32
        FreeLibrary(reinterpret_cast<HMODULE>(handle_));
#else
        dlclose(handle_);
#endif
    }
}

DynamicLibrary::DynamicLibrary(DynamicLibrary&& other) noexcept
    : handle_(other.handle_), error_(std::move(other.error_)) {
    other.handle_ = nullptr;
}

DynamicLibrary& DynamicLibrary::operator=(DynamicLibrary&& other) noexcept {
    if (this != &other) {
        if (handle_ != nullptr) {
#ifdef _WIN32
            FreeLibrary(reinterpret_cast<HMODULE>(handle_));
#else
            dlclose(handle_);
#endif
        }
        handle_ = other.handle_;
        error_ = std::move(other.error_);
        other.handle_ = nullptr;
    }
    return *this;
}

void* DynamicLibrary::raw_symbol(const char* name) const noexcept {
    if (handle_ == nullptr || name == nullptr) {
        return nullptr;
    }
#ifdef _WIN32
    return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(handle_), name));
#else
    dlerror();  // limpiar errores previos
    void* address = dlsym(handle_, name);
    return dlerror() == nullptr ? address : nullptr;
#endif
}

std::string DynamicLibrary::default_extension() {
#ifdef _WIN32
    return ".dll";
#elif defined(__APPLE__)
    return ".dylib";
#else
    return ".so";
#endif
}

}  // namespace freelectronics
