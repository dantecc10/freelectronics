# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

cmake_minimum_required(VERSION 3.24)

project(freelectronics
    VERSION 0.1.0
    DESCRIPTION "Suite libre de simulación electrónica mixta (SPICE + MCU) con servidor MCP"
    HOMEPAGE_URL "https://github.com/dantecc10/freelectronics"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Tipo de compilación" FORCE)
endif()

option(FREELECTRONICS_BUILD_TESTS "Compilar pruebas unitarias y de integración" ON)
option(FREELECTRONICS_BUILD_CLI "Compilar el ejecutable headless freelectronics-sim" ON)
option(FREELECTRONICS_BUILD_MCP "Compilar el servidor MCP (freelectronics-mcp)" ON)
option(FREELECTRONICS_BUILD_GUI "Compilar la interfaz Qt6 (freelectronics-gui)" ON)
option(FREELECTRONICS_REQUIRE_NGSPICE "Fallar si no se encuentra libngspice" ON)
option(FREELECTRONICS_USE_FETCHCONTENT "Obtener dependencias con FetchContent si no están instaladas" ON)

include(cmake/Dependencies.cmake)

add_subdirectory(core)

if(FREELECTRONICS_BUILD_CLI)
    add_subdirectory(apps/freelectronics-sim)
endif()

if(FREELECTRONICS_SIMAVR_AVAILABLE)
    add_subdirectory(mcu-simavr)
endif()

if(FREELECTRONICS_BUILD_MCP)
    add_subdirectory(mcp-server)
endif()

if(FREELECTRONICS_BUILD_GUI AND FREELECTRONICS_GUI_AVAILABLE)
    add_subdirectory(gui)
endif()

if(FREELECTRONICS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

install(FILES LICENSE COPYRIGHT DESTINATION share/licenses/freelectronics)
install(FILES README.md DESTINATION share/doc/freelectronics)
install(DIRECTORY docs/ DESTINATION share/doc/freelectronics/docs)

message(STATUS "freelectronics ${PROJECT_VERSION} configurado")
message(STATUS "  C++20: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "  ngspice: ${NGSPICE_LIBRARY}")
message(STATUS "  MCP: ${FREELECTRONICS_BUILD_MCP}")
message(STATUS "  simavr: ${FREELECTRONICS_SIMAVR_AVAILABLE}")
message(STATUS "  GUI (Qt6): ${FREELECTRONICS_GUI_AVAILABLE}")
message(STATUS "  tests: ${FREELECTRONICS_BUILD_TESTS}")
