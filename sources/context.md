<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# Plan Maestro de Arquitectura: freelectronics

## 1. Visión y Objetivo del Proyecto
**freelectronics** es una suite de simulación electrónica de código abierto (alternativa libre a Proteus VSM) diseñada bajo un enfoque **Headless-First**, **Linux-first** con soporte nativo multiplataforma (**Windows** y **macOS**), y equipada con un servidor **Model Context Protocol (MCP)** integrado desde el núcleo.

El sistema separa completamente el motor matemático y de emulación (`freelectronics-core`) de la interfaz gráfica (`freelectronics-gui`) y de la capa de automatización por IA (`freelectronics-mcp`), permitiendo que agentes de IA y usuarios humanos colaboren sobre el mismo estado del circuito en tiempo real.

---

## 2. Stack Tecnológico Multiplataforma

* **Lenguaje Principal (`freelectronics-core` y `freelectronics-mcp`):** C++20 bajo el namespace `freelectronics` (garantiza enlazado directo sin latencia FFI con motores C/C++ de simulación).
* **Sistema de Compilación:** CMake (≥ 3.24) + `vcpkg` (en modo manifiesto `vcpkg.json`) para resolución idéntica de dependencias en Ubuntu/Pop!_OS, Windows (MSVC/MinGW) y macOS (Clang/Apple Silicon).
* **Motor Analógico (SPICE):** `libngspice` (cargada dinámicamente como librería compartida `.so` / `.dll` / `.dylib` para simulación transitoria, AC/DC y modelos behavioral).
* **Motor Lógico Digital:** Cola de eventos discretos en C++20 para compuertas estándar (74XX/CMOS) + integración futura con `Verilator`.
* **Emulación de Microcontroladores:**
  * Fase 1: `simavr` (AVR / ATmega328P / Arduino).
  * Fase 2: `Unicorn Engine` / `QEMU` (ARM Cortex-M, RISC-V, ESP32) y `gpsim` (PIC).
* **Interfaz Gráfica (`freelectronics-gui`):** Qt6 (`Qt Widgets` + `QGraphicsView` acelerado por hardware).
* **Serialización y Protocolos:** `nlohmann/json` para el formato nativo de circuito (`.fcircuit.json` o `.circuit.json`) y mensajes JSON-RPC 2.0 del servidor MCP.
* **Estrategia PCB:** Exportación directa de *Netlists* y sincronización hacia **KiCad** (no se reimplementará un editor de PCB desde cero).

---

## 3. Arquitectura del Sistema

