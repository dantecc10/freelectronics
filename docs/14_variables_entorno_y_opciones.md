<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 14. Variables de entorno y opciones

## 14.1 Variables de entorno

| Variable | Consumidor | Efecto |
| --- | --- | --- |
| `FREELECTRONICS_NGSPICE_LIBRARY` | `SpiceEngine`, CLI | Ruta a `libngspice.so` / `.dll` / `.dylib` |
| `FREELECTRONICS_CATALOG_PATH` | MCP, GUI | Ruta a `catalog.json` |
| `FREELECTRONICS_BREADBOARD_PATH` | GUI protoboard | Directorio de SVGs Fritzing |
| `QT_QPA_PLATFORM` | Qt | p. ej. `offscreen` en CI / SSH |
| `ESP_TOKEN` / SMTP | (no en este repo core) | Solo si se integra con proyectos externos |

## 14.2 Macros de compilación (selección)

Definidas por CMake según el target:

| Macro | Dónde |
| --- | --- |
| `FREELECTRONICS_CATALOG_PATH` | String con ruta al catálogo |
| `FREELECTRONICS_BREADBOARD_PATH` | String con ruta a SVGs |
| `FREELECTRONICS_HAVE_SPICE` | mcp-core si hay SPICE real |
| `FREELECTRONICS_HAVE_SIMAVR` | mcp-core / tests con MCU |
| `FREELECTRONICS_TEST_*` | Rutas a ELF / ejemplos en tests |
| `FREELECTRONICS_SOURCE_DIR` | Raíz del repo en tests de layout |

## 14.3 Flags CMake

Ver tabla completa en [doc 02 §2.5](02_instalacion_y_compilacion.md#25-opciones-cmake-relevantes).

## 14.4 Configuración futura

El plan de arquitectura menciona
`~/.config/freelectronics/config.json` para toolchains externos; **aún no es
obligatorio** en 0.1.0 — hoy se usan env vars y detección CMake.
