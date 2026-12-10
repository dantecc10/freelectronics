<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 4. Formato canónico `.circuit.json`

## 4.1 Rol

El archivo `.circuit.json` es la **única fuente de verdad** del proyecto:

- Topología eléctrica (`components`, `nets`, `probes`, `params`).
- Presentación esquemática opcional (`ui`).
- Metadatos de simulación (`metadata.sim_settings`).

Se serializa con `nlohmann/json`. El generador por defecto es `"freelectronics"`
y el esquema actual `"1.0.0"`.

## 4.2 Estructura de alto nivel

```json
{
  "generator": "freelectronics",
  "schema_version": "1.0.0",
  "metadata": {
    "name": "mi_circuito",
    "sim_settings": {
      "step_us": 1.0,
      "logic_family": "CMOS_5V"
    }
  },
  "components": [],
  "nets": [],
  "probes": []
}
```

## 4.3 Componentes

```json
{
  "id": "R1",
  "type": "resistor",
  "params": { "ohms": 1000 },
  "ui": { "x": 300, "y": 200, "rotation": 0 }
}
```

| Campo | Obligatorio | Descripción |
| --- | --- | --- |
| `id` | sí | Identificador único en el circuito |
| `type` | sí | Clave del catálogo (`library/catalog.json`) |
| `params` | sí (objeto) | Parámetros físicos; pueden estar vacíos |
| `ui` | no | Posición esquemática; si falta, MCP/GUI pueden asignar |

### `ui`

| Campo | Tipo | Notas |
| --- | --- | --- |
| `x`, `y` | enteros | Coordenadas del lienzo esquemático |
| `rotation` | entero | 0 / 90 / 180 / 270 (grados) |

La vista **protoboard** no usa aún un bloque `breadboard` en el JSON: calcula
colocación empaquetando tipos lógicos en DIP. Eso puede evolucionarse (ver hoja
de ruta).

## 4.4 Redes (`nets`)

```json
{
  "name": "MID",
  "pins": ["R1.2", "R2.1"]
}
```

- Cada pin se escribe como `"COMPONENTE.PIN"` (el separador es el **último** punto).
- Nombres de masa reconocidos al traducir a SPICE: `GND`, `ground`, `0`, `VSS`
  → nodo SPICE `0`.

## 4.5 Sondas (`probes`)

```json
{
  "id": "P_MID",
  "target": "MID",
  "type": "mixed"
}
```

`target` puede ser nombre de red o referencia de pin. El CLI y `probe_read`
reportan min/max/avg (y métricas adicionales según el motor).

## 4.6 `sim_settings`

| Campo | Default | Uso |
| --- | --- | --- |
| `step_us` | `1.0` | Paso transitorio sugerido (microsegundos) |
| `logic_family` | `CMOS_5V` | Niveles eléctricos al acoplar lógica↔SPICE (`TTL_5V` o `CMOS_5V`) |

## 4.7 Validación

`Circuit::validate()` detecta, entre otros:

- ids de componente duplicados,
- pines repetidos en redes,
- referencias a componentes inexistentes,
- inconsistencias básicas de estructura.

La validación de **tipos/parámetros contra el catálogo** la hace sobre todo el
servidor MCP al ejecutar `component_upsert`.

## 4.8 Ejemplo mínimo (divisor)

Ver [`examples/divider.circuit.json`](../examples/divider.circuit.json):

- `V1` 5 V, `R1` 1 kΩ, `R2` 3 kΩ → nodo `MID` ≈ 3.75 V.
