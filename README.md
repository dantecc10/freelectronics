<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# freelectronics

Suite de simulación electrónica de código abierto (alternativa libre a
Proteus VSM), diseñada con enfoque **Headless-First**, **Linux-first** y
soporte nativo multiplataforma (Windows y macOS), con un servidor
**Model Context Protocol (MCP)** integrado desde el núcleo.

El sistema separa el motor de simulación (`freelectronics-core`) de la
interfaz gráfica (`freelectronics-gui`) y de la capa de automatización por IA
(`freelectronics-mcp`), permitiendo que agentes de IA y usuarios humanos
colaboren sobre el mismo estado del circuito en tiempo real.

El plan maestro de arquitectura está en [`sources/context.md`](sources/context.md).

## Estado del proyecto

- [x] **Sprint 1 — Base CMake + grafo + SPICE headless** (completado)
- [x] **Sprint 2 — Servidor MCP (7 tools + 2 resources)** (completado)
- [x] **Sprint 3 — Co-simulación MCU (simavr / ATmega328P)** (completado)
- [x] **Sprint 4 — GUI Qt6 y CI multiplataforma** (completado)

## Estructura

```text
core/                    Librería estática freelectronics-core (cero dependencias de UI)
  include/freelectronics/  circuit.hpp, netlist.hpp, spice_engine.hpp, dynamic_library.hpp
  src/                     Implementación
apps/freelectronics-sim/  CLI headless para cargar, traducir y simular circuitos
core/src/digital_engine.cpp  Motor lógico combinacional 74XX/CMOS
mcp-server/              Servidor MCP (JSON-RPC 2.0 sobre stdio): tools y resources
mcu-simavr/              Backend AVR (simavr) tras McuInterface
firmware/blink/          Firmware blink para ATmega328P (fuente + .elf)
gui/                     Aplicación Qt6 (QGraphicsView) con cliente MCP
.github/workflows/       CI multiplataforma (Linux, Windows, macOS)
library/catalog.json     Catálogo declarativo de componentes, pines y parámetros
examples/                Circuitos y sesiones MCP de ejemplo
tests/                   GoogleTest: modelo, netlist, SPICE real y servidor MCP
cmake/                   Resolución de dependencias (vcpkg / FetchContent)
gui/                     (Sprint 4)
library/                 (Sprint 4)
```

## Compilación

Requisitos: CMake ≥ 3.24, compilador con C++20 y **libngspice** compartida.
En Ubuntu/Pop!_OS: `sudo apt install libngspice0-dev`.

Opcional (Sprint 3): `sudo apt install libsimavr-dev libelf-dev`. Sin simavr,
el proyecto compila igual y solo se deshabilita la co-simulación MCU.

Opcional (Sprint 4): `sudo apt install qt6-base-dev`. Sin Qt6 no se compila
`freelectronics-gui`. Sin libngspice se puede forzar
`-DFREELECTRONICS_REQUIRE_NGSPICE=OFF` y el core usa un stub sin simulación.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
```

`nlohmann/json` y `GoogleTest` se descargan automáticamente con `FetchContent`
si no están instalados. Con vcpkg se usa el manifiesto [`vcpkg.json`](vcpkg.json):

```bash
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake
```

Si libngspice no está en una ruta estándar:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/ruta/a/prefix
```

En tiempo de ejecución se puede forzar la librería con la variable de entorno
`FREELECTRONICS_NGSPICE_LIBRARY` o con `--library <ruta>` en el CLI.

### Uso del CLI

```bash
# Ver el deck SPICE generado a partir del grafo JSON
build/apps/freelectronics-sim/freelectronics-sim \
    --circuit examples/divider.circuit.json --netlist-only

# Simular 1 ms con paso de 1 us e imprimir las sondas
build/apps/freelectronics-sim/freelectronics-sim \
    --circuit examples/divider.circuit.json --duration 1 --step 1
```

Salida esperada para el divisor de ejemplo (R1=1 kΩ, R2=3 kΩ, V=5 V):

```text
tiempo simulado: 0.001 s (1011 muestras)
sonda P_MID [v(n_mid)]: min=3.75 V max=3.75 V avg=3.75 V (n=1011)
```

## Servidor MCP

`freelectronics-mcp` habla JSON-RPC 2.0 por **stdio** (un mensaje por línea).
Expone `initialize`, `ping`, `tools/list`, `tools/call`, `resources/list` y
`resources/read`. En Windows, stdio se abre en modo binario para evitar la
traducción `\n` → `\r\n`.

**Tools (7):** `project_load_or_create`, `component_upsert`, `net_connect`,
`net_disconnect`, `mcu_flash`, `sim_run`, `probe_read`.

**Resources (2):** `freelectronics://circuit/state` (circuito + estados eléctricos
en vivo) y `freelectronics://catalog/components` (catálogo de componentes).

Ejemplo de sesión mínima:

```bash
printf '%s\n' \
  '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{}}' \
  '{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{}}' \
  | build/mcp-server/freelectronics-mcp
```

Hay una sesión completa (construcción de circuito, simulación y lectura de
sonda) en [`examples/mcp_session.jsonl`](examples/mcp_session.jsonl).

## Tipos de componentes soportados en Sprint 1

| Tipo | Parámetros | Pines |
| --- | --- | --- |
| `dc_source`, `voltage_source` | `voltage` | `pos`, `neg` |
| `pulse_source` | `v1`, `v2`, `delay`, `rise`, `fall`, `width`, `period` | `pos`, `neg` |
| `sin_source` | `amplitude`, `offset`, `frequency` | `pos`, `neg` |
| `resistor` | `ohms` | `1`, `2` |
| `capacitor` | `farads` | `1`, `2` |
| `inductor` | `henries` | `1`, `2` |
| `led`, `diode` | `vf`, `if_max`, `n` | `anode`, `cathode` |
| `ground` | — | `node` |

