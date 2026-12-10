<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 1. Introducción y visión

## 1.1 Qué es freelectronics

**freelectronics** es una suite libre de simulación electrónica mixta
(analógica + digital + MCU) pensada como alternativa de código abierto a
herramientas propietarias tipo Proteus VSM.

Combina:

1. Un **núcleo headless** (`freelectronics-core`) que modela el circuito,
   genera netlists SPICE y coordina motores de simulación.
2. Un **servidor MCP** (`freelectronics-mcp`) para que agentes de IA construyan
   y simulen circuitos mediante herramientas JSON-RPC.
3. Una **interfaz gráfica Qt6** (`freelectronics-gui`) con vista esquemática
   editable y vista protoboard gráfica (piezas estilo Fritzing).

## 1.2 Objetivos de diseño

| Principio | Significado práctico |
| --- | --- |
| **Headless-first** | Toda la simulación funciona sin GUI (CLI + MCP). La GUI es cliente, no el motor. |
| **Linux-first** | Desarrollo y CI priorizan GNU/Linux; Windows y macOS se soportan con stubs cuando faltan libs del sistema. |
| **Una sola fuente de verdad** | El archivo `.circuit.json` describe topología y UI; no hay estado oculto obligatorio fuera de él. |
| **IA-nativo** | El servidor MCP expone mutaciones y lecturas del mismo grafo que usa un humano en la GUI. |
| **Carga dinámica de SPICE** | `libngspice` se abre en runtime (`DynamicLibrary`), no se enlaza estáticamente. |

## 1.3 Audiencia

- Estudiantes de electrónica / diseño digital que montan circuitos en protoboard
  y necesitan ver esquemático + disposición física + simulación.
- Desarrolladores que integran freelectronics vía CLI o MCP.
- Agentes LLM que generan o depuran circuitos con las tools MCP.

## 1.4 Qué puede hacer hoy (0.1.0)

- Modelar circuitos en JSON (fuentes, R/L/C, LED/diodo, tierra, compuertas
  lógicas, ATmega328P).
- Simular transitorio SPICE (divisor, RC, cargas de LED).
- Evaluar lógica combinacional con retardos y acoplarla a SPICE (BCD → 7 seg).
- Co-simular firmware AVR (blink) con SPICE vía simavr.
- Editar esquemáticos en GUI (drag, rotar, paleta, undo, auto-layout).
- Visualizar montaje tipo protoboard empaquetando compuertas en chips 74LS.

## 1.5 Qué no pretende ser (aún)

- Editor de PCB completo (la hoja de ruta apunta a exportar hacia KiCad).
- Sustituto total de ngspice/GUI propietarias para análisis AC/noise avanzados.
- Emulación ESP32 / Cortex-M (planificada; hoy solo AVR vía simavr).

## 1.6 Repositorio

- GitHub: <https://github.com/dantecc10/freelectronics>
- Licencia: GPL-3.0-or-later
- Autor: Dante Castelán Carpinteyro (`dantecc10`)
