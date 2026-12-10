# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

add_library(freelectronic-mcp-core STATIC
    src/catalog.cpp
    src/server.cpp
    src/session.cpp
)

add_library(freelectronic::mcp-core ALIAS freelectronic-mcp-core)

target_include_directories(freelectronic-mcp-core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(freelectronic-mcp-core PUBLIC freelectronic::core)

target_compile_definitions(freelectronic-mcp-core PUBLIC
    FREELECTRON_CATALOG_PATH="${CMAKE_SOURCE_DIR}/library/catalog.json"
)

if(FREELECTRON_SPICE_AVAILABLE)
    target_compile_definitions(freelectronic-mcp-core PUBLIC FREELECTRON_HAVE_SPICE=1)
endif()

if(FREELECTRON_SIMAVR_AVAILABLE AND FREELECTRON_SPICE_AVAILABLE)
    target_link_libraries(freelectronic-mcp-core PUBLIC freelectronic::mcu-simavr)
    target_compile_definitions(freelectronic-mcp-core PUBLIC
        FREELECTRON_HAVE_SIMAVR=1
        FREELECTRON_BLINK_ELF="${CMAKE_SOURCE_DIR}/firmware/blink/blink.elf"
    )
endif()

target_compile_options(freelectronic-mcp-core PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

add_executable(freelectronic-mcp src/main.cpp)
target_link_libraries(freelectronic-mcp PRIVATE freelectronic::mcp-core)
target_compile_options(freelectronic-mcp PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

install(TARGETS freelectronic-mcp-core freelectronic-mcp
    EXPORT freelectronicTargets
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
)
install(DIRECTORY include/freelectronic_mcp DESTINATION include)
install(FILES ${CMAKE_SOURCE_DIR}/library/catalog.json DESTINATION share/freelectronic)
