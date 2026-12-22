# Compilacion y paquete Linux

## Requisitos

- CMake 3.20 o posterior.
- Un compilador C++17, por ejemplo `g++`.
- `ctest`, `tar` y `sha256sum`.

## Compilar y validar

Desde la raiz del proyecto:

```bash
bash tools/build-linux.sh
```

El script genera `build-linux/bin/FootballManager`,
`build-linux/bin/FootballManagerCLI` y `build-linux/bin/FootballManagerTests`,
ejecuta CTest y valida los datos del juego.

Para hacer todo el proceso y generar también el paquete portable en un solo
paso:

```bash
bash tools/build-linux.sh --package
```

## Crear el paquete portable

Despues de una compilacion correcta:

```bash
bash tools/create_linux_release_package.sh
```

El archivo `Chilean-Footballito-Linux-vX.Y.Z-alpha.tar.gz` se crea dentro de
`build-linux/release-vX.Y.Z-alpha/`. El empaquetador lee la version desde
`include/app_version.h`, incluye solo los binarios, `assets`, `data` y una
carpeta `saves` vacia, y muestra el SHA-256 final.

Para iniciar el juego desde el paquete:

```bash
./FootballManager
```
