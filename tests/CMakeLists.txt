# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

set(FREELECTRON_TEST_SOURCES
    circuit_tests.cpp
    digital_tests.cpp
    netlist_tests.cpp
    mcp_tests.cpp
)
if(FREELECTRON_SPICE_AVAILABLE)
    list(APPEND FREELECTRON_TEST_SOURCES spice_engine_tests.cpp)
endif()

add_executable(freelectronic-tests ${FREELECTRON_TEST_SOURCES})

target_link_libraries(freelectronic-tests
    PRIVATE freelectronic::core freelectronic::mcp-core GTest::gtest_main
)

if(FREELECTRON_SIMAVR_AVAILABLE AND FREELECTRON_SPICE_AVAILABLE)
    target_sources(freelectronic-tests PRIVATE mcu_tests.cpp)
    target_link_libraries(freelectronic-tests PRIVATE freelectronic::mcu-simavr)
    target_compile_definitions(freelectronic-tests PRIVATE
        FREELECTRON_TEST_BLINK_ELF="${CMAKE_SOURCE_DIR}/firmware/blink/blink.elf"
    )
endif()

target_compile_definitions(freelectronic-tests PRIVATE
    FREELECTRON_TEST_NGSPICE_LIBRARY="${NGSPICE_LIBRARY}"
    FREELECTRON_EXAMPLE_BCD="${CMAKE_SOURCE_DIR}/examples/bcd_7seg.circuit.json"
)

target_compile_options(freelectronic-tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

include(GoogleTest)
gtest_discover_tests(freelectronic-tests)
