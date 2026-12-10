# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

set(FREELECTRON_CORE_SOURCES
    src/circuit.cpp
    src/coordinator.cpp
    src/digital_engine.cpp
    src/dynamic_library.cpp
    src/mixed_coordinator.cpp
    src/netlist.cpp
    src/simulation_result.cpp
)
if(FREELECTRON_SPICE_AVAILABLE)
    list(APPEND FREELECTRON_CORE_SOURCES src/spice_engine.cpp)
else()
    list(APPEND FREELECTRON_CORE_SOURCES src/spice_engine_stub.cpp)
endif()

add_library(freelectronic-core STATIC ${FREELECTRON_CORE_SOURCES})

add_library(freelectronic::core ALIAS freelectronic-core)

target_include_directories(freelectronic-core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)
if(FREELECTRON_SPICE_AVAILABLE)
    target_include_directories(freelectronic-core PRIVATE ${NGSPICE_INCLUDE_DIR})
endif()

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
