#!/usr/bin/env bash
set -euo pipefail

# Chilean Footballito - build for Linux/POSIX.
# The Win32 GUI is intentionally excluded by CMake on non-Windows systems;
# FootballManager and FootballManagerCLI both run the complete console game.

PACKAGE=0
case "${1:-}" in
    '') ;;
    --package) PACKAGE=1 ;;
    --help|-h)
        printf 'Uso: bash tools/build-linux.sh [--package]\n'
        printf '  --package  compila, prueba, valida y crea el paquete Linux.\n'
        exit 0
        ;;
    *)
        printf 'Opcion desconocida: %s\n' "$1" >&2
        printf 'Usa --help para ver las opciones disponibles.\n' >&2
        exit 2
        ;;
esac

ROOT_DIR="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-linux"

for command_name in cmake g++; do
    if ! command -v "${command_name}" >/dev/null 2>&1; then
        printf 'No se encontro el comando requerido: %s\n' "${command_name}" >&2
        exit 1
    fi
done

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=ON \
    -DFM_COPY_TO_ROOT=OFF

if [[ -n "${CMAKE_BUILD_PARALLEL_LEVEL:-}" ]]; then
    cmake --build "${BUILD_DIR}" --config Release \
        --parallel "${CMAKE_BUILD_PARALLEL_LEVEL}" \
        --target FootballManager FootballManagerCLI FootballManagerTests
else
    cmake --build "${BUILD_DIR}" --config Release --parallel \
        --target FootballManager FootballManagerCLI FootballManagerTests
fi

if command -v ctest >/dev/null 2>&1; then
    ctest --test-dir "${BUILD_DIR}" --output-on-failure --no-tests=error
else
    "${BUILD_DIR}/bin/FootballManagerTests"
fi

"${BUILD_DIR}/bin/FootballManagerCLI" --validate

printf '\nBuild complete:\n  %s\n  %s\n' \
    "${BUILD_DIR}/bin/FootballManager" \
    "${BUILD_DIR}/bin/FootballManagerCLI"

if [[ "${PACKAGE}" -eq 1 ]]; then
    bash "${ROOT_DIR}/tools/create_linux_release_package.sh"
fi
