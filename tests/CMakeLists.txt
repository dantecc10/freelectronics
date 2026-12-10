# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

add_executable(freelectronic-tests
    circuit_tests.cpp
    netlist_tests.cpp
    spice_engine_tests.cpp
    mcp_tests.cpp
)

target_link_libraries(freelectronic-tests
    PRIVATE freelectronic::core freelectronic::mcp-core GTest::gtest_main
)

if(FREELECTRON_SIMAVR_AVAILABLE)
    target_sources(freelectronic-tests PRIVATE mcu_tests.cpp)
    target_link_libraries(freelectronic-tests PRIVATE freelectronic::mcu-simavr)
    target_compile_definitions(freelectronic-tests PRIVATE
        FREELECTRON_TEST_BLINK_ELF="${CMAKE_SOURCE_DIR}/firmware/blink/blink.elf"
    )
endif()

target_compile_definitions(freelectronic-tests PRIVATE
    FREELECTRON_TEST_NGSPICE_LIBRARY="${NGSPICE_LIBRARY}"
)

target_compile_options(freelectronic-tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

include(GoogleTest)
gtest_discover_tests(freelectronic-tests)
