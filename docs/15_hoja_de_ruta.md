<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 15. Hoja de ruta

## 15.1 Completado

- [x] Core CMake + Circuit + netlist + SPICE dinámico
- [x] Servidor MCP (7 tools + 2 resources)
- [x] Motor digital temporizado + acoplamiento SPICE
- [x] Co-simulación AVR (simavr)
- [x] GUI esquemática editable (zoom/pan, drag, paleta, undo, auto-layout)
- [x] Vista protoboard con empaquetado 74LS + Fritzing
- [x] CI multiplataforma
- [x] Documentación seccionada en `docs/`

## 15.2 Mejoras próximas (UI/UX)

- [ ] Colocación protoboard **persistida** en JSON (`breadboard: {board,col,row}`)
- [ ] Layout pin-a-pin del BCD alineado 1:1 con el mapa de `digital-design`
- [ ] Cableado editable / menos solape de buses
- [ ] Pasos de montaje progresivos (como la guía de 7 pasos pedagógica)
- [ ] Símbolos esquemáticos SVG externos además del paint en código
- [ ] Zoom/pan y selección refinados en protoboard (drag de piezas en rejilla)

## 15.3 Motor y plataformas

- [ ] Export netlist / sincronización **KiCad**
- [ ] Backends MCU adicionales (Unicorn/QEMU, PIC, ESP32)
- [ ] TCP local además de stdio para multi-cliente MCP
- [ ] Documento compartido GUI↔MCP en tiempo real (una sola sesión)
- [ ] Análisis AC / más instrumentos virtuales

## 15.3 Documentación viva

Mantener este índice y los capítulos alineados con el código en cada sprint.
El plan histórico detallado sigue en [`sources/context.md`](../sources/context.md).
