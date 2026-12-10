<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 12. Pruebas y CI

## 12.1 Ejecutar tests locales

```bash
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Filtro por suite:

```bash
ctest --test-dir build -R AutoLayout --output-on-failure
ctest --test-dir build -R DigitalTest --output-on-failure
```

## 12.2 Suites principales

| Prefijo | Cobertura |
| --- | --- |
| `CircuitTest.*` | Modelo JSON, validación, lookups |
| `NetlistTest.*` | Traducción SPICE determinista |
| `SpiceEngineTest.*` | Divisor, RC, errores (requiere ngspice) |
| `DigitalTest.*` | BCD 10 dígitos, retardos, cargas ESP32 |
| `McpTest.*` | Tools/resources, sim, MCU flash |
| `McuTest.*` | simavr + coordinator (si hay simavr) |
| `AutoLayoutTest.*` | Layout por profundidad y round-trip `ui` |

## 12.3 CI GitHub Actions

Workflow: [`.github/workflows/build.yml`](../.github/workflows/build.yml)

| OS | ngspice | simavr | Notas |
| --- | --- | --- | --- |
| Ubuntu | ON | ON | Matriz completa |
| Windows | OFF (stub) | OFF | vcpkg + Qt |
| macOS | OFF (stub) | OFF | vcpkg + Qt |

Pasos: checkout → deps → cmake → build → `ctest` (`QT_QPA_PLATFORM=offscreen`) → install smoke.

## 12.4 Criterio de verde

Un cambio no debería romper:

1. `ctest` en Linux con ngspice+simavr.
2. Compilación GUI si Qt6 está presente.
3. Sesiones MCP de ejemplo (al menos initialize + tools/list).
