# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

set(CMAKE_AUTOMOC ON)

add_executable(freelectronics-gui WIN32
    src/main.cpp
    src/main_window.cpp
    src/circuit_scene.cpp
    src/mcp_client.cpp
    include/freelectronics_gui/main_window.hpp
    include/freelectronics_gui/circuit_scene.hpp
    include/freelectronics_gui/mcp_client.hpp
)

target_include_directories(freelectronics-gui PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(freelectronics-gui
    PRIVATE freelectronics::core Qt6::Widgets
)

target_compile_options(freelectronics-gui PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

install(TARGETS freelectronics-gui RUNTIME DESTINATION bin)
