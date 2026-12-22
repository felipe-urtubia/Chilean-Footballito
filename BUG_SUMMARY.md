# Auditoria de incidencias - Chilean Footballito

**Fecha de revision:** 2026-12-21
**Estado:** informe vigente para el candidato `v0.1.2.3-alpha`

Este documento reemplaza el resumen antiguo que mantenia como criticos varios problemas ya corregidos. Las incidencias historicas se conservan en Git, pero no deben usarse como una lista de bloqueos actual.

## Resultado ejecutivo

La compilacion Release, CTest y el validador de datos se ejecutaron antes de esta auditoria:

- CTest: 1/1 pruebas registradas aprobadas.
- Validacion de datos: 88 equipos, 2.151 jugadores, 0 errores y 0 advertencias.
- `git diff --check`: sin errores de espacios.

No hay un bug critico reproducido en la verificacion actual. Los hallazgos del informe anterior quedan clasificados asi:

| Hallazgo historico | Estado actual | Evidencia |
|---|---|---|
| `Career::myTeam` sin inicializacion | Corregido | `Career::Career()` inicializa `myTeam(nullptr)`. |
| Dereferencias de `myTeam` en la GUI | Corregido/guardado | Las vistas de gestion comprueban el club antes de construir el modelo. |
| Carga de partidas con presupuesto o deuda negativa | Corregido | `validateLoadedCareerBasics()` rechaza valores negativos; los importadores normalizan campos financieros. |
| Plantillas vacias despues de importar datos | Corregido | `finalizeLoadedTeam()` completa posiciones y tamano minimo de plantilla. |
| `activeTeams` fuera de rango | Corregido en API publica | Los servicios usan `getActiveTeamAt()` y validadores de indices. |
| Jornadas fuera de rango | Parcialmente endurecido | Las vistas publicas validan `currentWeek`; los accesos internos dependen de la invariancia del calendario y quedan como deuda tecnica no bloqueante. |
| Campos de jugadores o contratos negativos | Corregido en carga | Los decodificadores y normalizadores aplican limites seguros. |

## Riesgos residuales no bloqueantes

1. Consolidar los accesos directos a `schedule` en un unico helper con comprobacion de rango.
2. Añadir pruebas de simulacion de temporadas largas y de archivos de guardado corruptos.
3. Mantener una prueba de humo del paquete final para Windows y Linux.

Estos puntos son mejoras de robustez, no fallos confirmados por la verificacion de este candidato.

## Criterio de cierre

Un incidente vuelve a este informe solo si tiene un caso reproducible, un archivo afectado, una prueba que falla y una correccion pendiente. Las listas de tareas historicas no se consideran bugs abiertos por si solas.
