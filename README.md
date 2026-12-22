# ⚽ Chilean Footballito

<p align="center">

### Simulador de gestión futbolística desarrollado en C++17

**Versión publicada: `v0.1.2.3-alpha` (prerelease)**

Motor de simulación propio • Arquitectura modular • IA táctica • Match Center interactivo • Modo Carrera

</p>

---

## 📖 Descripción

**Chilean Footballito** es un simulador de gestión futbolística desarrollado en **C++17** cuyo objetivo es recrear la experiencia de dirigir un club profesional mediante un motor de simulación propio, una arquitectura modular y distintos sistemas interconectados para gestionar los aspectos deportivos, económicos y estratégicos de una institución.

El proyecto integra:

- Modo Carrera.
- Simulación de partidos.
- Match Center interactivo.
- Mercado de fichajes.
- Desarrollo de jugadores.
- Finanzas y control salarial.
- Inteligencia artificial táctica.
- Persistencia de partidas.
- Interfaz gráfica Win32.
- Frontend CLI.
- Validación automática de datos.
- Suite de pruebas automatizadas.

La arquitectura continúa evolucionando para separar responsabilidades entre motor, simulación, servicios de carrera, IA, transferencias, finanzas, persistencia, validación e interfaz.

---

# 📦 Estado de release

La rama `main` contiene la versión publicada como prerelease:

## `v0.1.2.3-alpha`

GitHub Release: https://github.com/felipe-urtubia/Chilean-Footballito/releases/tag/v0.1.2.3-alpha

### Cambios principales de la release

- Editor táctico personalizable con formación, mentalidad, presión, ritmo, anchura, línea defensiva, marcaje e instrucciones.
- Selección manual de los 11 titulares.
- Asignación de cada titular a un puesto concreto de la formación.
- Selección y orden de siete suplentes.
- Jugadores fuera de convocatoria.
- Selector unificado `Destino` con puestos del XI, `SUPLENTE 1-7` y `FUERA`.
- Convocatoria automática y aplicación manual.
- Integración real de XI y banca con el Match Center.
- Persistencia de la alineación y suplentes mediante el sistema de guardado existente.
- Roles contractuales, reuniones, promesas y cláusulas con seguimiento por minutos reales.
- Calendario doméstico con liga, Copa Chile, Copa de la Liga y Supercopa.
- Descanso, carga de trabajo y rotación conectados con las fechas de los partidos.
- Tablero táctico con plan de partido, roles, duties, presión y campo visual.
- Validación de datos y flujo de compilación Linux documentados.

# 🚀 Estado actual del proyecto

Chilean Footballito se encuentra en desarrollo activo.

Actualmente dispone de:

- ✅ Motor de simulación minuto a minuto.
- ✅ Modo Carrera.
- ✅ Match Center interactivo.
- ✅ Decisiones tácticas en vivo.
- ✅ Sustituciones manuales.
- ✅ Sustituciones controladas por IA.
- ✅ Pausa y reanudación de partidos.
- ✅ Velocidades `1x`, `2x` y `4x`.
- ✅ IA táctica.
- ✅ Mercado de fichajes.
- ✅ Finanzas.
- ✅ Salary cap relativo a ingresos.
- ✅ Dashboard con KPIs.
- ✅ Desarrollo juvenil.
- ✅ Desarrollo de jugadores.
- ✅ Noticias y comunicaciones.
- ✅ Estadísticas de partido.
- ✅ xG.
- ✅ Momentum.
- ✅ Valoraciones dinámicas.
- ✅ Persistencia de carreras.
- ✅ Suite de validación.
- ✅ Pruebas automatizadas.
- ✅ Interfaz Win32.
- ✅ Frontend CLI.

La release `v0.1.2.3-alpha` fue verificada con:

- Build completo correcto.
- 100% de los tests configurados aprobados.
- 5 divisiones validadas.
- 88 equipos revisados.
- 2151 jugadores auditados.
- 0 errores.
- 0 advertencias.

---

# ⭐ Características principales

## 🏟️ Gestión del Club

### Dorsales, puestos y encargados

En **Plantilla → Ficha → Dorsal y perfil** puedes elegir un número libre del 1 al 99, indicar la nacionalidad, precisar el puesto dentro de la línea del jugador y marcar varias posiciones secundarias. En Cantera también puedes abrir la ficha. Al pulsar **Aplicar**, el cambio queda en la carrera activa. Guarda la partida para conservarlo.

