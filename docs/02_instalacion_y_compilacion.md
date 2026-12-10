<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro
-->

# 2. Instalación y compilación

## 2.1 Requisitos mínimos

| Herramienta | Versión | Notas |
| --- | --- | --- |
| CMake | ≥ 3.24 | Orquestador del proyecto |
| Compilador C++20 | GCC ≥ 12 / Clang ≥ 15 / MSVC reciente | `-std=c++20` |
| libngspice | compartida (`.so`/`.dll`/`.dylib`) | Obligatoria salvo stub |
| Git | cualquiera | Para clonar y FetchContent |

## 2.2 Dependencias del sistema (Ubuntu / Pop!_OS)

```bash
sudo apt update
sudo apt install -y \
  build-essential cmake git \
  libngspice0-dev \
  libsimavr-dev libelf-dev \
  qt6-base-dev
```

| Paquete | Para qué |
| --- | --- |
| `libngspice0-dev` | Motor SPICE (headers + `.so`) |
| `libsimavr-dev` + `libelf-dev` | Co-simulación AVR (opcional) |
| `qt6-base-dev` | GUI (`freelectronics-gui`) |
| (opcional) plugin SVG | `libqt6svg6` suele venir como dependencia; permite cargar `.svg` Fritzing vía `QPixmap` |

Sin Qt6 el proyecto **compila igual**: solo se omite la GUI.
Sin simavr se omite el backend MCU.
Sin ngspice se puede forzar el stub (ver §2.5).

## 2.3 Dependencias via FetchContent / vcpkg

Si no están instalados en el sistema, CMake puede obtener:

- `nlohmann/json`
- `GoogleTest`

con `FREELECTRONICS_USE_FETCHCONTENT=ON` (por defecto).

Con **vcpkg** (manifiesto [`vcpkg.json`](../vcpkg.json)):

```bash
cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake \
  -DCMAKE_BUILD_TYPE=Release
```

## 2.4 Compilación estándar

```bash
git clone git@github.com:dantecc10/freelectronics.git
cd freelectronics

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DFREELECTRONICS_BUILD_GUI=ON \
  -DFREELECTRONICS_REQUIRE_NGSPICE=ON \
  -DFREELECTRONICS_ENABLE_SIMAVR=ON

cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### Binarios generados (rutas típicas)

| Binario | Ruta |
| --- | --- |
| CLI | `build/apps/freelectronics-sim/freelectronics-sim` |
| MCP | `build/mcp-server/freelectronics-mcp` |
| GUI | `build/gui/freelectronics-gui` |
| Tests | `build/tests/freelectronics-tests` |

## 2.5 Opciones CMake relevantes

| Opción | Default | Efecto |
| --- | --- | --- |
| `FREELECTRONICS_BUILD_TESTS` | ON | Compila GoogleTest |
| `FREELECTRONICS_BUILD_CLI` | ON | Compila `freelectronics-sim` |
| `FREELECTRONICS_BUILD_MCP` | ON | Compila servidor MCP |
| `FREELECTRONICS_BUILD_GUI` | ON | Intenta compilar GUI si hay Qt6 |
| `FREELECTRONICS_REQUIRE_NGSPICE` | ON | `FATAL_ERROR` si no hay libngspice; OFF → stub |
| `FREELECTRONICS_ENABLE_SIMAVR` | ON | Busca simavr/elf |
| `FREELECTRONICS_USE_FETCHCONTENT` | ON | Descarga json/gtest si faltan |

Ejemplo sin SPICE real (útil en CI Windows/macOS):

```bash
cmake -S . -B build \
  -DFREELECTRONICS_REQUIRE_NGSPICE=OFF \
  -DFREELECTRONICS_ENABLE_SIMAVR=OFF
```

## 2.6 Instalación de artefactos

```bash
cmake --install build --prefix /usr/local
```

Se instalan bibliotecas, headers, `catalog.json`, piezas breadboard (si
existen) y documentación básica.

## 2.7 Problemas frecuentes

### Qt6 no encontrado

```text
Qt6 no encontrado: se deshabilita freelectronics-gui
```

Instalar `qt6-base-dev` o pasar `-DCMAKE_PREFIX_PATH=/ruta/a/Qt/6.x/gcc_64`.

### libngspice no encontrada

```text
Se requiere libngspice ... FREELECTRONICS_REQUIRE_NGSPICE=OFF
```

Instalar `libngspice0-dev` o desactivar el requisito.

### `dubious ownership` en git (Linux)

Si el directorio pertenece a otro UID, git puede exigir `safe.directory`.
Preferible corregir permisos del árbol; no hace falta cambiar la config global
si se usa `git -c safe.directory=<ruta> …` en scripts.

### SVG borrosos en protoboard

Comprobar que exista el plugin de imagen SVG de Qt (`libqsvg.so` en
`qt6/plugins/imageformats/`) y que `library/breadboard/*.svg` esté accesible.
La GUI define `FREELECTRONICS_BREADBOARD_PATH` en compile-time hacia el árbol
fuente; al instalar, usar `share/freelectronics/breadboard` o la variable de
entorno homónima.
