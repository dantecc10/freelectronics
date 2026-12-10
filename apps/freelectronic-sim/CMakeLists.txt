# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

add_executable(freelectronic-sim src/main.cpp)
target_link_libraries(freelectronic-sim PRIVATE freelectronic::core)
target_compile_options(freelectronic-sim PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)
install(TARGETS freelectronic-sim RUNTIME DESTINATION bin)
