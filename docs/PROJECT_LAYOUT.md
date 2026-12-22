# Organizacion del proyecto

Chilean Footballito mantiene en la raiz unicamente los archivos que necesitan
estar junto al proyecto para compilarlo o ejecutarlo. La documentacion auxiliar
y los informes historicos viven dentro de `docs/`.

## Carpetas de trabajo

| Carpeta | Contenido |
| --- | --- |
| `assets/` | Recursos graficos y de interfaz. |
| `logos_equipo/` | Escudos SVG de referencia por division. |
| `data/` | Ligas, equipos, jugadores y datos de competicion. |
| `include/` | Cabeceras C++ publicas por dominio. |
| `src/` | Implementacion C++ del juego. |
| `tests/` | Pruebas C++ y Python. |
| `tools/` | Validadores, empaquetado, build auxiliar e importadores. |
| `docs/` | Arquitectura, roadmap, guias e informes historicos. |
| `.github/` | Automatizaciones de CI del repositorio. |
| `mods/` | Overrides JSON locales opcionales; se conserva para los mods del usuario. |
| `saves/` | Partidas y configuracion local; no se versionan excepto `.gitkeep`. |

## Archivos de la raiz

- `CMakeLists.txt` y `CMakePresets.json`: configuracion de compilacion.
- `build.bat`: lanzador de compilacion para Windows.
- `actualizar_planteles.bat` y `scrape_transfermarkt.py`: importacion de plantillas.
- `Chilean_Footballito.rc` y `Chilean_Footballito.ico`: identidad del ejecutable Windows.
- `README.md`, `LEEME.txt`, `CHANGELOG.md`, `INDEX.md` e `HISTORIAL_Y_PENDIENTES_FOOTBALLITO.md`: documentacion publica y registro del desarrollo.

## Salidas locales

`out/`, `build-ci/`, `build-linux/`, `*.exe`, `*.log`, `__pycache__/` y otros archivos de
compilacion son artefactos locales ignorados por Git. Se pueden regenerar con
`build.bat --verify` y no deben incluirse en un commit ni en el ZIP de release.

El diagnostico antiguo de compilacion se conserva en
`docs/archive/build_error.txt` y la guia de MinGW en
`docs/guides/INSTALL_MINGW.md`.
