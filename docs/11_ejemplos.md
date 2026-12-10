<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 11. Ejemplos

Todos bajo [`examples/`](../examples/).

## 11.1 Circuitos

| Archivo | Descripción | Cómo abrirlo |
| --- | --- | --- |
| `divider.circuit.json` | Divisor 1 kΩ / 3 kΩ → 3.75 V | CLI, GUI, tests SPICE |
| `blink_led.circuit.json` | MCU + LED (co-sim) | MCP blink session |
| `bcd_7seg.circuit.json` | Decodificador BCD→7seg 74LS + LEDs + divisores | GUI (ambas vistas), DigitalTest, MCP |

### Divisor

```bash
build/apps/freelectronics-sim/freelectronics-sim \
  --circuit examples/divider.circuit.json --duration 1
```

### BCD 7 segmentos

```bash
build/gui/freelectronics-gui examples/bcd_7seg.circuit.json
# Ctrl+1 esquemático · Ctrl+2 protoboard
```

## 11.2 Sesiones MCP (JSONL)

| Archivo | Qué demuestra |
| --- | --- |
| `mcp_session.jsonl` | initialize → tools → construir → sim_run → probe |
| `mcp_blink_session.jsonl` | mcu_flash + sim_run blink |
| `mcp_bcd_7seg_session.jsonl` | lógica + cargas analógicas / dígito |

```bash
build/mcp-server/freelectronics-mcp < examples/mcp_bcd_7seg_session.jsonl
```

## 11.3 Firmware

`firmware/blink/` — parpadeo en PB5 para ATmega328P (ver doc 09).

## 11.4 Origen pedagógico del BCD

El circuito BCD está alineado con el proyecto educativo
`digital-design` (esquemático, mapa protoboard, guía de armado). freelectronics
reutiliza la netlist lógica y las piezas gráficas Fritzing con atribución.
