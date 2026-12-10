<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 5. Catálogo de componentes

Fuente: [`library/catalog.json`](../library/catalog.json).

El catálogo declara para cada `type`:

- `description`
- `pins` (nombres exactos)
- `params` (tipo, default, mínimos)
- `required`
- `symbol` (familia de dibujo esquemático)
- `pin_sides` (`left` / `right`) para el editor

## 5.1 Fuentes y tierra

| Tipo | Pines | Parámetros clave |
| --- | --- | --- |
| `dc_source` / `voltage_source` | `pos`, `neg` | `voltage` |
| `pulse_source` | `pos`, `neg` | `v1`, `v2`, `delay`, `rise`, `fall`, `width`, `period` |
| `sin_source` | `pos`, `neg` | `amplitude`, `offset`, `frequency` |
| `ground` | `node` | — |

## 5.2 Pasivos y semiconductores simples

| Tipo | Pines | Parámetros clave |
| --- | --- | --- |
| `resistor` | `1`, `2` | `ohms` |
| `capacitor` | `1`, `2` | `farads` |
| `inductor` | `1`, `2` | `henries` |
| `led` | `anode`, `cathode` | `color`, `vf`, `if_max`, `n` |
| `diode` | `anode`, `cathode` | `vf`, `if_max`, `n` |

## 5.3 Lógica combinacional

| Tipo | Pines | Notas |
| --- | --- | --- |
| `logic.not` | `a`, `y` | Inversor (74LS04) |
| `logic.and` | `a`, `b`, `y` | 74LS08 |
| `logic.or` | `a`, `b`, `y` | 74LS32 |
| `logic.xor` | `a`, `b`, `y` | 74LS86 |
| `logic.nand` | `a`, `b`, `y` | 74LS00 |
| `logic.nor` | `a`, `b`, `y` | 74LS02 |

Parámetros opcionales de temporización (en el motor digital): `delay_ns`,
y en fuentes lógicas/agendas de entrada, campos `schedule` (ver doc 08).

## 5.4 Microcontroladores

| Tipo | Pines (extracto) | Parámetros |
| --- | --- | --- |
| `mcu.atmega328p` | `VCC`, `AVCC`, `GND`, `PB5`…`PD1`, `RESET` | `clock_hz`, `firmware_path` |

Requiere backend simavr compilado.

## 5.5 Símbolos esquemáticos (`symbol`)

Valores usados por `ComponentItem` en la GUI:

`box` · `resistor` · `capacitor` · `led` · `dc_source` · `logic_gate` · `mcu` · `ground`

Detalle: [`library/symbols/README.md`](../library/symbols/README.md).

## 5.6 Piezas protoboard

Mapeo lógico → SVG Fritzing (vista protoboard):

| Tipo(s) | Asset |
| --- | --- |
| `logic.not` | `74LS04.svg` |
| `logic.and` / `nand` | `74LS08.svg` |
| `logic.or` / `nor` | `74LS32.svg` |
| `logic.xor` | `74LS86.svg` |
| `resistor` | `resistor.svg` |
| `capacitor` | `capacitor.svg` |
| fuentes DC | `fuente.svg` |
| 7 LEDs de segmento | `display_7seg.svg` |

Atribución: [`library/breadboard/ATTRIBUTION.md`](../library/breadboard/ATTRIBUTION.md).

## 5.7 Cómo se carga el catálogo

Orden de búsqueda típico:

1. Variable `FREELECTRONICS_CATALOG_PATH`
2. Ruta embebida en compile-time (`FREELECTRONICS_CATALOG_PATH` CMake)
3. `library/catalog.json` relativo al cwd
4. `/usr/share/freelectronics/catalog.json`