El juego reserva los números disponibles en los datos de cada club y asigna los huecos restantes sin repetir dorsales. Ante una coincidencia de número en un traspaso, el recién llegado recibe otro libre. En la ficha aparece «País sin dato» si no se conoce la nacionalidad. El editor ofrece 18 países con bandera. También conserva otros nombres de países recibidos del importador.

La trayectoria registra los clubes de esta carrera, las cesiones y los regresos. En **Fichajes → Ficha → Trayectoria** puedes consultar el recorrido del jugador. Al abrir una partida antigua se completan los datos nuevos cuando coinciden el club, el nombre y la línea de juego con la base local. El historial anterior a esa partida queda sin fecha si se desconoce.

En **Tácticas → Encargados** puedes nombrar al capitán y elegir quién lanza penales, tiros libres y córneres. Los selectores indican liderazgo o habilidad a balón parado. Si el encargado sale del campo, otro jugador del once puede ejecutar el lanzamiento.

### Copas nacionales

Abre **Liga → Copas** o **Calendario → Copas**. En **Grupos y cruces** puedes consultar la programación, las tablas y los cruces que siguen en cada competencia. Los resultados ya disputados se conservan al guardar la partida. El panel indica la fecha, el rival de tu club y la sede.

- **Copa Chile.** Participan los 32 clubes de Primera y Primera B. Se distribuyen en ocho grupos regionales de cuatro. Cada equipo juega seis partidos, tres de local y tres de visita. Los dos primeros de cada grupo avanzan a octavos. Octavos, cuartos y semifinales se juegan en ida y vuelta. La final es a partido único en sede neutral y los empates de las llaves se resuelven por diferencia de goles y penales. El calendario conserva los miércoles disponibles y no agrega clubes de Segunda ni ANFA.
- **Copa de la Liga.** Los 16 clubes de Primera se reparten en cuatro grupos de cuatro. Cada equipo juega seis partidos, tres de ida y tres de vuelta. Los líderes disputan semifinales de ida y vuelta y una final a partido único. El campeón queda clasificado para la Supercopa siguiente. La pestaña **Copa de la Liga** muestra grupos, fechas, cruces y tablas con puntos, goles y disciplina.
- **Supercopa de Chile.** Se juega en enero con dos semifinales y una final, todo en sede neutral. La edición 2026 usa Sausalito los días 20, 21 y 25 a las 19:00. La edición 2027 usa Francisco Sánchez Rumoroso los días 19, 20 y 24 a las 19:00. Participan el primero y segundo de Primera, el campeón de Copa Chile y el campeón de Copa de la Liga. Si hay un cupo repetido, se utiliza el siguiente club elegible según la tabla. La pestaña **Supercopa** muestra los cruces y sus fechas.
- **Resultados y Palmarés.** Consulta los marcadores, incluidos los penales. Cuando tu club gana un título, aparece la entrega del trofeo. También puedes elegir un título en **Palmarés** y pulsar **Ver premiación**.

Las carreras anteriores en la primera semana, con la copa pendiente de estreno, pueden entrar en la Copa Chile al cargarlas. Si la copa ya comenzó, conserva su formato hasta el cambio de temporada.

### Descanso y rotaciones

En **Calendario → Próximos 5** aparecen los cruces de copa y de liga. Si faltan horas de descanso para alguno de los dos clubes, el partido de liga se mueve al primer día posible de esa jornada manteniendo su hora de inicio. En la columna **Estado** se indica «Reprogramado». El mínimo de 72 horas se mide de inicio a inicio y se aplica también al cambiar de semana. Un pase directo no obliga a mover el partido de liga.

El miércoles de copa se completa el sorteo pendiente. Pulsa **Jugar copa** para disputar el cruce sin avanzar de día. La recuperación física se distribuye entre los días que pasan y la IA prioriza a los jugadores más descansados en calendarios apretados. Los equipos dirigidos por personas conservan su alineación.

### Opciones del club

El Modo Carrera permite gestionar distintos aspectos deportivos e institucionales.

Entre ellos:

