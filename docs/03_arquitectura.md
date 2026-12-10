<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 3. Arquitectura

## 3.1 Diagrama de capas

```text
┌──────────────────────────────┐     ┌──────────────────────────────┐
│     freelectronics-gui       │     │   Cliente MCP / agente IA    │
│  Esquemático · Protoboard    │     │   (Cursor, scripts, etc.)    │
└──────────────┬───────────────┘     └──────────────┬───────────────┘
               │ QProcess / stdio                    │ JSON-RPC 2.0 stdio
               ▼                                     ▼
┌──────────────────────────────┐     ┌──────────────────────────────┐
│ CircuitScene / Breadboard    │     │     freelectronics-mcp       │
│ + McpClient                  │     │  Session · Catalog · Tools   │
└──────────────┬───────────────┘     └──────────────┬───────────────┘
               │                                     │
               └──────────────────┬──────────────────┘
                                  ▼
                 ┌────────────────────────────────────┐
                 │        freelectronics-core         │
                 │ Circuit · Netlist · SpiceEngine    │
                 │ DigitalEngine · MixedCoordinator   │
                 │ Coordinator · McuInterface         │
                 └─────────────┬──────────────────────┘
                               │
              ┌────────────────┼────────────────┐
              ▼                ▼                ▼
         libngspice         simavr         (futuro: otros MCU)
```

## 3.2 Módulos del repositorio

| Directorio | Producto | Dependencias UI |
| --- | --- | --- |
| `core/` | Librería estática `freelectronics-core` | Ninguna |
| `apps/freelectronics-sim/` | CLI headless | Ninguna |
| `mcp-server/` | Ejecutable + lib `mcp-core` | Ninguna |
| `mcu-simavr/` | Backend `SimAvrMcu` | Ninguna |
| `gui/` | `freelectronics-gui` | Qt6 Widgets |
| `library/` | Catálogo, símbolos, breadboard SVG | Datos |
| `examples/` | Circuitos y sesiones JSONL | Datos |
| `tests/` | GoogleTest | core + mcp |
| `firmware/blink/` | ELF de ejemplo AVR | Toolchain AVR (solo rebuild) |

## 3.3 Namespace C++

Todo el código de producto vive bajo `freelectronics` (y subnamespaces
`freelectronics::gui`, `freelectronics::mcp`, `freelectronics::mcu`).

Prefijo de macros/options CMake y entorno: `FREELECTRONICS_`.

## 3.4 Flujo de un circuito

1. **Carga** `.circuit.json` → `Circuit::load` / `from_json`.
2. **Validación** `Circuit::validate()` (ids, pines, referencias).
3. **Traducción** `generate_netlist(circuit)` → deck SPICE textual.
4. **Simulación** según contenido:
   - Solo pasivos/fuentes → `SpiceEngine::run`.
   - Compuertas lógicas → `DigitalEngine` y/o `MixedSignalCoordinator`.
   - MCU flasheado → `Coordinator` + `SimAvrMcu`.
5. **Resultados** → vectores SPICE, métricas de sonda, `live_state` MCP, coloreado GUI.

## 3.5 Invariantes multiplataforma

Documentados también en [`sources/context.md`](../sources/context.md):

1. Rutas con `std::filesystem::path`; nombres de archivo en minúsculas.
2. `DynamicLibrary` unifica `dlopen` / `LoadLibrary`.
3. MCP stdio en modo binario en Windows.
4. Toolchains externos (avr-gcc, etc.) no se empaquetan en el binario.

## 3.6 Relación GUI ↔ MCP

Hoy la GUI:

- Puede simular **localmente** con el core enlazado.
- Puede **conectar** un proceso `freelectronics-mcp`, sincronizar el archivo
  abierto (`project_load_or_create`), lanzar `sim_run` y leer
  `freelectronics://circuit/state`.

Aún no hay co-edición bidireccional continua (el agente y la GUI no comparten
un único documento en vivo salvo por recargas explícitas). Ver hoja de ruta.
