# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

add_library(freelectronic-mcu-simavr STATIC src/simavr_mcu.cpp)
add_library(freelectronic::mcu-simavr ALIAS freelectronic-mcu-simavr)

target_include_directories(freelectronic-mcu-simavr
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${SIMAVR_INCLUDE_DIR}
)

target_link_libraries(freelectronic-mcu-simavr
    PUBLIC freelectronic::core
    PRIVATE ${SIMAVR_LIBRARY} ${ELF_LIBRARY} z
)

target_compile_options(freelectronic-mcu-simavr PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

install(TARGETS freelectronic-mcu-simavr
    EXPORT freelectronicTargets
    ARCHIVE DESTINATION lib
)
install(DIRECTORY include/freelectronic_mcu DESTINATION include)
