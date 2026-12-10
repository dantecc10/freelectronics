# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

add_executable(freelectronics-sim src/main.cpp)
target_link_libraries(freelectronics-sim PRIVATE freelectronics::core)
target_compile_options(freelectronics-sim PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)
install(TARGETS freelectronics-sim RUNTIME DESTINATION bin)
