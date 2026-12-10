/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
 *
 * Firmware de parpadeo para ATmega328P: conmuta PB5 cada 10 ms.
 * Compilar con:
 *   avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL -Os \
 *     -I<prefix>/include/simavr/avr -o blink.elf blink.c
 */

#include <avr/io.h>
#include <util/delay.h>
#include <avr_mcu_section.h>

AVR_MCU(F_CPU, "atmega328p");

int main(void) {
    DDRB |= (1 << PB5);
    for (;;) {
        PORTB |= (1 << PB5);
        _delay_ms(10);
        PORTB &= ~(1 << PB5);
        _delay_ms(10);
    }
    return 0;
}