```text
┌─────────────────────────────┐       ┌──────────────────────────────┐
│  GUI (freelectronics-gui)    │       │   Agente IA / Cliente MCP    │
└──────────────┬──────────────┘       └──────────────┬───────────────┘
               │                                     │ (JSON-RPC 2.0: stdio / SSE)
               ▼                                     ▼
┌─────────────────────────────┐       ┌──────────────────────────────┐
│      Bridge UI / Canvas     │       │  Servidor (freelectronics-mcp)│
└──────────────┬──────────────┘       └──────────────┬───────────────┘
               │                                     │
               └──────────────────┬──────────────────┘
                                  ▼
┌────────────────────────────────────────────────────────────────────┐
│                Núcleo de Simulación (freelectronics-core)           │
│     [ Netlist Graph ]  +  [ libngspice ]  +  [ MCU Emulators ]     │
└────────────────────────────────────────────────────────────────────┘
Reglas de Diseño Multiplataforma (Invariantes)
Rutas de archivos: Usar exclusivamente std::filesystem::path y nombres de archivos en minúsculas (snake_case) para evitar colisiones entre sistemas sensibles a mayúsculas (Linux) e insensibles (Windows/macOS).

Carga dinámica: Encapsular dlopen / LoadLibrary en una abstracción única (freelectronics::DynamicLibrary) para cargar libngspice y plugins de periféricos en tiempo de ejecución.

IPC: Utilizar stdio en modo binario (sin traducción \r\n en Windows) y sockets TCP en 127.0.0.1 para comunicación local entre freelectronics-mcp, freelectronics-gui y freelectronics-core.

Compiladores externos: No empaquetar toolchains (avr-gcc, arm-none-eabi-gcc) dentro del binario; detectar rutas desde variables de entorno o archivo de configuración ~/.config/freelectronics/config.json.

4. Estructura del Repositorio (freelectronics)
freelectronics/
├── CMakeLists.txt              # Orquestador global C++20
├── vcpkg.json                  # Manifiesto de dependencias (nlohmann-json, ngspice, gtest, qt6)
├── ARCHITECTURE_PLAN.md        # Este documento
├── core/                       # Librería estática freelectronics-core (cero dependencias de UI)
│   ├── include/freelectronics/
│   │   ├── circuit.hpp         # Modelo de datos del grafo, componentes y redes
│   │   ├── spice_engine.hpp    # Wrapper y callbacks de libngspice
│   │   ├── mcu_interface.hpp   # Interfaz abstracta para emuladores de CPU
│   │   └── coordinator.hpp     # Reloj maestro y puente mixto (DAC/ADC virtual)
│   └── src/
├── mcp-server/                 # Ejecutable CLI (freelectronics-mcp) con protocolo MCP
│   └── src/
├── gui/                        # Aplicación de escritorio Qt6 (freelectronics-gui)
│   └── src/
├── library/                    # Catálogo declarativo de componentes (.json + .svg)
├── tests/                      # Pruebas unitarias y de integración (GoogleTest)
└── .github/workflows/          # CI/CD multiplataforma (Linux, Windows, macOS)

5. Formato Canónico de Proyecto (.circuit.json)
Este archivo es la Única Fuente de Verdad (Single Source of Truth). Separa estrictamente la topología eléctrica (params, nets) de la representación visual (ui) para facilitar el control de versiones en Git y la generación determinista por LLMs.

{
  "generator": "freelectronics",
  "schema_version": "1.0.0",
  "metadata": {
    "name": "blink_atmega328p",
    "sim_settings": {
      "step_us": 1.0,
      "logic_family": "CMOS_5V"
    }
  },
  "components": [
    {
      "id": "V1",
      "type": "dc_source",
      "params": { "voltage": 5.0 },
      "ui": { "x": 100, "y": 200, "rotation": 0 }
    },
    {
      "id": "U1",
      "type": "mcu.atmega328p",
      "params": {
        "clock_hz": 16000000,
        "firmware_path": "./build/blink.elf"
      },
      "ui": { "x": 300, "y": 200, "rotation": 0 }
    },
    {
      "id": "R1",
      "type": "resistor",
      "params": { "ohms": 330 },
      "ui": { "x": 500, "y": 180, "rotation": 0 }
    },
    {
      "id": "D1",
      "type": "led",
      "params": { "color": "red", "vf": 1.8, "if_max": 0.02 },
      "ui": { "x": 620, "y": 180, "rotation": 90 }
    }
  ],
  "nets": [
    { "name": "VCC", "pins": ["V1.pos", "U1.VCC", "U1.AVCC"] },
    { "name": "GND", "pins": ["V1.neg", "U1.GND", "D1.cathode"] },
    { "name": "NET_LED", "pins": ["U1.PB5", "R1.1"] },
    { "name": "NET_ANODE", "pins": ["R1.2", "D1.anode"] }
  ],
  "probes": [
    { "id": "P_LED", "target": "NET_LED", "type": "mixed" }
  ]
}
6. Especificación del Servidor MCP (freelectronics-mcp)El servidor debe implementar JSON-RPC 2.0 sobre stdio (transporte primario) y exponer las siguientes primitivas:Tools (Acciones Mutables y de Ejecución)project_load_or_create(path: string, create_if_missing: bool)Carga o inicializa un archivo .circuit.json en memoria.component_upsert(id: string, type: string, params: object, ui?: object)Crea o actualiza un componente validando sus parámetros contra el catálogo. Si ui se omite, asigna coordenadas libres automáticamente.net_connect(net_name: string, pins: string[])Asocia una lista de pines ("COMP_ID.PIN_NAME") a una red eléctrica.net_disconnect(pins: string[])Desconecta pines de sus redes actuales sin eliminar el componente.mcu_flash(component_id: string, firmware_path: string)Carga un binario .hex o .elf en el emulador del microcontrolador especificado.sim_run(duration_ms: float, stop_on_breakpoint: bool)Ejecuta el bucle de co-simulación mixta por el tiempo solicitado. Retorna tiempo total simulado y alertas eléctricas (cortocircuitos, sobrecorriente).probe_read(target: string, window_ms: float)Retorna métricas de señal (min_v, max_v, avg_v, frequency_hz, duty_cycle, logic_state) y muestras temporales del nodo o pin consultado.Resources (Contexto de Solo Lectura)freelectronics://circuit/state: Devuelve el .circuit.json actual enriquecido con los estados eléctricos en vivo (voltaje por nodo, estado encendido/quemado de LEDs).freelectronics://catalog/components: Esquema JSON de los componentes soportados, nombres exactos de sus pines y parámetros físicos válidos.7. Algoritmo de Co-Simulación Mixta (freelectronics::Coordinator)Para sincronizar libngspice con los emuladores de microcontroladores en intervalos discretos $\Delta t$ (ej. $1\ \mu\text{s}$):Generación de Netlist SPICE: Traducir el grafo JSON en RAM. Los pines configurados como salida digital del MCU se modelan como fuentes de voltaje controladas con resistencia interna (~$25\ \Omega$). Los pines de entrada se modelan como cargas de alta impedancia ($10\ \text{M}\Omega \parallel 5\ \text{pF}$).Paso de Emulación MCU: Avanzar el CPU $N$ ciclos equivalentes a $\Delta t$ (ej. 16 ciclos a $16\ \text{MHz}$). Registrar cambios en puertos de salida (PORTx).Actualización DAC Virtual: Si algún pin de salida cambió de estado lógico, inyectar el nuevo nivel de voltaje en libngspice mediante ngSpice_Command("alter ...").Paso Analógico SPICE: Avanzar la simulación transitoria de libngspice hasta $t + \Delta t$.Muestreo ADC / Schmitt-Trigger: Leer los voltajes resultantes en los nodos conectados a entradas del MCU, evaluar umbrales lógicos ($V_{IH} > 3.0\text{ V}$, $V_{IL} < 1.5\text{ V}$ en sistemas de 5V) o actualizar registros ADC, disparando interrupciones si corresponde.8. Hoja de Ruta de Implementación (Sprints)Sprint 1: Base CMake + Grafo + SPICE HeadlessInicializar repositorio freelectronics con CMakeLists.txt y vcpkg.json.Implementar serialización/deserialización de .circuit.json y traducción a netlist SPICE.Integrar libngspice y validar con tests unitarios (GoogleTest) la simulación de un divisor resistivo y circuito RC.
ESTADO: COMPLETADO. CMake 3.24+ / C++20, dependencias via vcpkg.json o FetchContent, carga dinámica de libngspice (DynamicLibrary), modelo Circuit con JSON, traductor a netlist, CLI freelectronics-sim y 13 pruebas GoogleTest en verde (divisor 3.75 V y RC con UIC).Sprint 2: Servidor MCP (freelectronics-mcp)Implementar el loop JSON-RPC 2.0 sobre stdio con las 7 Tools y 2 Resources.Verificar flujo completo donde un cliente IA construye un circuito, corre sim_run y lee voltajes con probe_read.
ESTADO: COMPLETADO. Servidor JSON-RPC 2.0 sobre stdio (modo binario en Windows), initialize/ping/tools-list/tools-call/resources-list/resources-read, 7 tools y 2 resources, catálogo declarativo en library/catalog.json, métricas de sonda y alertas eléctricas. Sesión E2E verificada en examples/mcp_session.jsonl. 23 pruebas GoogleTest en verde.Sprint 3: Co-Simulación MCU (simavr)Integrar simavr bajo la interfaz mcu_interface.hpp.Validar la ejecución de un firmware .elf de parpadeo (Blink) en ATmega328P interactuando con una resistencia y un LED simulados en libngspice.
ESTADO: COMPLETADO. McuInterface + backend SimAvrMcu, Coordinator con avance Δt, captura de transiciones PORTx y fuentes PWL con resistencia interna de 25 Ω, firmware blink incluido, integración en sim_run (mcu_flash + mcu.atmega328p) y ejemplos. Verificado: 50 Hz en la sonda NET_LED, 26 pruebas GoogleTest en verde.Sprint 4: Interfaz Gráfica Qt6 (freelectronics-gui) y CI MultiplataformaDesarrollar el lienzo QGraphicsView para renderizar componentes y cables en tiempo real.Configurar .github/workflows/build.yml para compilar artefactos en Ubuntu, Windows y macOS.
ESTADO: COMPLETADO. GUI Qt6 con QGraphicsView, render de componentes/redes/LEDs, simulación local y cliente MCP por QProcess para estado compartido. Build tolerante a plataformas sin ngspice/simavr/Qt6 mediante stubs y opciones CMake. CI matrix Ubuntu/Windows/macOS con vcpkg. 26 pruebas en verde con SPICE+simavr+GUI; 17 sin SPICE.

---

## 10. Extensión: motor lógico 74XX

Tras los 4 sprints se añadió `DigitalEngine` (`core/include/freelectronics/digital_engine.hpp`)
para circuitos combinacionales (`logic.not`, `logic.and`, `logic.or`,
`logic.xor`, `logic.nand`, `logic.nor`), integrado en `sim_run` como ruta alternativa
a SPICE y expuesto a `probe_read` mediante vectores `v(red)` sintéticos.

Segunda iteración: `run_timed()` implementa **eventos discretos con retardos de
propagación** (`delay_ns` por compuerta) y agendas de entrada (`schedule`), con
niveles eléctricos por familia lógica (TTL 3.5/0.2 V, CMOS 5/0 V).
`MixedSignalCoordinator` inyecta las ondas digitales en SPICE como fuentes PWL con
resistencia interna de 25 Ω, permitiendo medir LEDs de 330 Ω y divisores
1 kΩ/2.2 kΩ hacia el ESP32.

Validación realizada con el circuito complejo de `Repos/digital-design`:
decodificador BCD → 7 segmentos con 8 integrados 74LS (29 compuertas, 7 LEDs y
14 resistencias), verificado para los 10 dígitos; los divisores entregan ~3.26 V
en los segmentos encendidos. Artefactos: `examples/bcd_7seg.circuit.json`,
`examples/mcp_bcd_7seg_session.jsonl` y `tests/digital_tests.cpp`
(30 pruebas en verde con SPICE, 20 sin SPICE).

---

## 9. Licenciamiento

**freelectronics se distribuye bajo la GNU General Public License, versión 3
o (a opción del usuario) cualquier versión posterior:**
`SPDX-License-Identifier: GPL-3.0-or-later`.

* Titular del copyright: **Dante Castelán Carpinteyro** (2026).
* Texto canónico de la licencia: archivo `LICENSE` en la raíz del repositorio.
* Aviso de copyright y cabecera SPDX: archivo `COPYRIGHT`.
* Todo archivo fuente (`*.hpp`, `*.cpp`, `CMakeLists.txt`, scripts, flujos de
  CI y documentación) debe incluir la cabecera:

  ```text
  SPDX-License-Identifier: GPL-3.0-or-later
  SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
  ```

* La licencia cubre los tres componentes: `freelectronics-core`,
  `freelectronics-mcp` y `freelectronics-gui`.

### Compatibilidad de dependencias

| Dependencia | Licencia | Nota |
| --- | --- | --- |
| libngspice | BSD-like | Se carga dinámicamente; sin obligación de relicenciar |
| simavr | GPLv2-or-later | Compatible con GPLv3 |
| Unicorn Engine | BSD-2-Clause | Compatible |
| gpsim / Verilator | GPLv2+ / GPLv3 | Compatibles (futuras fases) |
| Qt6 | LGPLv3 o GPLv3 | Usar una de estas variantes; ambas compatibles |
| nlohmann/json | MIT | Compatible |

### Verificación en CI

El workflow `.github/workflows/build.yml` (Sprint 4) debe incluir un paso que
verifique la presencia de `LICENSE` y las cabeceras SPDX, por ejemplo mediante
`reuse lint`, para impedir la incorporación de archivos sin licencia.