- Plantilla.
- Formación.
- Tácticas.
- Convocatorias.
- Desarrollo de jugadores.
- Desarrollo juvenil.
- Mercado de fichajes.
- Contratos.
- Presupuesto.
- Finanzas.
- Salary cap.
- Objetivos.
- Noticias.
- Comunicaciones del staff.
- Historial de temporada.
- Informes deportivos.
- Reputación del manager.
- Riesgo de despido.

El dashboard centraliza información relevante para la toma de decisiones semanales:

- Estado físico del plantel.
- Moral y tensión del vestuario.
- Flujo de caja.
- Deuda.
- Contratos próximos a vencer.
- Necesidades de plantilla.
- Rotación.
- Indicadores económicos.
- Señales visuales de prioridad.

---

# ⚽ Motor de Simulación

El motor de simulación ha sido desarrollado específicamente para este proyecto.

Entre los sistemas que intervienen se encuentran:

- Simulación minuto a minuto.
- Match Context.
- Fases de partido.
- Eventos dinámicos.
- Resolución de acciones.
- Estadísticas.
- xG.
- Fatiga.
- Moral.
- Lesiones.
- Tarjetas.
- Sustituciones.
- Cambios tácticos.
- Momentum.
- Valoraciones individuales.
- Timeline de partido.

## Flujo simplificado

```text
Minuto
  │
  ▼
Actualizar contexto
  │
  ▼
Evaluar fase del partido
  │
  ▼
Generar eventos
  │
  ▼
Resolver acciones
  │
  ▼
Actualizar estadísticas
  │
  ▼
Actualizar Momentum y valoraciones
  │
  ▼
Notificar Match Center
```

---

# 📺 Match Center interactivo

El Match Center permite seguir y gestionar el partido mientras la simulación está en curso.

No es únicamente una pantalla informativa: desde `v0.1.2.0-alpha` funciona también como interfaz de decisiones en vivo.

## Información mostrada

- Marcador.
- Cronómetro.
- Timeline.
- Eventos recientes.
- Estadísticas.
- Posesión.
- Momentum.
- Comentarios dinámicos.
- Valoraciones.
- Sustituciones.
- Cambios tácticos.

## Controles durante el partido

El jugador puede:

- Cambiar mentalidad.
- Cambiar instrucciones tácticas.
- Aplicar mentalidad e instrucción juntas.
- Realizar sustituciones manuales.
- Pausar el partido.
- Reanudar el partido.
- Cambiar la velocidad a `1x`, `2x` o `4x`.
- Confirmar cortes de decisión mediante `CONTINUAR`.

Las instrucciones incompatibles se muestran deshabilitadas.

Cuando un cambio de mentalidad invalida la instrucción activa, el sistema mantiene una alternativa coherente.

Los cortes de decisión permanecen detenidos hasta que el usuario confirma explícitamente la continuación del partido.

## Sustituciones manuales

El sistema de sustituciones permite:

- Seleccionar el jugador que sale.
- Seleccionar el jugador que entra.
- Revisar posición.
- Revisar estado físico.
- Revisar media.
- Respetar el máximo de sustituciones permitido.
- Mantener sincronizados XI y banca.
- Registrar el cambio como evento del partido.

Las sustituciones realizadas por la IA también se muestran dentro del Match Center.

---

# 🧠 Inteligencia Artificial

El proyecto incorpora distintos sistemas de IA especializados.

Actualmente incluye:

- IA táctica.
- IA para sustituciones.
- IA de gestión del partido.
- IA de planificación de plantilla.
- IA de fichajes.
- IA basada en Momentum.
- Evaluación de contexto deportivo.

Durante un partido, la IA puede considerar:

- Resultado.
- Minuto.
- Estado físico.
- Tarjetas.
- Diferencia de goles.
- Momentum.
- Cambios disponibles.
- Rendimiento del equipo.

Con esta información puede:

- Modificar presión.
- Cambiar ritmo.
- Cambiar mentalidad.
- Adaptar instrucciones.
- Realizar sustituciones.
- Ajustar el comportamiento táctico.

---

# 🏆 Modo Carrera

El Modo Carrera representa el núcleo de la experiencia de gestión.

Permite gestionar un club a largo plazo mediante sistemas deportivos, económicos y estratégicos.

## Flujo general

