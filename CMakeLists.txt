# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

cmake_minimum_required(VERSION 3.24)

project(freelectronic
    VERSION 0.1.0
    DESCRIPTION "Suite libre de simulación electrónica mixta (SPICE + MCU) con servidor MCP"
    HOMEPAGE_URL "https://github.com/dantecastelan/freelectronic"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Tipo de compilación" FORCE)
endif()

option(FREELECTRON_BUILD_TESTS "Compilar pruebas unitarias y de integración" ON)
option(FREELECTRON_BUILD_CLI "Compilar el ejecutable headless freelectronic-sim" ON)
option(FREELECTRON_BUILD_MCP "Compilar el servidor MCP (freelectronic-mcp)" ON)
option(FREELECTRON_BUILD_GUI "Compilar la interfaz Qt6 (freelectronic-gui)" ON)
option(FREELECTRON_REQUIRE_NGSPICE "Fallar si no se encuentra libngspice" ON)
option(FREELECTRON_USE_FETCHCONTENT "Obtener dependencias con FetchContent si no están instaladas" ON)

include(cmake/Dependencies.cmake)

add_subdirectory(core)

if(FREELECTRON_BUILD_CLI)
    add_subdirectory(apps/freelectronic-sim)
endif()

if(FREELECTRON_SIMAVR_AVAILABLE)
    add_subdirectory(mcu-simavr)
endif()

if(FREELECTRON_BUILD_MCP)
    add_subdirectory(mcp-server)
endif()

if(FREELECTRON_BUILD_GUI AND FREELECTRON_GUI_AVAILABLE)
    add_subdirectory(gui)
endif()

if(FREELECTRON_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

install(FILES LICENSE COPYRIGHT DESTINATION share/licenses/freelectronic)
install(FILES README.md DESTINATION share/doc/freelectronic)

message(STATUS "freelectronic ${PROJECT_VERSION} configurado")
message(STATUS "  C++20: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "  ngspice: ${NGSPICE_LIBRARY}")
message(STATUS "  MCP: ${FREELECTRON_BUILD_MCP}")
message(STATUS "  simavr: ${FREELECTRON_SIMAVR_AVAILABLE}")
message(STATUS "  GUI (Qt6): ${FREELECTRON_GUI_AVAILABLE}")
message(STATUS "  tests: ${FREELECTRON_BUILD_TESTS}")
