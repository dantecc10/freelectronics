# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

set(FREELECTRONICS_TEST_SOURCES
    auto_layout_tests.cpp
    circuit_tests.cpp
    digital_tests.cpp
    netlist_tests.cpp
    mcp_tests.cpp
)
if(FREELECTRONICS_SPICE_AVAILABLE)
    list(APPEND FREELECTRONICS_TEST_SOURCES spice_engine_tests.cpp)
endif()

add_executable(freelectronics-tests ${FREELECTRONICS_TEST_SOURCES})

target_link_libraries(freelectronics-tests
    PRIVATE freelectronics::core freelectronics::mcp-core GTest::gtest_main
)

if(FREELECTRONICS_SIMAVR_AVAILABLE AND FREELECTRONICS_SPICE_AVAILABLE)
    target_sources(freelectronics-tests PRIVATE mcu_tests.cpp)
    target_link_libraries(freelectronics-tests PRIVATE freelectronics::mcu-simavr)
    target_compile_definitions(freelectronics-tests PRIVATE
        FREELECTRONICS_TEST_BLINK_ELF="${CMAKE_SOURCE_DIR}/firmware/blink/blink.elf"
    )
endif()

target_compile_definitions(freelectronics-tests PRIVATE
    FREELECTRONICS_TEST_NGSPICE_LIBRARY="${NGSPICE_LIBRARY}"
    FREELECTRONICS_EXAMPLE_BCD="${CMAKE_SOURCE_DIR}/examples/bcd_7seg.circuit.json"
    FREELECTRONICS_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_compile_options(freelectronics-tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

include(GoogleTest)
gtest_discover_tests(freelectronics-tests)
