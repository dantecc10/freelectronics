<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 8. Motor digital y señal mixta

## 8.1 `DigitalEngine`

Implementación: `core/src/digital_engine.cpp`.

Evalúa redes de compuertas `logic.*`:

| Modo | Método | Uso |
| --- | --- | --- |
| Punto fijo | `run()` | Verificación lógica rápida sin tiempo |
| Temporizado | `run_timed(duration_s, step_s)` | Eventos discretos con `delay_ns` |

### Retardos

- Cada compuerta puede definir `delay_ns` en `params`.
- Defaults orientativos: ~10 ns (TTL), ~50 ns (CMOS) según familia.

### Entradas programadas

Las fuentes / nodos de entrada pueden incluir `schedule`: lista de
`{ t_s|t_ms|t_us|t_ns, voltage }` para barrer estímulos en el tiempo.

## 8.2 Familias lógicas (`logic_family`)

| Valor | Alto / Bajo (aprox.) al inyectar en SPICE |
| --- | --- |
| `CMOS_5V` | 5.0 V / 0.0 V |
| `TTL_5V` | 3.5 V / 0.2 V |

## 8.3 `MixedSignalCoordinator`

Cuando hay compuertas **y** se requiere SPICE (cargas LED, divisores, etc.):

1. `DigitalEngine::run_timed` genera formas de onda.
2. Se inyectan en el netlist como fuentes **PWL** con resistencia de salida
   ~25 Ω.
3. SPICE avanza el transitorio con esas excitaciones.
4. Se pueden leer voltajes en nodos de carga (p. ej. divisores 1 kΩ / 2.2 kΩ).

`sim_run` (MCP) selecciona automáticamente esta ruta si detecta lógica.

## 8.4 Caso de referencia: BCD → 7 segmentos

Circuito: [`examples/bcd_7seg.circuit.json`](../examples/bcd_7seg.circuit.json)

- Decodificador 74LS (compuertas individuales en el JSON).
- 7 LEDs + resistencias de segmento.
- Divisores hacia niveles “ESP32”.

Verificación vía tests `DigitalTest.*` y sesión
`examples/mcp_bcd_7seg_session.jsonl`.
