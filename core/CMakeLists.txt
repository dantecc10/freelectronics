# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

add_library(freelectronic-core STATIC
    src/circuit.cpp
    src/coordinator.cpp
    src/dynamic_library.cpp
    src/netlist.cpp
    src/spice_engine.cpp
)

add_library(freelectronic::core ALIAS freelectronic-core)

target_include_directories(freelectronic-core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${NGSPICE_INCLUDE_DIR}
)

target_link_libraries(freelectronic-core
    PUBLIC nlohmann_json::nlohmann_json
    PRIVATE ${CMAKE_DL_LIBS}
)

target_compile_options(freelectronic-core PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

install(TARGETS freelectronic-core
    EXPORT freelectronicTargets
    ARCHIVE DESTINATION lib
)
install(DIRECTORY include/freelectronic DESTINATION include)
