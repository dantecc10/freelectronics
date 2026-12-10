<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 10. Interfaz gráfica (`freelectronics-gui`)

## 10.1 Arranque

```bash
build/gui/freelectronics-gui
build/gui/freelectronics-gui examples/bcd_7seg.circuit.json
```

Requisito: Qt6 Widgets (`qt6-base-dev`). Para pruebas sin display:

```bash
QT_QPA_PLATFORM=offscreen build/gui/freelectronics-gui examples/divider.circuit.json
```

## 10.2 Vistas

| Vista | Atajo | Descripción |
| --- | --- | --- |
| **Esquemático** | `Ctrl+1` | Editor de diagrama: símbolos, pines, cables trunk |
| **Protoboard** | `Ctrl+2` | Montaje gráfico: DIP 74LS Fritzing, display, jumpers |

Menú **Vista** y botones en la barra de herramientas.

## 10.3 Navegación del lienzo (`SchematicView`)

| Acción | Control |
| --- | --- |
| Zoom | Rueda del ratón (anclado al cursor) |
| Pan | Botón medio, o **Space** + arrastre izquierdo |
| Ajustar a ventana | Vista → Ajustar / toolbar |
| Zoom 100 % | Vista → Zoom 100 % |

Rubber-band selection en modo normal; el pan no compite con la selección
mientras Space/medio están activos.

## 10.4 Editor esquemático

### Capacidades

- **Arrastrar** componentes → escribe `ui.x/y` en el `Circuit`.
- **Doble clic** → rota 90° (`ui.rotation`).
- **Paleta** (dock izquierdo): tipos del catálogo; “Añadir al lienzo” o doble clic.
- **Inspector** (dock derecho): `id`, `type`, `params` JSON editables.
- **Eliminar** selección: `Delete` / `Backspace` / menú Editar.
- **Organizar esquemático**: auto-layout por profundidad de red (fuentes a la izquierda).
- **Undo / Redo**: pila de snapshots del circuito.
- **Guardar / Guardar como**: persiste el JSON incluyendo `ui`.

### Render

- `ComponentItem` dibuja símbolos IEEE-ish según `catalog.symbol`.
- Pines coloreados entrada/salida (`is_output_pin`).
- Cables ortogonales por red (tronco + bajantes).
- Tras simular: color de cable por voltaje; LEDs con relleno “on”.

## 10.5 Vista protoboard

### Empaquetado físico

Las compuertas individuales del JSON se agrupan en chips DIP reales:

| Compuertas | Chip mostrado |
| --- | --- |
| `logic.not` | 74LS04 |
| `logic.and` / `nand` | 74LS08 |
| `logic.or` / `nor` | 74LS32 |
| `logic.xor` | 74LS86 |

Además:

- Fuentes DC cableadas → DIP switch.
- 7 LEDs de segmento (`DSA`…`DSG`) → `display_7seg.svg`.
- Resistencias/capacitores **solo si están en alguna red** (≥2 pines).
- Fuente 5 V + rieles + condensadores de desacoplo junto a cada DIP.
- Hasta dos protoboards si el circuito es grande.

### Filtro anti-huérfanos

Un componente **no se dibuja** en protoboard si no participa en ninguna red
con al menos dos pines. Así se evita basura visual.

### Piezas y licencia

SVGs en `library/breadboard/` (Fritzing, **CC BY-SA 3.0**). Ver
[doc 13](13_licencias_y_atribuciones.md) y `ATTRIBUTION.md`.

### Simulación visual

La misma corrida local/MCP colorea jumpers y enciende glows del display.

## 10.6 Simulación desde la GUI

| Acción | Comportamiento |
| --- | --- |
| Ejecutar (local) | `SpiceEngine` / validación / coloreado en ambas escenas |
| Conectar MCP | Elige binario `freelectronics-mcp`, `QProcess` stdio |
| Ejecutar vía MCP | `sim_run` + `resources/read` `circuit/state` |

## 10.7 Archivos clave

| Archivo | Rol |
| --- | --- |
| `gui/src/main_window.cpp` | Shell, docks, menús, undo |
| `gui/src/schematic_view.cpp` | Zoom/pan |
| `gui/src/circuit_scene.cpp` | Escena esquemática |
| `gui/src/component_item.cpp` | Ítems arrastrables |
| `gui/src/breadboard_scene.cpp` | Escena protoboard |
| `gui/src/mcp_client.cpp` | Cliente JSON-RPC |
| `core/src/auto_layout.cpp` | Layout por profundidad |