La red llamada `GND` (o `ground`, `0`, `VSS`) se traduce al nodo SPICE `0`.

## Motor lógico 74XX (extensión)

`DigitalEngine` evalúa circuitos combinacionales con compuertas
`logic.not`, `logic.and`, `logic.or`, `logic.xor`, `logic.nand` y `logic.nor`.
Dos modos:

- `run()`: punto fijo, útil para verificación lógica rápida.
- `run_timed()`: **eventos discretos con retardos de propagación**. Cada
  compuerta tiene `delay_ns` (por defecto 10 ns en TTL, 50 ns en CMOS). Las
  entradas pueden llevar un `schedule` (`t_s`/`t_ms`/`t_us`/`t_ns` + `voltage`)
  para barrer valores en el tiempo. Produce formas de onda escalonadas.

`MixedSignalCoordinator` inyecta esas ondas en el netlist SPICE como fuentes
PWL con resistencia de salida de 25 Ω, usando niveles eléctricos reales según
`logic_family` (`TTL_5V` → 3.5/0.2 V, `CMOS_5V` → 5/0 V). Así se pueden medir
cargas reales: LEDs con resistencias de 330 Ω y divisores 1 kΩ/2.2 kΩ hacia el
ESP32. `sim_run` elige automáticamente esta ruta cuando hay compuertas.

Ejemplo real: el decodificador **BCD → 7 segmentos con 8 chips 74LS** del
repositorio `digital-design` (29 compuertas + 7 LEDs + 14 resistencias):

```bash
build/mcp-server/freelectronics-mcp < examples/mcp_bcd_7seg_session.jsonl
# DIP 0101 → segmentos encendidos: acdfg (dígito 5)
# ESP_A..G (divisores 1k/2.2k) → ~3.26 V en los segmentos encendidos
```

Pruebas incluidas:
- `DigitalTest.BcdToSevenSegmentDecoderMatchesTruthTable`: construye el cableado
  vía tools MCP y verifica los **10 dígitos** contra la tabla de verdad de
  `project/verificar_decodificador.py`.
- `DigitalTest.ScheduledInputsAndPropagationDelay`: comprueba retardo de 50 ns
  y niveles TTL 3.5/0.2 V.
- `DigitalTest.AnalogLoadsAndEsp32DividerFromRealCircuit`: valida LEDs, corriente
  y divisores del ESP32 sobre el circuito real (`examples/bcd_7seg.circuit.json`).

## Co-simulación MCU (Sprint 3)

`McuInterface` (`core/include/freelectronics/mcu_interface.hpp`) abstrae el
emulador; `SimAvrMcu` (`mcu-simavr/`) lo implementa con simavr. El
`Coordinator` avanza el CPU en pasos de Δt, captura los cambios de PORTx y
inyecta cada salida digital en el deck SPICE como una fuente **PWL con
escalones** y una resistencia interna de 25 Ω. Las entradas se muestrean al
finalizar y se entregan a la sonda y al resource `circuit/state`.

Ejemplo: blink en ATmega328P con resistencia y LED:

```bash
# Con el servidor MCP, desde la raíz del repo:
build-sprint3/mcp-server/freelectronics-mcp < examples/mcp_blink_session.jsonl
```

Resultado esperado: `mcu_transitions=4` y la sonda `NET_LED` conmuta a
~4.77 V / ~0 V a **50 Hz** (10 ms encendido, 10 ms apagado).

Para recompilar el firmware (requiere toolchain AVR):

```bash
avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL -Os \
  -I<simavr>/include/simavr/avr -o firmware/blink/blink.elf \
  firmware/blink/blink.c
```

## Interfaz gráfica y CI (Sprint 4)

`freelectronics-gui` usa Qt6 Widgets con `QGraphicsView`:

- Abrir/guardar `.circuit.json` y renderizar componentes, pines y cables.
- Simulación local y coloreado de redes según el voltaje; LEDs encendidos/apagados.
- Conexión al servidor MCP por `QProcess` (JSON-RPC 2.0 por stdio): sincroniza
  el circuito con `project_load_or_create`, ejecuta `sim_run` y lee
  `freelectronics://circuit/state` para reflejar el estado en vivo.

```bash
QT_QPA_PLATFORM=offscreen build/gui/freelectronics-gui   # modo sin pantalla
```

El workflow [`.github/workflows/build.yml`](.github/workflows/build.yml) compila
y ejecuta `ctest` en Ubuntu, Windows y macOS con vcpkg. En Windows/macOS, donde
no hay ngspice/simavr del sistema, se usa el stub (`FREELECTRONICS_REQUIRE_NGSPICE=OFF`)
y se deshabilita el backend AVR; las pruebas del núcleo, red y MCP siguen corriendo.

## Licencia

freelectronics es software libre bajo **GNU GPL v3 o posterior**
(`GPL-3.0-or-later`). Ver [`LICENSE`](LICENSE) y [`COPYRIGHT`](COPYRIGHT).

Cada archivo fuente incluye:

```text
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
```

| Dependencia | Licencia | Compatibilidad |
| --- | --- | --- |
| libngspice | BSD-like | Compatible (carga dinámica) |
| simavr | GPLv2-or-later | Compatible |
| Unicorn Engine | BSD-2-Clause | Compatible |
| Qt6 | LGPLv3 / GPLv3 | Compatible |
| nlohmann/json | MIT | Compatible |
| GoogleTest | BSD-3-Clause | Compatible |

---

Copyright (C) 2026 Dante Castelán Carpinteyro.