```text
Nueva semana
   │
   ▼
Calendario
   │
   ▼
Entrenamiento
   │
   ▼
Preparación
   │
   ▼
Partido / Simulación
   │
   ▼
Actualización del club
   │
   ▼
Finanzas
   │
   ▼
Noticias y comunicaciones
   │
   ▼
Mercado
   │
   ▼
Siguiente semana
```

---

# 🧩 CareerService y modularización

Una parte importante del desarrollo reciente se ha centrado en reducir la lógica concentrada en grandes flujos de carrera.

`CareerService` y servicios relacionados gestionan progresivamente responsabilidades como:

- Finanzas semanales.
- Contratos.
- Ofertas de transferencias.
- Actualizaciones físicas.
- Simulación de divisiones.
- Simulación de liga activa.
- Copa Chile y Supercopa de Chile.
- Comunicaciones del staff.
- Noticias de plantilla.
- Narrativas semanales.
- Eventos de carrera.
- Reputación del manager.
- Despido del manager.

El objetivo es que GUI y CLI consuman APIs estructuradas y que las reglas de negocio permanezcan en servicios testeables.

---

# 💰 Finanzas

La economía constituye uno de los pilares del Modo Carrera.

El sistema administra:

- Presupuesto.
- Salarios.
- Ingresos.
- Gastos.
- Balance.
- Flujo de caja.
- Deuda.
- Situación económica.

## Salary cap

El proyecto incorpora un límite salarial basado en los ingresos reales del club.

El sistema considera:

- Ingresos semanales.
- Masa salarial actual.
- Tope recomendado.
- Referencias por división.
- Porcentaje de utilización.
- Alertas de riesgo.

---

# 🔄 Mercado de Fichajes

El mercado permite:

- Comprar jugadores.
- Vender jugadores.
- Recibir ofertas.
- Realizar negociaciones.
- Evaluar valores.
- Gestionar salarios.
- Considerar roles prometidos.
- Evaluar necesidades de plantilla.
- Incorporar talentos.

La IA también utiliza lógica de evaluación para decidir objetivos y prioridades de mercado.

---

# 📈 Desarrollo de Jugadores

La evolución de un futbolista puede depender de:

- Edad.
- Potencial.
- Rendimiento.
- Minutos disputados.
- Entrenamiento.
- Estado físico.
- Moral.

El proyecto también incluye sistemas de desarrollo juvenil y generación de nuevos talentos.

---

# 🏗 Arquitectura del Proyecto

La base de código se organiza por dominios.

```text
Juego/
│
├── assets/
├── logos_equipo/         # escudos SVG de referencia
├── data/
├── docs/
│   ├── guides/
│   ├── archive/
│   └── PROJECT_LAYOUT.md
├── include/
├── mods/                 # overrides JSON locales opcionales
├── saves/
├── src/
├── tests/
├── tools/
│
├── CMakeLists.txt
├── CMakePresets.json
├── README.md
├── CHANGELOG.md
├── HISTORIAL_Y_PENDIENTES_FOOTBALLITO.md
└── INDEX.md
```

La descripción detallada de esta distribución está en
[`docs/PROJECT_LAYOUT.md`](docs/PROJECT_LAYOUT.md). Las salidas de compilación
(`out/`, `build-ci/`, ejecutables, logs y cachés) se mantienen fuera del control
de versiones.

## Principales módulos

```text
src/
├── ai/
├── career/
├── competition/
├── development/
├── engine/
├── finance/
├── gui/
├── io/
├── simulation/
├── transfers/
├── ui/
├── utils/
└── validators/
```

## Responsabilidades generales

### `engine/`

- Estado central.
- Controladores.
- Flujo principal.
- Runtime de carrera.
- Orquestación de alto nivel.

### `simulation/`

- Match Engine.
- Match Context.
- Eventos.
- Resolución.
- Estadísticas.
- Momentum.
- Valoraciones.
- Runtime de partido.

### `career/`

- CareerService.
- Temporadas.
- Semana de carrera.
- Liga y copa.
- Manager.
- Narrativas.
- Comunicaciones.
- Noticias.

### `ai/`

- Gestión del partido.
- Sustituciones.
- Adaptación táctica.
- Planificación de plantilla.
- Evaluación de fichajes.

### `finance/`

- Proyecciones.
- Flujo financiero.
- Masa salarial.
- Salary cap.

### `transfers/`

- Negociaciones.
- Valoraciones.
- Ofertas.
- Roles.
- Estrategia de mercado.

