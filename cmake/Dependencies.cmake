# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

# Resolución de dependencias idéntica en todas las plataformas:
#   1. Si se usa vcpkg (toolchain o CMAKE_PREFIX_PATH), se consumen paquetes instalados.
#   2. En su defecto, FetchContent descarga versiones fijadas (modo manifiesto vcpkg.json
#      sigue siendo la fuente de verdad para CI).
#   3. libngspice se carga dinámicamente en tiempo de ejecución; aquí solo se localiza
#      la librería compartida y su cabecera pública para compilar el wrapper.

include(FetchContent)

find_package(nlohmann_json 3.11 QUIET)
if(NOT nlohmann_json_FOUND AND FREELECTRONICS_USE_FETCHCONTENT)
    message(STATUS "nlohmann_json no encontrado; obteniendo con FetchContent")
    FetchContent_Declare(nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json)
elseif(NOT nlohmann_json_FOUND)
    message(FATAL_ERROR "Se requiere nlohmann_json 3.11+ o habilitar FREELECTRONICS_USE_FETCHCONTENT")
endif()

if(FREELECTRONICS_BUILD_TESTS)
    find_package(GTest QUIET)
    if(NOT GTest_FOUND AND FREELECTRONICS_USE_FETCHCONTENT)
        message(STATUS "GTest no encontrado; obteniendo con FetchContent")
        FetchContent_Declare(googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
            URL_HASH SHA256=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
    elseif(NOT GTest_FOUND)
        message(FATAL_ERROR "Se requiere GTest o habilitar FREELECTRONICS_USE_FETCHCONTENT")
    endif()
endif()

find_path(NGSPICE_INCLUDE_DIR
    NAMES ngspice/sharedspice.h
    HINTS ${CMAKE_PREFIX_PATH}
    PATH_SUFFIXES include
)
find_library(NGSPICE_LIBRARY
    NAMES ngspice
    HINTS ${CMAKE_PREFIX_PATH}
    PATH_SUFFIXES lib lib/x86_64-linux-gnu
)
set(FREELECTRONICS_SPICE_AVAILABLE OFF)
if(NGSPICE_INCLUDE_DIR AND NGSPICE_LIBRARY)
    set(FREELECTRONICS_SPICE_AVAILABLE ON)
elseif(FREELECTRONICS_REQUIRE_NGSPICE)
    message(FATAL_ERROR
        "No se encontró libngspice (headers y librería compartida).\n"
        "  Linux: sudo apt install libngspice0-dev  o  -DCMAKE_PREFIX_PATH=<prefix>\n"
        "  Windows/macOS: instalar ngspice y pasar -DCMAKE_PREFIX_PATH=<prefix>\n"
        "  Para compilar sin SPICE: -DFREELECTRONICS_REQUIRE_NGSPICE=OFF")
else()
    message(STATUS "libngspice no encontrado: se compila el stub (sin simulación SPICE)")
endif()

set(FREELECTRONICS_GUI_AVAILABLE OFF)
if(FREELECTRONICS_BUILD_GUI)
    find_package(Qt6 6.2 COMPONENTS Widgets QUIET)
    if(Qt6_FOUND)
        set(FREELECTRONICS_GUI_AVAILABLE ON)
        message(STATUS "Qt6: ${Qt6_VERSION}")
    else()
        message(STATUS "Qt6 no encontrado: se deshabilita freelectronics-gui "
                       "(instalar qt6-base-dev o pasar -DCMAKE_PREFIX_PATH=<prefix>)")
    endif()
endif()

option(FREELECTRONICS_ENABLE_SIMAVR "Habilitar el backend de emulación AVR (simavr)" ON)
set(FREELECTRONICS_SIMAVR_AVAILABLE OFF)
if(FREELECTRONICS_ENABLE_SIMAVR)
    find_path(SIMAVR_INCLUDE_DIR
        NAMES simavr/sim_avr.h
        HINTS ${CMAKE_PREFIX_PATH}
        PATH_SUFFIXES include
    )
    find_library(SIMAVR_LIBRARY
        NAMES simavr
        HINTS ${CMAKE_PREFIX_PATH}
        PATH_SUFFIXES lib lib/x86_64-linux-gnu
    )
    find_library(ELF_LIBRARY
        NAMES libelf.so.1 elf
        PATHS /lib/x86_64-linux-gnu /usr/lib/x86_64-linux-gnu
    )
    if(SIMAVR_INCLUDE_DIR AND SIMAVR_LIBRARY AND ELF_LIBRARY)
        set(FREELECTRONICS_SIMAVR_AVAILABLE ON)
        message(STATUS "simavr: ${SIMAVR_LIBRARY}")
    else()
        message(STATUS "simavr no encontrado; Sprint 3 se deshabilita "
                       "(usar -DCMAKE_PREFIX_PATH=<prefix> con simavr instalado)")
    endif()
endif()
