<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# Documentación de freelectronics

Índice maestro de la documentación del proyecto. Cada sección es un documento
independiente, pensado para leerse en orden o consultar por tema.

| # | Documento | Contenido |
| --- | --- | --- |
| 1 | [Introducción y visión](01_introduccion.md) | Qué es freelectronics, objetivos, audiencia, principios de diseño |
| 2 | [Instalación y compilación](02_instalacion_y_compilacion.md) | Dependencias, CMake, opciones, vcpkg, solución de problemas |
| 3 | [Arquitectura](03_arquitectura.md) | Capas core / MCP / GUI, flujos de datos, invariantes multiplataforma |
| 4 | [Formato `.circuit.json`](04_formato_circuit_json.md) | Esquema canónico, topología vs UI, validación, ejemplos mínimos |
| 5 | [Catálogo de componentes](05_catalogo_componentes.md) | Tipos, pines, parámetros, símbolos y `pin_sides` |
| 6 | [CLI y simulación headless](06_cli_y_simulacion.md) | `freelectronics-sim`, netlist SPICE, sondas |
| 7 | [Servidor MCP](07_servidor_mcp.md) | JSON-RPC, tools, resources, sesiones de ejemplo |
| 8 | [Motor digital y señal mixta](08_motor_digital_y_mixto.md) | `DigitalEngine`, retardos, `MixedSignalCoordinator` |
| 9 | [Co-simulación MCU](09_cosimulacion_mcu.md) | simavr, ATmega328P, firmware blink, coordinator |
| 10 | [Interfaz gráfica](10_interfaz_grafica.md) | Esquemático, protoboard, atajos, edición, simulación visual |
| 11 | [Ejemplos](11_ejemplos.md) | Circuitos y sesiones MCP incluidas en el repositorio |
| 12 | [Pruebas y CI](12_pruebas_y_ci.md) | GoogleTest, ctest, workflow GitHub Actions |
| 13 | [Licencias y atribuciones](13_licencias_y_atribuciones.md) | GPL-3.0, Fritzing CC BY-SA, dependencias |
| 14 | [Variables de entorno y opciones](14_variables_entorno_y_opciones.md) | `FREELECTRONICS_*`, flags CMake |
| 15 | [Hoja de ruta](15_hoja_de_ruta.md) | Estado actual y trabajo pendiente |

## Documentos relacionados fuera de `docs/`

| Ruta | Rol |
| --- | --- |
| [`../README.md`](../README.md) | Resumen rápido y arranque |
| [`../sources/context.md`](../sources/context.md) | Plan maestro de arquitectura (histórico de sprints) |
| [`../library/breadboard/ATTRIBUTION.md`](../library/breadboard/ATTRIBUTION.md) | Origen de piezas Fritzing |
| [`../library/symbols/README.md`](../library/symbols/README.md) | Símbolos esquemáticos (código Qt) |
| [`../COPYRIGHT`](../COPYRIGHT) | Aviso de copyright y terceros |
| [`../LICENSE`](../LICENSE) | Texto completo GPL-3.0 |

## Convenciones de esta documentación

- Rutas relativas al **raíz del repositorio**, salvo que se indique lo contrario.
- Comandos pensados para Linux (Ubuntu / Pop!_OS); variaciones Windows/macOS se anotan cuando importan.
- Los binarios se asumen bajo `build/` tras `cmake --build build`.
- Versión del proyecto documentada: **0.1.0**.
