# Analisis tecnico de incidencias

**Revision:** 2026-12-21
**Rama:** `main`
**Objetivo:** dejar una fotografia verificable del estado de calidad antes del candidato `v0.1.2.3-alpha`.

## 1. Persistencia y carga

### Resultado: estable

- `Career::Career()` deja todos los campos de control, incluido `myTeam`, en un estado definido.
- `validateLoadedCareerBasics()` comprueba temporada, semana, dia, fecha, equipos, plantilla, presupuesto, deuda y finanzas basicas de los jugadores.
- `finalizeLoadedTeam()` normaliza posiciones, completa la plantilla minima y garantiza cobertura por puesto al importar datos.
- El formato de guardado acepta campos nuevos de contratos, minutos y promesas sin romper partidas anteriores.

### Riesgo residual

La recuperacion de un nombre de club que ya no existe devuelve una carga invalida de forma controlada, pero conviene registrar un mensaje visible para el usuario en futuras iteraciones.

## 2. Calendario y simulacion

### Resultado: estable bajo las invariantes actuales

- Las vistas de calendario y competiciones validan que `currentWeek` este dentro de `schedule` antes de leer una jornada.
- Los servicios de carrera usan `getActiveTeamAt()` para resolver participantes y omiten referencias inexistentes.
- La programacion de liga, Copa Chile, Copa de la Liga y Supercopa se reconstruye en la transicion de temporada.

### Riesgo residual

Quedan algunos accesos internos directos a `schedule[currentWeek - 1]` en fases que reciben una carrera ya inicializada. Se recomienda centralizarlos en un helper de acceso seguro y cubrir el caso de calendario vacio con una prueba dedicada.

## 3. Interfaz y modelos

### Resultado: sin crash reproducido

- Las pantallas de gestion muestran un estado vacio cuando no hay club activo.
- Las listas de jugadores se construyen desde la plantilla validada; los punteros opcionales se comprueban antes de usarse.
- El Match Center y el tablero tactico reutilizan alineaciones ya filtradas por disponibilidad, lesion y suspension.

## 4. Economia y contratos

### Resultado: validado

- Presupuesto, deuda, salario, valor de mercado y clausulas se normalizan al cargar datos.
- Los roles prometidos usan minutos reales, incluidos minutos desde el banquillo.
- Las reuniones, renovaciones y ofertas de mercado muestran riesgo y rol, y sus cambios se guardan.

## 5. Datos de clubes

### Resultado: limpio

El informe de carpetas huerfanas se regenera con `tools/report_orphan_team_folders.ps1`. Las cinco divisiones no presentan carpetas de clubes que falten en sus respectivos `teams.txt`.

## Verificacion ejecutada

```text
build.bat --verify
CTest: 1/1 passed
FootballManagerCLI --validate: 88 equipos, 2.151 jugadores, 0 errores, 0 advertencias
git diff --check: correcto
```

## Siguiente endurecimiento recomendado

- Helper unico para indices de jornada.
- Pruebas de carga con archivos truncados o manipulados.
- Smoke test del ejecutable empaquetado en Windows y del binario Linux.
