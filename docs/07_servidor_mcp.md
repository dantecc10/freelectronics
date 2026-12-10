<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 7. Servidor MCP (`freelectronics-mcp`)

## 7.1 Transporte

- **JSON-RPC 2.0**
- **stdio**: un mensaje JSON por línea
- En Windows, stdio se abre en modo binario (evita `\n` → `\r\n`)

```bash
build/mcp-server/freelectronics-mcp < examples/mcp_session.jsonl
```

## 7.2 Métodos de protocolo

Además del ciclo MCP habitual:

- `initialize`
- `ping`
- `tools/list` / `tools/call`
- `resources/list` / `resources/read`

`serverInfo.name` = `freelectronics-mcp`.

## 7.3 Tools (7)

| Tool | Propósito |
| --- | --- |
| `project_load_or_create` | Carga o crea un `.circuit.json` en la sesión |
| `component_upsert` | Alta/actualización de componente (valida catálogo) |
| `net_connect` | Asocia pines `"COMP.PIN"` a una red |
| `net_disconnect` | Quita pines de sus redes |
| `mcu_flash` | Asocia firmware `.elf`/`.hex` a un MCU |
| `sim_run` | Ejecuta simulación mixta el tiempo pedido |
| `probe_read` | Lee métricas de una sonda/nodo/pin |

### Notas de comportamiento

- Si `component_upsert` omite `ui`, el servidor asigna coordenadas libres.
- `sim_run` elige ruta SPICE, digital o mixta según el contenido del circuito
  (y MCU si hay firmware).
- Errores de validación se devuelven como errores JSON-RPC / payloads de tool.

## 7.4 Resources (2)

| URI | Contenido |
| --- | --- |
| `freelectronics://circuit/state` | Circuito actual + `live_state` (voltajes, LEDs, firmware…) |
| `freelectronics://catalog/components` | Catálogo JSON de componentes |

## 7.5 Sesiones de ejemplo

| Archivo | Escenario |
| --- | --- |
| [`examples/mcp_session.jsonl`](../examples/mcp_session.jsonl) | Construcción básica + sim + sonda |
| [`examples/mcp_blink_session.jsonl`](../examples/mcp_blink_session.jsonl) | MCU blink + LED |
| [`examples/mcp_bcd_7seg_session.jsonl`](../examples/mcp_bcd_7seg_session.jsonl) | Decodificador BCD→7seg + divisores ESP32 |

## 7.6 Humo rápido

```bash
printf '%s\n' \
  '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{}}' \
  '{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{}}' \
  | build/mcp-server/freelectronics-mcp
```
