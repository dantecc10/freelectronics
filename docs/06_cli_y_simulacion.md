<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 6. CLI y simulación headless

## 6.1 Ejecutable

`freelectronics-sim` — aplicación de línea de comandos sin dependencias de UI.

```bash
build/apps/freelectronics-sim/freelectronics-sim --help
```

## 6.2 Opciones principales

| Opción | Descripción |
| --- | --- |
| `--circuit <archivo>` | Ruta al `.circuit.json` (obligatoria) |
| `--netlist-only` | Imprime el deck SPICE y termina |
| `--duration <ms>` | Duración de la simulación (default 10 ms) |
| `--step <us>` | Paso transitorio (default 1 µs) |
| `--library <ruta>` | Ruta explícita a `libngspice` |

También respeta `FREELECTRONICS_NGSPICE_LIBRARY`.

## 6.3 Ejemplos

```bash
# Solo netlist
build/apps/freelectronics-sim/freelectronics-sim \
  --circuit examples/divider.circuit.json --netlist-only

# Simulación 1 ms
build/apps/freelectronics-sim/freelectronics-sim \
  --circuit examples/divider.circuit.json --duration 1 --step 1
```

Salida esperada del divisor (R1=1 kΩ, R2=3 kΩ, V=5 V):

```text
tiempo simulado: 0.001 s (… muestras)
sonda P_MID [v(n_mid)]: min=3.75 V max=3.75 V avg=3.75 V …
```

## 6.3 Pipeline interno

1. `Circuit::load`
2. `Circuit::validate`
3. `generate_netlist` → líneas SPICE (`* freelectronics …`, componentes, `.tran`, `.end`)
4. `SpiceEngine::run` (carga dinámica de libngspice)
5. Impresión de sondas desde `SimulationResult`

## 6.4 Stub sin ngspice

Con `-DFREELECTRONICS_REQUIRE_NGSPICE=OFF` el core enlaza `spice_engine_stub.cpp`:
la API existe pero no ejecuta simulación real (útil para CI sin la librería).
