#include "simulation/match_center.h"
#include "simulation/match_center_renderer.h"
#include "simulation/match_center_state.h"
#include "../src/gui/footballito_match_playback_1454q14d4.h"
#include "../src/gui/footballito_match_presentation_1454q14e.h"
#include "../src/gui/footballito_match_sequence_1454q14d.h"

#include <array>
#include <cmath>
#include <vector>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace match_center_tests {

namespace {

int testsPassed = 0;
int testsFailed = 0;

void assertTest(bool condition, const std::string& name) {
    if (condition) {
        std::cout << "[PASS] " << name << "\n";
        testsPassed++;
    } else {
        std::cout << "[FAIL] " << name << "\n";
        testsFailed++;
    }
}


void testInitialState() {

    match_center::LiveState state;

    assertTest(
        state.minute == 0,
        "Match Center inicia minuto 0"
    );

    assertTest(
        state.homeGoals == 0 &&
        state.awayGoals == 0,
        "Match Center inicia sin goles"
    );
}


void testEventTextFormatting() {

    MatchEvent described;
    described.minute = 12;
    described.teamName = "Local";
    described.description = "Remate peligroso";

    MatchEvent playerOnly;
    playerOnly.minute = 34;
    playerOnly.playerName = "Jugador Prueba";

    MatchEvent typeOnly;
    typeOnly.minute = 56;
    typeOnly.type = MatchEventType::Corner;

    assertTest(
        match_center::eventText(described) == "12' [Local] Remate peligroso",
        "eventText usa minuto, equipo y descripcion"
    );

    assertTest(
        match_center::eventText(playerOnly) == "34' Jugador Prueba",
        "eventText usa jugador cuando no hay descripcion"
    );

    assertTest(
        match_center::eventText(typeOnly).find("56' ") == 0 &&
        match_center::eventText(typeOnly).size() > 4,
        "eventText usa etiqueta del tipo como respaldo"
    );
}

void testApplyGoalEvent() {

    MatchEvent event;

    event.minute = 45;
    event.teamName = "Local";
    event.description = "Gol de prueba";

    event.impact.homeGoalsDelta = 1;

    match_center::LiveState state;

    match_center::applyEventImpact(
        state,
        event
    );

    assertTest(
        state.minute == 45,
        "Evento actualiza minuto"
    );

    assertTest(
        state.homeGoals == 1,
        "Evento agrega gol"
    );
}


void testStatisticsImpact() {

    MatchEvent event;

    event.minute = 30;

    event.impact.homeShotsDelta = 4;
    event.impact.homeShotsOnTargetDelta = 2;
    event.impact.homeCornersDelta = 3;
    event.impact.homeDangerousAttacksDelta = 2;
    event.impact.homeExpectedGoalsDelta = 0.65;


    match_center::LiveState state;


    match_center::applyEventImpact(
        state,
        event
    );


    assertTest(
        state.homeShots == 4,
        "Actualiza tiros"
    );

    assertTest(
        state.homeShotsOnTarget == 2,
        "Actualiza tiros al arco"
    );

    assertTest(
        state.homeCorners == 3,
        "Actualiza corners"
    );

    assertTest(
        state.homeDangerousAttacks == 2,
        "Actualiza ataques peligrosos"
    );

    assertTest(
        std::abs(state.homeExpectedGoals - 0.65) < 0.001,
        "Actualiza xG"
    );
}


void testLivePossessionByPhases() {

    MatchResult result;

    MatchPhaseReport firstPhase;
    firstPhase.minuteStart = 1;
    firstPhase.minuteEnd = 15;
    firstPhase.homePossessionShare = 60;

    MatchPhaseReport secondPhase;
    secondPhase.minuteStart = 16;
    secondPhase.minuteEnd = 30;
    secondPhase.homePossessionShare = 40;

    result.timeline.phases = {
        firstPhase,
        secondPhase
    };

    match_center::LiveState state;

    match_center::updateLivePossession(
        state,
        result,
        0
    );

    assertTest(
        state.homePossession == 50 &&
        state.awayPossession == 50,
        "Posesion en vivo inicia neutral"
    );

    match_center::updateLivePossession(
        state,
        result,
        20
    );

    assertTest(
        state.homePossession == 55 &&
        state.awayPossession == 45,
        "Posesion en vivo pondera fases hasta el minuto visible"
    );
}

void testHeatMapCounting() {

    Team home;
    Team away;
    home.name = "Local";
    away.name = "Visita";

    match_center::LiveState state;

    MatchEvent homeProgression;
    homeProgression.teamName = home.name;
    homeProgression.type = MatchEventType::Progression;
    homeProgression.zone = MatchFieldZone::MiddleCenter;
    match_center::updateHeatMap(state, homeProgression, home, away);

    MatchEvent awayBuildUp;
    awayBuildUp.teamName = away.name;
    awayBuildUp.type = MatchEventType::AttackBuildUp;
    awayBuildUp.zone = MatchFieldZone::FinalRight;
    match_center::updateHeatMap(state, awayBuildUp, home, away);

    MatchEvent goal;
    goal.teamName = home.name;
    goal.type = MatchEventType::Goal;
    goal.zone = MatchFieldZone::MiddleCenter;
    match_center::updateHeatMap(state, goal, home, away);

    assertTest(
        state.homeHeatMap[4] == 1,
        "Mapa de calor cuenta progresion local una vez"
    );

    assertTest(
        state.awayHeatMap[8] == 1,
        "Mapa de calor cuenta ataque visitante en zona final derecha"
    );
}


void testLiveMomentumAndLabels() {

    Team home;
    Team away;
    home.name = "Local";
    away.name = "Visita";

    match_center::LiveState state;

    MatchEvent homeGoal;
    homeGoal.teamName = home.name;
    homeGoal.type = MatchEventType::Goal;

    match_center::updateLiveMomentum(
        state,
        homeGoal,
        home,
        away
    );

    assertTest(
        state.momentumScore > 0,
        "Gol local genera momentum favorable al local"
    );

    match_center::LiveState disciplinaryState;

    MatchEvent homeRedCard;
    homeRedCard.teamName = home.name;
    homeRedCard.type = MatchEventType::RedCard;

    match_center::updateLiveMomentum(
        disciplinaryState,
        homeRedCard,
        home,
        away
    );

    assertTest(
        disciplinaryState.momentumScore < 0,
        "Tarjeta roja local favorece momentum visitante"
    );

    assertTest(
        match_center::momentumLabel(70) == "Dominio total del local" &&
        match_center::momentumLabel(35) == "El local controla el partido" &&
        match_center::momentumLabel(15) == "Ligera iniciativa local" &&
        match_center::momentumLabel(0) == "Partido equilibrado" &&
        match_center::momentumLabel(-15) == "Ligera iniciativa visitante" &&
        match_center::momentumLabel(-35) == "El visitante controla el partido" &&
        match_center::momentumLabel(-70) == "Dominio total del visitante",
        "Etiquetas de momentum cubren todos los rangos"
    );
}


void testLiveManagementEvents() {

    Team home;
    Team away;
    home.name = "Local";
    away.name = "Visita";

    match_center::LiveState state;

    MatchEvent homeSub;
    homeSub.teamName = home.name;
    homeSub.type = MatchEventType::Substitution;

    MatchEvent awayTactical;
    awayTactical.teamName = away.name;
    awayTactical.type = MatchEventType::TacticalChange;

    MatchEvent unknownSub;
    unknownSub.teamName = "Otro";
    unknownSub.type = MatchEventType::Substitution;

    match_center::applyLiveManagementEvent(
        state,
        homeSub,
        home,
        away
    );

    match_center::applyLiveManagementEvent(
        state,
        awayTactical,
        home,
        away
    );

    match_center::applyLiveManagementEvent(
        state,
        unknownSub,
        home,
        away
    );

    assertTest(
        state.homeSubstitutions == 1 &&
        state.awaySubstitutions == 0,
        "Gestion en vivo cuenta sustitucion del equipo correcto"
    );

    assertTest(
        state.homeTacticalChanges == 0 &&
        state.awayTacticalChanges == 1,
        "Gestion en vivo cuenta cambio tactico del equipo correcto"
    );
}

void testMatchCenterRendererOutput() {

    Team home;
    Team away;
    home.name = "Local";
    away.name = "Visita";

    MatchResult result;
    result.weather = "Despejado";

    match_center::LiveState state;
    state.minute = 37;
    state.homeGoals = 2;
    state.awayGoals = 1;
    state.homePossession = 58;
    state.awayPossession = 42;
    state.momentumScore = 35;
    state.homeShots = 8;
    state.awayShots = 5;
    state.homeShotsOnTarget = 4;
    state.awayShotsOnTarget = 2;
    state.homeCorners = 3;
    state.awayCorners = 1;
    state.homeExpectedGoals = 1.35;
    state.awayExpectedGoals = 0.72;
    state.homeHeatMap[4] = 3;
    state.awayHeatMap[8] = 2;
    state.lastEvent = "37' [Local] Remate peligroso";

    std::ostringstream output;
    std::streambuf* oldOutput = std::cout.rdbuf(output.rdbuf());

    match_center::drawMatchCenter(
        home,
        away,
        result,
        state,
        false
    );

    std::cout.rdbuf(oldOutput);

    const std::string text = output.str();

    assertTest(
        text.find("MATCH CENTER") != std::string::npos &&
        text.find("Local 2 - 1 Visita") != std::string::npos &&
        text.find("MINUTO 37") != std::string::npos,
        "Renderer muestra cabecera, marcador y minuto"
    );

    assertTest(
        text.find("Posesion en vivo") != std::string::npos &&
        text.find("El local controla el partido") != std::string::npos &&
        text.find("Mapa de calor por zonas") != std::string::npos,
        "Renderer muestra posesion, momentum y mapa de calor"
    );

    assertTest(
        text.find("Estadisticas") != std::string::npos &&
        text.find("xG") != std::string::npos &&
        text.find("Remate peligroso") != std::string::npos,
        "Renderer muestra estadisticas y ultimo evento"
    );
}

// Pruebas del controlador Win32 visual puro. No acceden a GUI ni al motor.
struct VisualActionQ14F27 { int minute; int type; int zone; bool away; };

void testAdaptiveVisualPlaybackQ14F27() {
    namespace pb = footballito_match_playback_1454q14d4;
    namespace seq = footballito_match_sequence_1454q14d;
    const std::vector<VisualActionQ14F27> events = {{1,3,5,false}};
    pb::Controller running;
    std::array<bool,4> phases = {{false,false,false,false}};
    int prevElapsed = -1;
    int prevPhase = -1;
    int finishFrame = -1;
    bool monotonic = true;
    bool noSkippedPhase = true;
    bool started = false;
    for (int frame = 0; frame < 80; ++frame) {
        const int minute = frame < 8 ? 1 : (frame < 12 ? 2 : (frame < 18 ? 3 : 4));
        const auto out = pb::update(running, events, minute, frame,
                                    "Local", "Visita", false, 1);
        if (out.active && out.clip.minute == 1) {
            started = true;
            const auto scene = seq::build(out.clip.type, out.clip.zone,
                                          out.clip.away, false, out.elapsed);
            if (!scene.active || out.elapsed < prevElapsed || scene.phase < prevPhase)
                monotonic = false;
            if (prevPhase >= 0 && scene.phase > prevPhase + 1)
                noSkippedPhase = false;
            if (scene.active) phases[static_cast<std::size_t>(scene.phase)] = true;
            prevElapsed = out.elapsed;
            prevPhase = scene.phase;
        } else if (started && finishFrame < 0) {
            finishFrame = frame;
        }
    }
    bool allPhases = true;
    for (bool seen : phases) allPhases = allPhases && seen;
    assertTest(allPhases, "Q14F27 2D conserva cuatro fases con atraso creciente");
    assertTest(monotonic && noSkippedPhase,
               "Q14F27 2D no retrocede ni salta fases al acelerar");
    assertTest(finishFrame > 0 && finishFrame < 48,
               "Q14F27 2D acelera clip EN CURSO antes del limite fijo de 48");

    bool speedsKeepStages = true;
    for (int speed : {1,2,4}) {
        pb::Controller speedState;
        std::array<bool,4> seen = {{false,false,false,false}};
        int animationFrame = 0;
        int lastPhase = -1;
        for (int tick = 0; tick < 35; ++tick) {
            const auto out = pb::update(speedState, events, tick < 4 ? 1 : 2,
                                        animationFrame, "Local", "Visita", false, speed);
            if (out.active && out.clip.minute == 1) {
                const auto scene = seq::build(out.clip.type, out.clip.zone,
                                              out.clip.away, false, out.elapsed);
                if (!scene.active || (lastPhase >= 0 && scene.phase > lastPhase + 1))
                    speedsKeepStages = false;
                if (scene.active) seen[static_cast<std::size_t>(scene.phase)] = true;
                lastPhase = scene.phase;
            }
            animationFrame += speed;
        }
        for (bool value : seen) speedsKeepStages = speedsKeepStages && value;
    }
    assertTest(speedsKeepStages, "Q14F27 2D cuatro fases observadas a 1x 2x 4x");

    pb::Controller dedup;
    bool wasActive = false;
    int starts = 0;
    for (int frame = 0; frame < 100; ++frame) {
        const auto out = pb::update(dedup, events, 1, frame,
                                    "Local", "Visita", false, 1);
        if (out.active && !wasActive) ++starts;
        wasActive = out.active;
    }
    assertTest(starts == 1, "Q14F27 2D no repite eventos del snapshot");

    pb::Controller pause;
    const auto first = pb::update(pause, events, 1, 0,
                                  "Local", "Visita", false, 1);
    const auto frozen = pb::update(pause, events, 1, 0,
                                   "Local", "Visita", false, 1);
    assertTest(first.active && frozen.active && first.elapsed == frozen.elapsed,
               "Q14F27 2D progreso congelado cuando animationFrame no avanza");

    pb::Controller half;
    const std::vector<VisualActionQ14F27> halfEvents = {
        {45,7,5,false}, {46,1,5,false}
    };
    const auto beforeHalf = pb::update(half, halfEvents, 45, 0,
                                       "Local", "Visita", false, 1);
    const auto inHalf = pb::update(half, halfEvents, 45, 1,
                                   "Local", "Visita", true, 1);
    const auto afterHalf = pb::update(half, halfEvents, 46, 2,
                                      "Local", "Visita", false, 1);
    assertTest(beforeHalf.active && !inHalf.active && afterHalf.active &&
                   afterHalf.clip.minute == 46,
               "Q14F27 2D limpia vestuarios y reanuda sin repetir primer tiempo");
}

// FOOTBALLITO_PREVENTIVE_TESTS_1454Q14F36
void testPreventiveVisualPlaybackQ14F36() {
    namespace pb = footballito_match_playback_1454q14d4;
    namespace seq = footballito_match_sequence_1454q14d;
    const std::vector<VisualActionQ14F27> one = {{1,1,5,false}};
    pb::Controller normal;
    const auto first = pb::update(normal, one, 1, 0, "Local", "Visita", false, 1);
    assertTest(first.active && normal.activeLength <= 28 && normal.activeLength >= 12,
               "Q14F36 2D anticipa el reloj sin atraso a 1x");
    bool completedBeforeNextMinute = false;
    for (int frame = 1; frame <= 33; ++frame) {
        const auto out = pb::update(normal, one, frame < 33 ? 1 : 2, frame,
                                    "Local", "Visita", false, 1);
        if (frame < 33 && !out.active) completedBeforeNextMinute = true;
    }
    assertTest(completedBeforeNextMinute,
               "Q14F36 2D clip normal termina antes del siguiente minuto estandar");

    const std::vector<VisualActionQ14F27> burst = {
        {1,1,1,false}, {1,1,2,false}, {1,1,3,false}, {1,1,4,false},
        {1,1,5,false}, {1,1,6,false}, {1,1,7,false}, {1,1,8,false}
    };
    pb::Controller dense;
    std::array<std::array<bool,4>,8> stages{};
    std::vector<int> startOrder;
    int previousZone = -1;
    bool monotonic = true;
    int priorElapsed = -1;
    bool shortOnPressure = false;
    for (int frame = 0; frame < 160; ++frame) {
        const auto out = pb::update(dense, burst, 1, frame, "Local", "Visita", false, 1);
        if (!out.active) continue;
        const int zone = out.clip.zone;
        if (zone < 1 || zone > 8) { monotonic = false; continue; }
        if (zone != previousZone) {
            startOrder.push_back(zone);
            previousZone = zone;
            priorElapsed = -1;
        }
        const auto scene = seq::build(out.clip.type, out.clip.zone,
                                      out.clip.away, false, out.elapsed);
        if (!scene.active || out.elapsed < priorElapsed || scene.phase < 0 || scene.phase > 3)
            monotonic = false;
        if (scene.active && scene.phase >= 0 && scene.phase < 4)
            stages[static_cast<std::size_t>(zone-1)][static_cast<std::size_t>(scene.phase)] = true;
        priorElapsed = out.elapsed;
        if (frame == 0 && dense.activeLength <= 12) shortOnPressure = true;
    }
    bool allStages = true;
    for (const auto& eventStages : stages)
        for (bool presented : eventStages) allStages = allStages && presented;
    assertTest(shortOnPressure && allStages && monotonic,
               "Q14F36 2D cola densa conserva cuatro fases por incidencia");
    bool sortedOnce = startOrder.size() == 8;
    for (std::size_t i = 0; i < startOrder.size(); ++i)
        sortedOnce = sortedOnce && startOrder[i] == static_cast<int>(i + 1);
    assertTest(sortedOnce,
               "Q14F36 2D cola densa conserva orden y no repite incidencias");

    pb::Controller growing;
    pb::update(growing, one, 1, 0, "Local", "Visita", false, 1);
    int prior = 0;
    for (int frame = 1; frame <= 4; ++frame) {
        prior = pb::update(growing, one, 1, frame,
                           "Local", "Visita", false, 1).elapsed;
    }
    const std::vector<VisualActionQ14F27> grown = {
        {1,1,5,false}, {1,1,1,false}, {1,1,2,false},
        {1,1,3,false}, {1,1,4,false}
    };
    const auto accelerated = pb::update(growing, grown, 1, 5,
                                        "Local", "Visita", false, 1);
    assertTest(accelerated.active && accelerated.elapsed > prior &&
                   growing.activeLength <= 16,
               "Q14F36 2D acelera escena activa al aumentar la cola");
}

void testMatchPlaybackTiming() {
    namespace pb = footballito_match_playback_1454q14d4;
    std::vector<pb::Clip> events;
    for (int m = 1; m <= 40; ++m) {
        // Tres jugadas en un minuto, dos en el siguiente y un minuto sin eventos.
        const int counts[] = {1, 3, 2, 1, 0};
        for (int n = 0; n < counts[m % 5]; ++n) {
            events.push_back({m, n == 1 ? 3 : 1, n + 1, false});
        }
    }
    for (int ms : {1000, 3300, 5000}) {
        for (int speed : {1, 2, 4}) {
            pb::Controller controller;
            std::size_t completed = 0;
            int phases = 0;
            int lag = 0;
            bool ordered = true;
            const int tick = pb::frameIntervalMs(ms);
            for (int frame = 0; frame * tick < 45 * ms; frame += speed) {
                const int minute = frame * tick / ms + 1;
                const auto scene = pb::update(controller, events, minute, frame, "A", "B", false, speed);
                if (!scene.active) continue;
                lag = std::max(lag, minute - scene.clip.minute);
                if (completed >= events.size() || scene.clip.minute > minute ||
                    scene.clip.minute != events[completed].minute || scene.clip.zone != events[completed].zone) {
                    ordered = false;
                    break;
                }
                phases |= 1 << (scene.elapsed / 12);
                if (scene.elapsed == pb::kFramesPerSequence - 1) {
                    ordered = ordered && phases == 15;
                    ++completed;
                    phases = 0;
                }
            }
            assertTest(ordered && completed == events.size() && lag <= 1,
                       "2D conserva el orden, las cuatro fases y el ritmo con " +
                           std::to_string(ms) + " ms a " + std::to_string(speed) + "x");
        }
    }
}

void testMatchScoreAfterScene() {
    namespace display = footballito_match_presentation_1454q14e;
    struct View {
        std::string homeTeam = "A", awayTeam = "B", phase, detail;
        std::vector<std::string> events;
        int minute = 0, simulationClockMinute = 0;
        bool playbackHoldingResult = false;
    };
    display::Cache cache;
    auto show = [&](int minute, int clip, int frame, const std::string& result) {
        View v;
        v.minute = minute;
        v.phase = result;
        v.detail = result;
        v.events = {result};
        display::present(cache, v, clip != 0, clip, minute, frame);
        return v;
    };
    show(7, 0, 0, "0-0");
    const auto goal = show(8, 8, 1, "1-0");
    const auto pending = show(9, 8, 2, "1-1");
    const auto following = show(9, 9, 3, "1-1");
    const auto done = show(9, 0, 4, "1-1");
    assertTest(goal.phase == "0-0" && pending.phase == "0-0" && pending.minute == 8 &&
                   pending.simulationClockMinute == 9 && following.phase == "1-0" &&
                   following.detail == "1-0" && following.events.front() == "1-0" &&
                   done.phase == "1-1" && !done.playbackHoldingResult,
               "2D libera el marcador de la jugada terminada sin revelar la siguiente");
    const auto next = show(1, 1, 0, "0-1");
    assertTest(next.phase.empty() && next.detail.empty(), "2D no reutiliza el marcador de otro partido");
}

void testShowMatchCenterPlayback() {

    Team home;
    Team away;
    home.name = "Local";
    away.name = "Visita";

    MatchResult result;
    result.homeGoals = 1;
    result.awayGoals = 0;
    result.homePossession = 54;
    result.awayPossession = 46;
    result.stats.homeShots = 7;
    result.stats.awayShots = 4;
    result.stats.homeExpectedGoals = 1.10;
    result.stats.awayExpectedGoals = 0.55;
    result.weather = "Despejado";

    match_center::PlaybackOptions options;
    options.speed = match_center::PlaybackSpeed::Fast;
    options.clearScreenBetweenEvents = false;
    options.showAllEvents = false;

    std::ostringstream output;
    std::streambuf* oldOutput = std::cout.rdbuf(output.rdbuf());

    match_center::showMatchCenter(
        home,
        away,
        result,
        options
    );

    std::cout.rdbuf(oldOutput);

    const std::string text = output.str();

    assertTest(
        text.find("MATCH CENTER") != std::string::npos &&
        text.find("Local 1 - 0 Visita") != std::string::npos &&
        text.find("FINAL") != std::string::npos,
        "Reproduccion del Match Center llega al estado final"
    );

    assertTest(
        text.find("Clima: Despejado") != std::string::npos &&
        text.find("Posesion en vivo") != std::string::npos &&
        text.find("xG") != std::string::npos,
        "Reproduccion del Match Center muestra datos principales"
    );
}

void testInteractiveFinalSummaryOutput() {

    Team home;
    Team away;
    home.name = "Local";
    away.name = "Visita";

    MatchResult result;
    result.homeGoals = 3;
    result.awayGoals = 2;
    result.homeShots = 14;
    result.awayShots = 9;
    result.homePossession = 57;
    result.awayPossession = 43;
    result.homeSubstitutions = 4;
    result.awaySubstitutions = 3;
    result.stats.homeDangerousAttacks = 7;
    result.stats.awayDangerousAttacks = 5;

    MatchEvent earlyGoal;
    earlyGoal.minute = 20;
    earlyGoal.teamName = home.name;
    earlyGoal.type = MatchEventType::Goal;
    earlyGoal.description = "Gol temprano";

    MatchEvent lateYellow;
    lateYellow.minute = 81;
    lateYellow.teamName = away.name;
    lateYellow.type = MatchEventType::YellowCard;
    lateYellow.description = "Tarjeta final";

    MatchEvent lateGoal;
    lateGoal.minute = 88;
    lateGoal.teamName = home.name;
    lateGoal.type = MatchEventType::Goal;
    lateGoal.description = "Gol decisivo";

    result.timeline.events = {
        lateGoal,
        earlyGoal,
        lateYellow
    };

    std::ostringstream output;
    std::streambuf* oldOutput = std::cout.rdbuf(output.rdbuf());

    match_center::showInteractiveFinalSummary(
        home,
        away,
        result
    );

    std::cout.rdbuf(oldOutput);

    const std::string text = output.str();

    assertTest(
        text.find("MATCH CENTER - FINAL") != std::string::npos &&
        text.find("Local 3 - 2 Visita") != std::string::npos &&
        text.find("Tiros: 14 - 9") != std::string::npos,
        "Resumen final interactivo muestra marcador y estadisticas"
    );

    assertTest(
        text.find("81' Visita: Tarjeta final") != std::string::npos &&
        text.find("88' Local: Gol decisivo") != std::string::npos &&
        text.find("Gol temprano") == std::string::npos,
        "Resumen final filtra y ordena eventos importantes tardios"
    );
}

void testManagerDecisionInput() {

    Team controlledTeam;
    controlledTeam.name = "Local";

    match_engine::InteractiveMatchState state;
    state.minute = 30;
    state.currentTactics = "Balanced";
    state.currentInstruction = "Equilibrado";

    Player starter;
    starter.name = "Titular Prueba";
    starter.position = "MC";

    Player substitute;
    substitute.name = "Suplente Prueba";
    substitute.position = "MC";

    controlledTeam.players = {
        starter,
        substitute
    };

    state.activeXi = {0};
    state.availableBench = {1};

    {
        std::istringstream input("1\n");
        std::streambuf* oldInput = std::cin.rdbuf(input.rdbuf());

        const auto decision =
            match_center::askManagerDecision(
                controlledTeam,
                state
            );

        std::cin.rdbuf(oldInput);

        assertTest(
            decision.type == match_engine::ManagerDecisionType::Continue,
            "Decision interactiva permite continuar"
        );
    }

    {
        std::istringstream input("2\n4\n");
        std::streambuf* oldInput = std::cin.rdbuf(input.rdbuf());

        const auto decision =
            match_center::askManagerDecision(
                controlledTeam,
                state
            );

        std::cin.rdbuf(oldInput);

        assertTest(
            decision.type == match_engine::ManagerDecisionType::ChangeTactics &&
            decision.tactics == "Pressing",
            "Decision interactiva permite cambiar tactica"
        );
    }

    {
        std::istringstream input("3\n7\n");
        std::streambuf* oldInput = std::cin.rdbuf(input.rdbuf());

        const auto decision =
            match_center::askManagerDecision(
                controlledTeam,
                state
            );

        std::cin.rdbuf(oldInput);

        assertTest(
            decision.type == match_engine::ManagerDecisionType::ChangeInstruction &&
            decision.instruction == "Juego directo",
            "Decision interactiva permite cambiar instruccion"
        );
    }

    {
        std::istringstream input("4\n1\n1\n");
        std::streambuf* oldInput = std::cin.rdbuf(input.rdbuf());

        const auto decision =
            match_center::askManagerDecision(
                controlledTeam,
                state
            );

        std::cin.rdbuf(oldInput);

        assertTest(
            decision.type == match_engine::ManagerDecisionType::Substitute &&
            decision.playerOutIndex == 0 &&
            decision.playerInIndex == 1,
            "Decision interactiva permite hacer sustitucion"
        );
    }
}

void testFinalState() {

    MatchResult result;

    result.homeGoals = 2;
    result.awayGoals = 1;

    result.stats.homeShots = 12;
    result.stats.awayShots = 7;

    result.stats.homeDangerousAttacks = 6;
    result.stats.awayDangerousAttacks = 4;

    result.stats.homeExpectedGoals = 1.9;
    result.stats.awayExpectedGoals = 0.8;


    auto state =
        match_center::makeFinalState(result);


    assertTest(
        state.homeGoals == 2 &&
        state.awayGoals == 1,
        "Estado final conserva marcador"
    );


    assertTest(
        state.homeShots == 12 &&
        state.awayShots == 7,
        "Estado final conserva tiros"
    );


    assertTest(
        state.homeDangerousAttacks == 6 &&
        state.awayDangerousAttacks == 4,
        "Estado final conserva ataques peligrosos"
    );

    assertTest(
        std::abs(state.homeExpectedGoals - 1.9) < 0.001,
        "Estado final conserva xG"
    );
}

}


void runMatchCenterTests() {

    std::cout << "\n=== Match Center Tests ===\n";


    testInitialState();
    testEventTextFormatting();
    testApplyGoalEvent();
    testStatisticsImpact();
    testLivePossessionByPhases();
    testHeatMapCounting();
    testLiveMomentumAndLabels();
    testLiveManagementEvents();
    testMatchCenterRendererOutput();
    testShowMatchCenterPlayback();
    testAdaptiveVisualPlaybackQ14F27();
    testPreventiveVisualPlaybackQ14F36();
    testMatchPlaybackTiming();
    testMatchScoreAfterScene();
    testInteractiveFinalSummaryOutput();
    testManagerDecisionInput();
    testFinalState();


    std::cout
        << "Match Center tests completados: "
        << testsPassed
        << " correctos, "
        << testsFailed
        << " fallidos\n";


    if (testsFailed > 0) {
        throw std::runtime_error(
            "Existen errores en las pruebas de Match Center"
        );
    }
}

}  // namespace match_center_tests

void runMatchCenterTests() {
    match_center_tests::runMatchCenterTests();
}
