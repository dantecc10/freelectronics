# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

add_library(freelectronics-mcu-simavr STATIC src/simavr_mcu.cpp)
add_library(freelectronics::mcu-simavr ALIAS freelectronics-mcu-simavr)

target_include_directories(freelectronics-mcu-simavr
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${SIMAVR_INCLUDE_DIR}
)

target_link_libraries(freelectronics-mcu-simavr
    PUBLIC freelectronics::core
    PRIVATE ${SIMAVR_LIBRARY} ${ELF_LIBRARY} z
)

target_compile_options(freelectronics-mcu-simavr PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

install(TARGETS freelectronics-mcu-simavr
    EXPORT freelectronicsTargets
    ARCHIVE DESTINATION lib
)
install(DIRECTORY include/freelectronics_mcu DESTINATION include)
