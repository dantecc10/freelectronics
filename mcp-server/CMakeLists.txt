# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

add_library(freelectronics-mcp-core STATIC
    src/catalog.cpp
    src/server.cpp
    src/session.cpp
)

add_library(freelectronics::mcp-core ALIAS freelectronics-mcp-core)

target_include_directories(freelectronics-mcp-core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(freelectronics-mcp-core PUBLIC freelectronics::core)

target_compile_definitions(freelectronics-mcp-core PUBLIC
    FREELECTRONICS_CATALOG_PATH="${CMAKE_SOURCE_DIR}/library/catalog.json"
)

if(FREELECTRONICS_SPICE_AVAILABLE)
    target_compile_definitions(freelectronics-mcp-core PUBLIC FREELECTRONICS_HAVE_SPICE=1)
endif()

if(FREELECTRONICS_SIMAVR_AVAILABLE AND FREELECTRONICS_SPICE_AVAILABLE)
    target_link_libraries(freelectronics-mcp-core PUBLIC freelectronics::mcu-simavr)
    target_compile_definitions(freelectronics-mcp-core PUBLIC
        FREELECTRONICS_HAVE_SIMAVR=1
        FREELECTRONICS_BLINK_ELF="${CMAKE_SOURCE_DIR}/firmware/blink/blink.elf"
    )
endif()

target_compile_options(freelectronics-mcp-core PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

add_executable(freelectronics-mcp src/main.cpp)
target_link_libraries(freelectronics-mcp PRIVATE freelectronics::mcp-core)
target_compile_options(freelectronics-mcp PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

install(TARGETS freelectronics-mcp-core freelectronics-mcp
    EXPORT freelectronicsTargets
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
)
install(DIRECTORY include/freelectronics_mcp DESTINATION include)
install(FILES ${CMAKE_SOURCE_DIR}/library/catalog.json DESTINATION share/freelectronics)
