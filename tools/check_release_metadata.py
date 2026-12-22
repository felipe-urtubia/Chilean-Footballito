#!/usr/bin/env python3
"""Checks that release-facing files agree on the current application version."""
from __future__ import annotations

import re
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def read(relative: str) -> str:
    return (ROOT / relative).read_text(encoding="utf-8")


def main() -> int:
    errors: list[str] = []
    header = read("include/app_version.h")
    match = re.search(r'kVersion\[\]\s*=\s*"(v[^"\\]+)"', header)
    if not match:
        errors.append("No se encontro kVersion en include/app_version.h")
        return report(errors)

    version = match.group(1)
    wide = re.search(r'kVersionWide\[\]\s*=\s*L"([^"]+)"', header)
    if not wide or wide.group(1) != version:
        errors.append("kVersion y kVersionWide no coinciden")

    gui = read("src/gui/gui_layout.cpp")
    if "footballito::kVersionWide" not in gui:
        errors.append("La GUI no usa footballito::kVersionWide")

    readme = read("README.md")
    checks = {
        "README version": f"Versión publicada: `{version}`" in readme,
        "README release link": f"releases/tag/{version}" in readme,
        "README package name": f"Chilean-Footballito-{version}.zip" in readme,
    }
    changelog = read("CHANGELOG.md")
    checks["CHANGELOG version"] = re.search(
        rf"^## {re.escape(version)}\s+-", changelog, re.MULTILINE
    ) is not None

    leeme = read("LEEME.txt")
    checks.update(
        {
            "LEEME version": version in leeme,
            "LEEME contents": all(item in leeme for item in ("FootballManager.exe", "assets", "data", "saves")),
            "LEEME execution": "EJECUCIÓN" in leeme and "Ejecuta FootballManager.exe" in leeme,
            "LEEME closing": "Disfruten el juego" in leeme,
        }
    )
    errors.extend(f"{name} no coincide" for name, ok in checks.items() if not ok)
    return report(errors, version)


def report(errors: list[str], version: str = "") -> int:
    if errors:
        for error in errors:
            print(f"[ERROR] {error}")
        return 1
    print(f"[OK] Metadatos de release sincronizados: {version}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