### `io/`

- Carga de datos.
- Guardado.
- Carga de partidas.
- Serialización.
- Manejo seguro de rutas.

### `gui/`

- Interfaz Win32.
- Dashboard.
- Match Center.
- Flujos visuales.

### `validators/`

- Integridad de datos.
- Calendarios.
- Guardados.
- Estructura de ligas.
- Auditorías.

---

# 🔄 Integración del Match Center

La integración del Match Center es bidireccional.

```text
Match Engine
    │
    ├──► Match Context
    ├──► Eventos
    ├──► Estadísticas
    ├──► Momentum
    ├──► Valoraciones
    ├──► IA táctica
    │
    ▼
Live Match Runtime
    ▲
    │
    └──── Win32 Match Center
```

El GUI observa el mismo runtime utilizado por el motor.

No existe una simulación paralela exclusiva de la interfaz.

El bridge interactivo permite enviar decisiones desde la GUI al partido en curso.

---

# 💻 Tecnologías utilizadas

| Tecnología | Uso |
|---|---|
| C++17 | Lenguaje principal |
| STL | Estructuras y utilidades |
| Win32 | Interfaz gráfica |
| CMake | Sistema de compilación |
| GCC / MinGW | Toolchain compatible |
| Ninja | Build system compatible |
| Git | Control de versiones |
| GitHub | Repositorio y releases |
| CTest | Ejecución de pruebas |

---

# Planteles de Chilean Footballito

El lanzador `actualizar_planteles.bat` busca una instalación de Python con `requests` y `beautifulsoup4`. Para usar Python directamente, instala las dependencias con `python -m pip install requests beautifulsoup4` y ejecuta `python scrape_transfermarkt.py` con las mismas opciones.

Las dependencias quedan declaradas en `requirements.txt`; puedes instalarlas con `python -m pip install -r requirements.txt`.

| Comando en PowerShell | Resultado |
| --- | --- |
| `.\actualizar_planteles.bat --check-local` | Revisa los clubes activos según los archivos `teams.txt` y las reglas del juego, sin descargar. |
| `.\actualizar_planteles.bat --contrastar` | Compara el plantel publicado por Cobreloa y las tablas de Tercera A y B de 2026. Solo genera informes. |
| `.\actualizar_planteles.bat --temporada 2026 --division "primera b" --equipo "CD Cobreloa"` | Prepara una comparación de un equipo. |
| `.\actualizar_planteles.bat --season 2026 --division "primera division" --write-json --write-txt` | Descarga esa división y añade los formatos opcionales al CSV. |
| `.\actualizar_planteles.bat --season 2026` | Solicita las cinco divisiones. Puede tardar porque algunas fuentes requieren consultar la ficha de cada jugador. |
| `.\actualizar_planteles.bat --from-dir .\Importacion --division "primera b" --season 2026` | Compara plantillas locales de `Importacion/primera b/<club>/players.csv` en lugar de consultar las webs. |
| `.\actualizar_planteles.bat --apply --season 2026` | Instala exclusivamente la última vista previa válida, tras comprobar sus archivos y la base de datos local. |

**Revisa antes de instalar.** La carpeta `LigaChilena` de la raíz guarda `informe.json`, `cambios.csv` y las plantillas propuestas. Para usar otra carpeta, indica el mismo `--outdir` al preparar y aplicar. Las altas y bajas son diferencias entre plantillas. No certifican un traspaso. Las bajas de jugadores generados se distinguen en el informe. El CSV conserva las siete columnas compatibles con el juego y añade `nationality` y `player_id`. Los datos desconocidos se muestran como `N/A`.

La temporada predeterminada es 2026. El lector contrasta el año visible con el selector de Transfermarkt. Para Tercera A y B se pueden indicar páginas de temporada mediante `--tercera-a-url` y `--tercera-b-url`. Si una página falla o una plantilla incumple la validación, la ejecución termina con error y bloquea la instalación de ese lote. Las descargas parciales quedan en `incompletas`. Para corregirlas, prepara una carpeta de importación aparte y vuelve a comparar con `--from-dir`. Indica el año que corresponde a tus CSV locales.

