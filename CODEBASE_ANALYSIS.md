# Analisis actual del codigo

**Fecha:** 2026-12-21
**Version objetivo:** `v0.1.2.3-alpha`

## Resumen

Chilean Footballito es un simulador de gestion en C++17 con una separacion progresiva entre modelos, servicios de carrera, simulacion, IA, transferencias, persistencia y GUI Win32. El arbol actual compila en Release, pasa CTest y valida los datos locales sin errores ni advertencias.

## Capas principales

| Capa | Responsabilidad | Estado |
|---|---|---|
| `src/engine` | Modelos, carrera, selecciones y reglas compartidas | Operativa |
| `src/career` | Calendario, servicios semanales, copas, contratos e informes | Operativa |
| `src/simulation` | Motor de partido, eventos, cansancio y postproceso | Operativa |
| `src/ai` | Formaciones, rotaciones y decisiones de equipos no controlados | Operativa |
| `src/transfers` | Mercado, negociacion, roles y clausulas | Operativa |
| `src/io` | Importacion, guardado, carga y validacion | Operativa |
| `src/gui` | Dashboard, tacticas, Match Center y ventanas de gestion | Operativa |
| `tests` y `tools` | Regresiones, validacion y mantenimiento de datos | Operativa |

## Sistemas destacados en esta version

- Roles contractuales con seguimiento por minutos reales.
- Reuniones de contrato, promesas y ofertas de mercado con rol visible.
- Calendario domestico con liga, Copa Chile, Copa de la Liga y Supercopa.
- Descanso, carga de trabajo y rotacion conectados con el calendario.
- Tablero tactico con plan de partido, duties, presion y campo visual.
- Persistencia compatible con partidas anteriores.
- Build de Windows y flujo de compilacion Linux documentado.

## Calidad y datos

La verificacion mas reciente informa:

```text
CTest: 1/1 pruebas registradas aprobadas
Equipos validados: 88
Jugadores validados: 2.151
Errores: 0
Advertencias: 0
```

## Deuda tecnica priorizada

1. Centralizar todos los accesos a jornadas en un helper con bounds checking.
2. Añadir pruebas de temporadas largas y de guardados truncados.
3. Incorporar smoke tests del paquete final para Windows y Linux.
4. Reducir responsabilidades residuales de `week_simulation.cpp` mediante servicios mas pequeños.

Ninguno de estos puntos bloquea el candidato actual; todos tienen seguimiento en `HISTORIAL_Y_PENDIENTES_FOOTBALLITO.md`.

## Regla de mantenimiento

Cada cambio de sistema debe actualizar el historial, el changelog y este analisis solo cuando cambie la arquitectura o el estado de calidad. Los informes de bugs deben contener unicamente hallazgos reproducibles o riesgos tecnicos explicitamente clasificados.
