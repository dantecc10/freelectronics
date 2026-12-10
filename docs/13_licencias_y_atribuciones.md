<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 13. Licencias y atribuciones

## 13.1 Código de freelectronics

- Licencia: **GNU GPL v3 o posterior** (`GPL-3.0-or-later`)
- Textos: [`LICENSE`](../LICENSE), [`COPYRIGHT`](../COPYRIGHT)
- Cada fuente lleva cabeceras SPDX:

```text
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
```

Metadatos REUSE: [`.reuse/dep5`](../.reuse/dep5).

## 13.2 Piezas breadboard (Fritzing)

Directorio: `library/breadboard/`

| Licencia | CC BY-SA 3.0 |
| --- | --- |
| Detalle por archivo | [`library/breadboard/ATTRIBUTION.md`](../library/breadboard/ATTRIBUTION.md) |
| Orígenes | Adr-hyng/74LS-Series-Fritzing-Parts, fritzing/fritzing-parts |

Compatible con la distribución GPL del programa **siempre que se preserve la
atribución y se respeten las condiciones de CC BY-SA** sobre esas piezas.

## 13.3 Dependencias de runtime / build

| Dependencia | Licencia | Notas |
| --- | --- | --- |
| libngspice | BSD-like | Carga dinámica |
| simavr | GPLv2-or-later | Backend MCU opcional |
| Qt6 | LGPLv3 / GPLv3 | Solo GUI |
| nlohmann/json | MIT | FetchContent / vcpkg |
| GoogleTest | BSD-3-Clause | Solo tests |

## 13.4 Identidad de commits

Los commits del repositorio se firman / atribuyen a la identidad GitHub
**dantecc10** (Dante Castelán Carpinteyro). No se añaden trailers de coautoría
de agentes.
