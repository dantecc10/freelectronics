# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

set(CMAKE_AUTOMOC ON)

add_executable(freelectronic-gui WIN32
    src/main.cpp
    src/main_window.cpp
    src/circuit_scene.cpp
    src/mcp_client.cpp
    include/freelectronic_gui/main_window.hpp
    include/freelectronic_gui/circuit_scene.hpp
    include/freelectronic_gui/mcp_client.hpp
)

target_include_directories(freelectronic-gui PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(freelectronic-gui
    PRIVATE freelectronic::core Qt6::Widgets
)

target_compile_options(freelectronic-gui PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

install(TARGETS freelectronic-gui RUNTIME DESTINATION bin)
