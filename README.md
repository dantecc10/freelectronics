<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# freelectronics

Suite libre de simulación electrónica mixta (SPICE + lógica 74XX + MCU) con
enfoque **Headless-First**, **Linux-first** y servidor **MCP** para agentes de IA.

| Capa | Binario / artefacto |
| --- | --- |
| Núcleo | `freelectronics-core` |
| CLI | `freelectronics-sim` |
| MCP | `freelectronics-mcp` |
| GUI | `freelectronics-gui` (esquemático + protoboard) |

**Documentación completa:** [`docs/README.md`](docs/README.md)  
**Plan de arquitectura:** [`sources/context.md`](sources/context.md)  
**Repositorio:** <https://github.com/dantecc10/freelectronics>

---

## Arranque rápido (Linux)

```bash
sudo apt install -y build-essential cmake libngspice0-dev \
  libsimavr-dev libelf-dev qt6-base-dev

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure

# CLI
build/apps/freelectronics-sim/freelectronics-sim \
  --circuit examples/divider.circuit.json --duration 1

# GUI (Ctrl+1 esquemático · Ctrl+2 protoboard)
build/gui/freelectronics-gui examples/bcd_7seg.circuit.json

# MCP
build/mcp-server/freelectronics-mcp < examples/mcp_session.jsonl
```

Detalle de dependencias, flags CMake y troubleshooting:
[docs/02_instalacion_y_compilacion.md](docs/02_instalacion_y_compilacion.md).

---

## Índice de documentación

1. [Introducción y visión](docs/01_introduccion.md)
2. [Instalación y compilación](docs/02_instalacion_y_compilacion.md)
3. [Arquitectura](docs/03_arquitectura.md)
4. [Formato `.circuit.json`](docs/04_formato_circuit_json.md)
5. [Catálogo de componentes](docs/05_catalogo_componentes.md)
6. [CLI y simulación](docs/06_cli_y_simulacion.md)
7. [Servidor MCP](docs/07_servidor_mcp.md)
8. [Motor digital y señal mixta](docs/08_motor_digital_y_mixto.md)
9. [Co-simulación MCU](docs/09_cosimulacion_mcu.md)
10. [Interfaz gráfica](docs/10_interfaz_grafica.md)
11. [Ejemplos](docs/11_ejemplos.md)
12. [Pruebas y CI](docs/12_pruebas_y_ci.md)
13. [Licencias y atribuciones](docs/13_licencias_y_atribuciones.md)
14. [Variables de entorno y opciones](docs/14_variables_entorno_y_opciones.md)
15. [Hoja de ruta](docs/15_hoja_de_ruta.md)

---

## Estado (0.1.0)

- [x] Sprint 1 — CMake + grafo + SPICE headless  
- [x] Sprint 2 — MCP (7 tools + 2 resources)  
- [x] Sprint 3 — Co-simulación AVR (simavr)  
- [x] Sprint 4 — GUI Qt6 + CI  
- [x] Editor esquemático + vista protoboard Fritzing  
- [x] Documentación seccionada en `docs/`

---

## Licencia

**GPL-3.0-or-later**. Ver [`LICENSE`](LICENSE) y [`COPYRIGHT`](COPYRIGHT).  
Piezas breadboard: Fritzing **CC BY-SA 3.0** — [`library/breadboard/ATTRIBUTION.md`](library/breadboard/ATTRIBUTION.md).

Copyright (C) 2026 Dante Castelán Carpinteyro.
