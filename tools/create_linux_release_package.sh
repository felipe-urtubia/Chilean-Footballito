#!/usr/bin/env bash
set -euo pipefail

# Creates a portable Linux package from an already verified build.
ROOT_DIR="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-linux"
BIN_DIR="${BUILD_DIR}/bin"
VERSION="$(sed -nE 's/.*kVersion\[\][[:space:]]*=.*"(v[^"\\]+)".*/\1/p' "${ROOT_DIR}/include/app_version.h" | head -n 1)"

if [[ -z "${VERSION}" || ! "${VERSION}" =~ ^v[0-9]+(\.[0-9]+){2,3}(-[A-Za-z0-9.]+)?$ ]]; then
    printf 'No se pudo leer una version valida desde include/app_version.h.\n' >&2
    exit 1
fi

for binary in FootballManager FootballManagerCLI; do
    if [[ ! -x "${BIN_DIR}/${binary}" ]]; then
        printf 'Falta el binario Linux compilado: %s\n' "${BIN_DIR}/${binary}" >&2
        exit 1
    fi
done
for directory in assets data; do
    if [[ ! -d "${ROOT_DIR}/${directory}" ]]; then
        printf 'Falta el directorio requerido: %s\n' "${ROOT_DIR}/${directory}" >&2
        exit 1
    fi
done
if [[ ! -f "${ROOT_DIR}/saves/.gitkeep" ]]; then
    printf 'Falta saves/.gitkeep; no se generara un paquete con partidas ambiguas.\n' >&2
    exit 1
fi

PACKAGE_NAME="Chilean-Footballito-Linux-${VERSION}"
STAGE="${BUILD_DIR}/release-${VERSION}"
PACKAGE="${STAGE}/${PACKAGE_NAME}"
ARCHIVE="${STAGE}/${PACKAGE_NAME}.tar.gz"

if [[ "${STAGE}" != "${BUILD_DIR}/release-"* ]]; then
    printf 'Ruta de staging inesperada: %s\n' "${STAGE}" >&2
    exit 1
fi
rm -rf -- "${STAGE}"
mkdir -p "${PACKAGE}/saves"

cp -- "${BIN_DIR}/FootballManager" "${PACKAGE}/FootballManager"
cp -- "${BIN_DIR}/FootballManagerCLI" "${PACKAGE}/FootballManagerCLI"
cp -a -- "${ROOT_DIR}/assets" "${PACKAGE}/assets"
mkdir -p "${PACKAGE}/data"
find "${ROOT_DIR}/data" -mindepth 1 -maxdepth 1 ! -name 'LigaChilena_respaldos' \
    -exec cp -a -- {} "${PACKAGE}/data/" \;
cp -- "${ROOT_DIR}/saves/.gitkeep" "${PACKAGE}/saves/.gitkeep"

cat > "${PACKAGE}/LEEME_LINUX.txt" <<EOF
CHILEAN FOOTBALLITO - LINUX
${VERSION}

CONTENIDO
- FootballManager
- FootballManagerCLI
- assets
- data
- saves

EJECUCION
1. Extrae completamente el archivo tar.gz.
2. Abre una terminal dentro de la carpeta extraida.
3. Ejecuta ./FootballManager para iniciar el juego.
4. Ejecuta ./FootballManagerCLI --validate para validar los datos.

NOTA
Esta es una version Alpha en desarrollo. No contiene partidas personales.
Disfruten el juego.
EOF

expected=(FootballManager FootballManagerCLI assets data saves LEEME_LINUX.txt)
mapfile -t actual < <(find "${PACKAGE}" -mindepth 1 -maxdepth 1 -printf '%f\n' | sort)
mapfile -t expected_sorted < <(printf '%s\n' "${expected[@]}" | sort)
if [[ "${actual[*]}" != "${expected_sorted[*]}" ]]; then
    printf 'Contenido inesperado en el paquete: %s\n' "${actual[*]}" >&2
    exit 1
fi

if find "${PACKAGE}/saves" -type f ! -name .gitkeep -print -quit | grep -q .; then
    printf 'El paquete contiene partidas personales.\n' >&2
    exit 1
fi

if find "${PACKAGE}/data" -type d -name LigaChilena_respaldos -print -quit | grep -q .; then
    printf 'El paquete contiene snapshots de desarrollo en data/LigaChilena_respaldos.\n' >&2
    exit 1
fi

tar -C "${STAGE}" -czf "${ARCHIVE}" "${PACKAGE_NAME}"
printf 'Paquete creado: %s\nTamano: %s bytes\nSHA-256: ' "${ARCHIVE}" "$(stat -c '%s' "${ARCHIVE}")"
sha256sum "${ARCHIVE}" | cut -d ' ' -f 1
