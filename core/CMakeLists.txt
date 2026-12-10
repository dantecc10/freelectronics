# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

set(FREELECTRONICS_CORE_SOURCES
    src/auto_layout.cpp
    src/circuit.cpp
    src/coordinator.cpp
    src/digital_engine.cpp
    src/dynamic_library.cpp
    src/mixed_coordinator.cpp
    src/netlist.cpp
    src/simulation_result.cpp
)
if(FREELECTRONICS_SPICE_AVAILABLE)
    list(APPEND FREELECTRONICS_CORE_SOURCES src/spice_engine.cpp)
else()
    list(APPEND FREELECTRONICS_CORE_SOURCES src/spice_engine_stub.cpp)
endif()

add_library(freelectronics-core STATIC ${FREELECTRONICS_CORE_SOURCES})

add_library(freelectronics::core ALIAS freelectronics-core)

target_include_directories(freelectronics-core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)
if(FREELECTRONICS_SPICE_AVAILABLE)
    target_include_directories(freelectronics-core PRIVATE ${NGSPICE_INCLUDE_DIR})
endif()

target_link_libraries(freelectronics-core
    PUBLIC nlohmann_json::nlohmann_json
    PRIVATE ${CMAKE_DL_LIBS}
)

target_compile_options(freelectronics-core PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

install(TARGETS freelectronics-core
    EXPORT freelectronicsTargets
    ARCHIVE DESTINATION lib
)
install(DIRECTORY include/freelectronics DESTINATION include)
