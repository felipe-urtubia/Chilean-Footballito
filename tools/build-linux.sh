#!/usr/bin/env bash
set -euo pipefail

# Chilean Footballito - build for Linux/POSIX.
# The Win32 GUI is intentionally excluded by CMake on non-Windows systems;
# FootballManager and FootballManagerCLI both run the complete console game.

ROOT_DIR="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-linux"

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