Al instalar se actualizan los archivos de `data/LigaChilena` y se respaldan los anteriores en `data/LigaChilena_respaldos/<fecha-hora>`. Las divisiones completas pueden cambiar el listado de clubes. La actualización de un solo equipo respeta el listado vigente. Los archivos de partidas guardadas quedan fuera de la operación. Las nacionalidades y los dorsales exportados son datos de la plantilla y su visualización depende del lector del juego.

**Contraste de 2026.** La opción `--contrastar` consulta la [lista oficial de Cobreloa](https://cobreloa.cl/list/plantel-2026/) y las tablas de [Tercera A](https://3division.cl/joomsport_season/tercera-a-2026/), [Tercera B Norte](https://3division.cl/joomsport_season/tercera-b-norte-2026/) y [Tercera B Sur](https://3division.cl/joomsport_season/tercera-b-sur-2026/). En `LigaChilena/contraste-2026`, revisa primero `estado.txt` para saber qué informes se actualizaron. `Cobreloa.csv` muestra coincidencias por nombre y casos que requieren revisión. `Terceras.csv` contrasta los clubes y las zonas. Los recuentos de jugadores en este último archivo proceden de la base local. Los informes se mantienen separados de las vistas previas instalables.

Para ejecutar las pruebas locales del importador con las dependencias instaladas, usa `python -B -m unittest discover -s tests -p test_scrape_transfermarkt.py`.

---

# 🔨 Compilación del Proyecto

Chilean Footballito utiliza **CMake**.

## Requisitos

- CMake 3.16 o superior.
- Compilador compatible con C++17.
- Git.
- En Windows, un toolchain GCC/MinGW o MSYS2 compatible.

El repositorio incluye:

- `CMakeLists.txt`
- `CMakePresets.json`
- `build.bat`

---

# 📥 Obtener el Proyecto

```bash
git clone https://github.com/felipe-urtubia/Juego.git
cd Juego
```

---

# ⚙️ Configuración

Puede utilizarse el preset incluido en el repositorio:

```bash
cmake --preset Juego-UCRT64-Ninja
```

También puede mantenerse un árbol independiente para desarrollo o CI.

---

# 🏗️ Compilación

En Windows, ejecuta `build.bat` desde el Explorador para compilar y abrir **Chilean Footballito**. El archivo usa `tools/build.ps1` con Windows PowerShell 5.1. Cierra el juego después de guardar si quieres reemplazar un ejecutable que está en uso.

| Comando en PowerShell | Resultado |
| --- | --- |
| `.\build.bat` o `.\build.bat --gui` | Compila el juego y lo abre. |
| `.\build.bat --cli` | Compila y ejecuta la consola. |
| `.\build.bat --tests` | Compila y ejecuta la suite de pruebas. |
| `.\build.bat --validate` | Compila la consola y valida el proyecto y las plantillas. |
| `.\build.bat --all` | Compila los tres ejecutables, pasa las pruebas y abre el juego. |
| `.\build.bat --verify` | Compila los tres, ejecuta las pruebas y valida los datos sin abrir el juego. |
| `.\build.bat --gui --run-tests` | Incluye las pruebas antes de abrir el juego. |
| `.\build.bat --all --no-run` | Solo compila e instala. Omite las pruebas, la validación y la apertura. |

El script reutiliza el generador Ninja o MinGW Makefiles configurado en `build-ci`. Si la carpeta es nueva, prefiere Ninja. Compila en paralelo con hasta cinco trabajos por defecto. Para cambiar ese número puedes ajustar `CMAKE_BUILD_PARALLEL_LEVEL`. Los resultados de CMake se crean en `build-ci/bin`.

Solo se instalan los ejecutables solicitados después de superar las comprobaciones elegidas. Las versiones anteriores de la raíz se guardan en `build-ci/backups/<fecha-hora>` cuando cambian. Un error interrumpe el proceso y devuelve un código distinto de cero. Si necesitas restaurar una versión, cierra el juego y copia el ejecutable respaldado a la raíz.

Si faltan CMake o los generadores para un árbol nuevo, el script usa directamente MinGW con `g++` y, para la interfaz, `windres`. Esta compilación se guarda aparte en `build-ci/fallback/bin`. Puedes forzarla con `FM_FORCE_FALLBACK=1`. La variable `FM_SKIP_RUN=1` equivale a `--no-run`.

El script configura `FM_COPY_TO_ROOT=OFF` en ese árbol para controlar la instalación. Al usar CMake manualmente en el mismo árbol, encontrarás los ejecutables en `build-ci/bin`. Para recuperar la copia automática de CMake, vuelve a configurar con `-DFM_COPY_TO_ROOT=ON`.

Con `build-ci` previamente configurado:

```powershell
cmake --build .\build-ci
```

## Linux y otros sistemas POSIX

La compilación Linux usa la misma lógica del juego y genera dos ejecutables de consola: `FootballManager` y `FootballManagerCLI`. La interfaz gráfica Win32 solo se incluye en Windows; en Linux el menú completo, las carreras, la simulación y la validación se ejecutan desde la terminal.

Requisitos: CMake 3.16 o superior, un compilador C++17 (por ejemplo `g++`) y `bash`.

```bash
bash tools/build-linux.sh
```

El script configura `build-linux`, compila los tres objetivos, ejecuta CTest y valida los datos. Para compilar manualmente:

```bash
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DFM_COPY_TO_ROOT=OFF
cmake --build build-linux --parallel
./build-linux/bin/FootballManager
./build-linux/bin/FootballManagerCLI --validate
```

Ejecuta los binarios desde la carpeta del proyecto o conserva la estructura `data/`, porque el juego detecta esa carpeta para cargar ligas, plantillas y partidas.

Targets principales:

- `FootballManager`
- `FootballManagerCLI`
- `FootballManagerTests`

---

# 🧪 Sistema de Pruebas

Para comprobar en Windows que `build.bat` respeta los errores y los respaldos, ejecuta la prueba aislada con MinGW instalado. Crea un proyecto de ejemplo en la carpeta temporal. Algunos fallos son intencionales y la prueba comprueba sus códigos de salida.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\tests\build_windows.ps1
```

Para ejecutar la suite:

```powershell
ctest --test-dir .\build-ci --output-on-failure
```

En `v0.1.2.0-alpha`:

- **100% de los tests configurados aprobaron.**

## Áreas cubiertas

- Motor de simulación.
- Match Center.
- Decisiones combinadas de mentalidad e instrucción.
- Sustituciones manuales.
- Sustituciones de IA.
- Runtime interactivo.
- IA táctica.
- Validadores.
- Persistencia.
- Calendario.
- Economía.
- Desarrollo.
- Momentum.
- Valoraciones.
- Servicios de carrera.

---

# ✅ Validación de datos

La CLI incluye un modo de auditoría general:

```powershell
.\build-ci\bin\FootballManagerCLI.exe --validate
```

Resultado verificado para la release `v0.1.2.3-alpha`:

```text
Divisiones: 5
Equipos revisados: 88
Jugadores auditados: 2151
Errores: 0
Advertencias: 0
Resultado: sin fallas
```

---

# 📦 Paquete de Release

La release para Windows contiene únicamente lo necesario para jugar.

Archivo distribuible: `Chilean-Footballito-v0.1.2.3-alpha.zip`

Para generar un paquete limpio con la versión central y sin partidas personales:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\create_release_package.ps1
```

Estructura:

```text
Chilean-Footballito-v0.1.2.3-alpha/
├── assets/
├── data/
├── saves/
├── FootballManager.exe
└── LEEME.txt
```

No se incluyen:

- Tests.
- Ejecutable CLI.
- Código fuente compilado auxiliar.
- Guardados personales.
- Archivos de desarrollo.

### Paquete Linux

La compilación de Linux se ejecuta con:

```bash
bash tools/build-linux.sh
```

Para compilar, ejecutar las pruebas, validar los datos y crear el paquete Linux
en un solo paso:

```bash
bash tools/build-linux.sh --package
```

Para crear un paquete portable validado:

```bash
bash tools/create_linux_release_package.sh
```

La guía completa está en [`docs/guides/BUILD_LINUX.md`](docs/guides/BUILD_LINUX.md).
El workflow de GitHub también comprueba la sintaxis de los scripts Bash antes de compilar.

---

# 🧭 Filosofía de Desarrollo

Cada feature debe seguir, idealmente, este flujo:

```text
Implementar
    │
    ▼
Compilar
    │
    ▼
Ejecutar pruebas
    │
    ▼
Validar
    │
    ▼
Corregir
    │
    ▼
Actualizar documentación
    │
    ▼
Commit
    │
    ▼
Integrar
```

Principios:

- Separar responsabilidades.
- Evitar lógica de negocio en GUI.
- Reducir duplicación.
- Mantener módulos testeables.
- Validar accesos e índices.
- Preferir APIs estructuradas.
- Documentar cambios relevantes.
- Verificar antes de publicar.

---

# 🗺️ Roadmap

El desarrollo posterior a `v0.1.2.0-alpha` parte de una base donde el Match Center interactivo, salary cap, KPIs y una parte importante de la modularización de carrera ya están implementados.

## Motor de Simulación

- Repeticiones y highlights.
- Clima dinámico.
- Árbitros.
- VAR.
- Eventos especiales.
- Fases y transiciones más profundas.
- Mayor balance estadístico.

## Match Center

- Más visualizaciones en vivo.
- Comparativas entre jugadores.
- Mayor feedback táctico.
- Mejoras del timeline.
- Accesibilidad y escalado.
- Más cobertura automática.
- Posible mini-juego de penales en el futuro.

## Inteligencia Artificial

- Entrenadores con personalidad más marcada.
- Adaptación táctica avanzada.
- Mejor rotación CPU.
- Estrategias según competición.
- Mejor planificación a largo plazo.

## Modo Carrera

- Conferencias de prensa.
- Patrocinadores.
- Relaciones con la directiva.
- Historial ampliado de entrenadores.
- Academia juvenil más profunda.
- Mayor separación de servicios semanales.

## Transferencias y Economía

- Negociaciones más profundas.
- Consecuencias de promesas.
- Mejor valoración de necesidades.
- Más herramientas de planificación financiera.

## Calidad

- Mantener CTest como requisito de release.
- Mantener `FootballManagerCLI --validate` como gate.
- Añadir simulaciones largas de balance.
- Añadir smoke tests del paquete final.
- Mantener README, CHANGELOG, HISTORIAL_Y_PENDIENTES_FOOTBALLITO, INDEX y arquitectura sincronizados.

---

# 📚 Documentación

La documentación principal se organiza de la siguiente forma:

- `README.md` — descripción general y estado actual.
- `CHANGELOG.md` — cambios por versión.
- `HISTORIAL_Y_PENDIENTES_FOOTBALLITO.md` — historial de desarrollo y verificaciones.
- `INDEX.md` — índice general.
- `docs/ARCHITECTURE.md` — arquitectura actual.
- `docs/PROJECT_LAYOUT.md` — mapa de carpetas y artefactos locales.
- `docs/guides/INSTALL_MINGW.md` — guía de instalación y compilación con MinGW.
- `docs/ROADMAP.md` — prioridades futuras.
- `CODEBASE_ANALYSIS.md` — análisis técnico.
- `docs/superpowers/specs/` — diseños.
- `docs/superpowers/plans/` — planes de implementación.

Los siguientes archivos corresponden a auditorías históricas:

- `BUG_SUMMARY.md`
- `BUG_ANALYSIS_DETAILED.md`
- `BUG_FIXES_GUIDE.md`

Sus números de línea y estados no deben considerarse vigentes automáticamente sin volver a comprobar el código actual.

---

# 🤝 Contribuciones

Antes de integrar cambios se recomienda:

1. Compilar el proyecto.
2. Ejecutar todas las pruebas.
3. Ejecutar la validación cuando corresponda.
4. Mantener la arquitectura modular.
5. Añadir pruebas para nuevas funcionalidades.
6. Actualizar la documentación.
7. Revisar `git diff --check`.
8. Integrar únicamente después de verificar.

---

# 📝 Convenciones de commits

Ejemplos:

```text
feat(match): agregar nueva interacción
feat(ai): mejorar adaptación táctica
fix(simulation): corregir cálculo de estadísticas
refactor(career): extraer lógica a servicio
docs(readme): actualizar documentación
release: preparar nueva versión
```

---

# 📄 Licencia

La licencia del proyecto deberá definirse o actualizarse conforme evolucione el desarrollo.

Hasta entonces, consulta el repositorio para conocer las condiciones de uso y distribución.

---

# 🙌 Proyecto

Chilean Footballito es un proyecto en evolución continua.

Cada nueva versión busca mejorar:

- Realismo.
- Profundidad.
- Estabilidad.
- Mantenibilidad.
- Modularidad.
- Calidad de la interfaz.
- Capacidad de expansión futura.
