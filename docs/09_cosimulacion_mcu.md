<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 9. Co-simulación MCU

## 9.1 Abstracción

- Interfaz: `core/include/freelectronics/mcu_interface.hpp` (`McuInterface`)
- Backend AVR: `mcu-simavr/` → `SimAvrMcu` (simavr + libelf)
- Orquestación: `Coordinator` avanza CPU y SPICE en pasos Δt

## 9.2 Requisitos de build

```bash
sudo apt install libsimavr-dev libelf-dev
cmake -S . -B build -DFREELECTRONICS_ENABLE_SIMAVR=ON
```

Si no se encuentran las libs, el resto del proyecto compila sin este backend.

## 9.3 Flujo de co-simulación

1. El circuito incluye un componente `mcu.atmega328p`.
2. `mcu_flash` (MCP) o parámetros cargan un `.elf` / `.hex`.
3. En cada Δt:
   - se avanza el CPU el número de ciclos equivalente,
   - se capturan cambios de `PORTx`,
   - se inyectan en SPICE como PWL + ~25 Ω,
   - se muestrean nodos de entrada hacia el modelo MCU/sondas.

## 9.4 Ejemplo blink

Firmware incluido: `firmware/blink/` (fuente + `blink.elf`).

```bash
build/mcp-server/freelectronics-mcp < examples/mcp_blink_session.jsonl
```

Esperado: transiciones en el LED / sonda a ~50 Hz (10 ms on / 10 ms off) con
niveles cercanos a 4.77 V / 0 V según la red.

### Recompilar firmware

```bash
avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL -Os \
  -I/usr/include/simavr/avr \
  -o firmware/blink/blink.elf firmware/blink/blink.c
```

(Ajustar `-I` según la instalación de simavr.)

## 9.5 Tests

- `McuTest.SimavrLoadsBlinkFirmwareAndTogglesPb5`
- `McuTest.CoordinatorDrivesLedWithBlinkWaveform`
- `McpTest.SimRunCoSimulatesFlashedBlinkFirmware`
