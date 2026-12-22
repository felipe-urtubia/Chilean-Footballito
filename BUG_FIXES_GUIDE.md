# Guia vigente de correcciones y validacion

Este documento sustituye los ejemplos antiguos que marcaban como faltantes soluciones ya integradas. Sirve como guia para mantener el proyecto sin reintroducir esos problemas.

## Patrones implementados

### Estado de carrera

- Inicializar punteros y contadores en `Career::Career()`.
- Usar `getMyTeamSafe()`, `getTeamAtIndexSafe()` y `getActiveTeamAt()` en servicios nuevos.
- Devolver un resultado controlado cuando no existe un club activo, en vez de dereferenciar un puntero nulo.

### Carga de datos

- Validar temporada, semana, fecha y cantidad de equipos antes de aceptar un guardado.
- Rechazar presupuestos, deudas, salarios y valores de mercado negativos.
- Pasar cada equipo importado por `finalizeLoadedTeam()` para completar puestos y plantilla.
- Mantener compatibilidad hacia atras usando campos opcionales y valores por defecto seguros.

### Calendario

- Comprobar `week >= 1 && week <= schedule.size()` antes de acceder a una jornada.
- Resolver equipos con `getActiveTeamAt()` en lugar de indexar `activeTeams` sin comprobar el indice.
- No convertir un indice negativo a `size_t` antes de validar su rango.

### Interfaz

- Mostrar un estado vacio cuando falta `myTeam`.
- Comprobar punteros de jugadores antes de construir fichas o filas.
- Mantener las alineaciones filtradas por lesion, suspension y disponibilidad.

## Procedimiento de verificacion

Desde la raiz del proyecto:

```powershell
.\build.bat --verify
```

El comando compila en Release, ejecuta CTest, valida los datos y deja un respaldo de la salida en `build-ci/backups/` (esa carpeta esta ignorada por Git).

Para una comprobacion especifica:

```powershell
ctest --test-dir build-ci -C Release --output-on-failure
.\build-ci\bin\FootballManagerCLI.exe --validate
git diff --check
```

## Criterio para abrir un nuevo bug

No documentar como bug una sospecha estatica sin reproduccion. Un nuevo informe debe incluir:

1. Pasos reproducibles.
2. Resultado esperado y resultado observado.
3. Archivo o modulo afectado.
4. Prueba automatizada o caso de validacion que lo demuestre.
5. Estado de la correccion y version en la que se verifico.
