#include "gui/footballito_world_legacy_report_1454n8.h"
#include <filesystem>
#include <cstdlib>
#include "career/league_fixture_dates.h"
#include "career/calendar_date.h"
#include "career/board_objective.h"
#include "ai/ai_match_manager.h"
#include "ai/ai_squad_planner.h"
#include "ai/ai_transfer_manager.h"
#include "ai/team_ai.h"
#include "engine/formations.h"
#include "career/analytics_service.h"
#include "career/app_services.h"
#include "career/career_modules.h"
#include "career/career_reports.h"
#include "career/career_runtime.h"
#include "career/game_events_system.h"
#include "career/career_service.h"
#include "career/career_state.h"
#include "career/inbox_service.h"
#include "career/manager_advice.h"
#include "career/transfer_briefing.h"
#include "career/dressing_room_service.h"
#include "career/medical_service.h"
#include "career/staff_service.h"
#include "career/match_analysis_store.h"
#include "career/match_center_service.h"
#include "career/weekly_focus_service.h"
#include "career/week_simulation.h"
#include "career/career_support.h"
#include "career/season_service.h"
#include "career/season_transition.h"
#include "career/season_cup.h"
#include "career/player_development.h"
#include "career/world_state_service.h"
#include "competition/competition.h"
#include "competition/league_registry.h"
#include "development/monthly_development.h"
#include "development/training_impact_system.h"
#include "engine/models.h"
#include "engine/team_personality.h"
#include "engine/debt_system.h"
#include "engine/game_settings.h"
#include "finance/finance_system.h"
#ifdef _WIN32
#include "gui/gui_view_builders.h"
#include "gui/gui_dialogs.h"
#include "gui/match_center_layout.h"
#include "../src/gui/footballito_match_modern_1454q5.h"
#include "../src/gui/footballito_match_presentation_1454q14e.h"
#endif
#include "io/footballito_save_container.h"
#include "io/save_serialization.h"
#include "io/save_manager.h"
#include "io/io.h"
#include "engine/player_identity.h"
#include "simulation/match_event_resolver.h"
#include "simulation/match_context.h"
#include "gui/match_advice.h"
#include "simulation/match_management.h"
#include "simulation/match_day.h"
#include "career/club_management.h"
#include "gui/match_replays.h"
#include "../src/gui/footballito_match_playback_1454q14d4.h"
#include "simulation/match_live.h"
#include "simulation/match_engine_internal.h"
#include "simulation/match_engine.h"
#include "simulation/match_event_generator.h"
#include "simulation/match_phase.h"
#include "simulation/match_report.h"
#include "simulation/player_condition.h"
#include "simulation/player_rating_system.h"
#include "simulation/simulation.h"
#include "transfers/negotiation_system.h"
#include "transfers/transfer_market.h"
#include "ui/economy_fairplay.h"
#include "ui/global_search.h"
#include "utils/utils.h"
#include "validators/validators.h"
#include "utils/localization.h"

void runMatchCenterTests();

void runTeamAiMomentumTests();

#include <array>
#include <algorithm>
#include <cstddef>
#include <exception>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

using namespace std;

namespace {

void expect(bool condition, const string& message) {
    if (!condition) throw runtime_error(message);
}

string joinLines(const vector<string>& lines) {
    ostringstream out;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i) out << '\n';
        out << lines[i];
    }
    return out.str();
}

string replaceAllCopy(string text, const string& needle, const string& replacement) {
    if (needle.empty()) return text;
    size_t pos = 0;
    while ((pos = text.find(needle, pos)) != string::npos) {
        text.replace(pos, needle.size(), replacement);
        pos += replacement.size();
    }
    return text;
}

int countLinesStartingWith(const vector<string>& lines, const string& prefix) {
    int count = 0;
    for (const string& line : lines) {
        if (line.rfind(prefix, 0) == 0) count++;
    }
    return count;
}

string testProcessSuffix() {
#ifdef _WIN32
    return to_string(static_cast<unsigned long>(GetCurrentProcessId()));
#else
    return to_string(static_cast<long long>(getpid()));
#endif
}

string processScopedTestPath(const string& path) {
    const string suffix = "_" + testProcessSuffix();
    const size_t slash = path.find_last_of("/\\");
    const size_t dot = path.find_last_of('.');
    if (dot != string::npos && (slash == string::npos || dot > slash)) {
        return path.substr(0, dot) + suffix + path.substr(dot);
    }
    return path + suffix;
}

struct ScopedNamedTestLock {
#ifdef _WIN32
    HANDLE handle = nullptr;

    explicit ScopedNamedTestLock(const string& name) {
        handle = CreateMutexA(nullptr, FALSE, name.c_str());
        if (handle) WaitForSingleObject(handle, INFINITE);
    }

    ~ScopedNamedTestLock() {
        if (handle) {
            ReleaseMutex(handle);
            CloseHandle(handle);
        }
    }
#else
    explicit ScopedNamedTestLock(const string&) {}
#endif
};

struct ScopedFileRestore {
    string path;
    string originalContent;
    bool existed = false;

    explicit ScopedFileRestore(string p) : path(std::move(p)) {
        ifstream input(path, ios::binary);
        if (!input.is_open()) return;
        existed = true;
        ostringstream buffer;
        buffer << input.rdbuf();
        originalContent = buffer.str();
    }

    ~ScopedFileRestore() {
        if (existed) {
            ofstream output(path, ios::binary | ios::trunc);
            if (output.is_open()) output << originalContent;
        } else {
            std::remove(path.c_str());
        }
    }
};

Player makePlayer(const string& name,
                  const string& position,
                  int skill,
                  int potential,
                  int age,
                  int stamina,
                  int fitness) {
    Player player{};
    player.name = name;
    player.position = position;
    player.preferredFoot = "Derecho";
    player.skill = skill;
    player.potential = potential;
    player.age = age;
    player.stamina = stamina;
    player.fitness = fitness;
    player.value = static_cast<long long>(skill) * 15000;
    player.wage = static_cast<long long>(skill) * 190;
    player.releaseClause = player.value * 2;
    player.setPieceSkill = skill;
    player.leadership = 52;
    player.professionalism = 68;
    player.ambition = 61;
    player.consistency = 64;
    player.bigMatches = 63;
    player.currentForm = 58 + skill / 4;
    player.tacticalDiscipline = 62;
    player.versatility = 54;
    player.happiness = 63;
    player.chemistry = 62;
    player.desiredStarts = 1;
    player.startsThisSeason = 0;
    player.wantsToLeave = false;
    player.onLoan = false;
    player.loanWeeksRemaining = 0;
    player.contractWeeks = 104;
    player.injured = false;
    player.injuryWeeks = 0;
    player.injuryHistory = 0;
    player.yellowAccumulation = 0;
    player.seasonYellowCards = 0;
    player.seasonRedCards = 0;
    player.matchesSuspended = 0;
    player.goals = 0;
    player.assists = 0;
    player.matchesPlayed = 0;
    player.lastTrainedSeason = -1;
    player.lastTrainedWeek = -1;
    applyPositionStats(player);
    ensurePlayerProfile(player, true);
    return player;
}

Team makeTeam(const string& name,
              const string& division,
              int baseSkill,
              int pressing,
              int tempo,
              const string& tactics,
              const string& instruction,
              long long budget = 450000) {
    Team team(name);
    team.division = division;
    team.formation = "4-3-3";
    team.tactics = tactics;
    team.matchInstruction = instruction;
    team.pressingIntensity = pressing;
    team.tempo = tempo;
    team.width = 3;
    team.defensiveLine = 3;
    team.markingStyle = "Zonal";
    team.rotationPolicy = "Balanceado";
    team.trainingFocus = "Balanceado";
    team.budget = budget;
    team.morale = 60;
    team.sponsorWeekly = 35000;
    team.debt = 0;
    team.stadiumLevel = 2;
    team.trainingFacilityLevel = 2;
    team.youthFacilityLevel = 2;
    team.fanBase = 24;
    team.assistantCoach = 65;
    team.fitnessCoach = 65;
    team.scoutingChief = 65;
    team.youthCoach = 64;
    team.medicalTeam = 63;

    static const vector<string> positions = {
        "ARQ", "DEF", "DEF", "DEF", "DEF",
        "MED", "MED", "MED",
        "DEL", "DEL", "DEL",
        "ARQ", "DEF", "DEF", "MED", "MED", "DEL", "DEL"
    };

    for (size_t i = 0; i < positions.size(); ++i) {
        const int skill = baseSkill - static_cast<int>(i % 4) * 2 + (positions[i] == "DEL" ? 2 : 0);
        const int age = 20 + static_cast<int>(i % 10);
        const int stamina = 66 + static_cast<int>(i % 5) * 3;
        const int fitness = 68 + static_cast<int>(i % 4) * 4;
        team.addPlayer(makePlayer(name + "_P" + to_string(i + 1), positions[i], skill, min(95, skill + 8), age, stamina, fitness));
    }

    ensureTeamIdentity(team);
    return team;
}

bool changeCurrentDirectoryForTest(const string& path) {
#ifdef _WIN32
    return _chdir(path.c_str()) == 0;
#else
    return chdir(path.c_str()) == 0;
#endif
}

struct ScopedCurrentDirectory {
    string previous;
    bool valid = false;

    explicit ScopedCurrentDirectory(const string& target) : previous(currentWorkingDirectory()) {
        valid = changeCurrentDirectoryForTest(target);
    }

    ~ScopedCurrentDirectory() {
        if (!previous.empty()) changeCurrentDirectoryForTest(previous);
    }
};

vector<string> g_runtimeMessagesA;
vector<string> g_runtimeMessagesB;

void collectRuntimeMessageA(const string& message) {
    g_runtimeMessagesA.push_back(message);
}

void collectRuntimeMessageB(const string& message) {
    g_runtimeMessagesB.push_back(message);
}

void idleRuntimeProbe() {}

IncomingOfferDecision acceptIncomingOffer(const Career&, const Player&, const Team&, long long, long long) {
    IncomingOfferDecision decision;
    decision.action = 1;
    return decision;
}

#ifdef _WIN32
struct ValidationThreadProbe {
    bool ok = false;
};

DWORD WINAPI runValidationThreadProbe(LPVOID param) {
    auto* probe = static_cast<ValidationThreadProbe*>(param);
    if (!probe) return 1;
    probe->ok = buildValidationSuiteSummary().ok;
    return 0;
}
#endif

void testValidationSuiteReflectsRosterAudit() {
    const DataValidationReport report = buildRosterDataValidationReport();
    const ValidationSuiteSummary summary = buildValidationSuiteSummary();
    if (report.errorCount > 0) {
        expect(!summary.ok, "La suite debe fallar si la auditoria de datos detecta errores.");
        expect(joinLines(summary.lines).find("error(es) de datos") != string::npos,
               "El resumen de validacion debe informar errores de datos.");
    } else {
        expect(summary.ok, "La suite debe quedar sana cuando no existen errores de datos ni fallas logicas.");
    }
}

void testValidationSuiteSupportsConcurrentRuns() {
#ifdef _WIN32
    ValidationThreadProbe firstProbe;
    ValidationThreadProbe secondProbe;
    HANDLE handles[2] = {
        CreateThread(nullptr, 0, runValidationThreadProbe, &firstProbe, 0, nullptr),
        CreateThread(nullptr, 0, runValidationThreadProbe, &secondProbe, 0, nullptr)
    };
    expect(handles[0] != nullptr && handles[1] != nullptr,
           "La prueba de concurrencia debe poder crear threads de validacion.");
    WaitForMultipleObjects(2, handles, TRUE, INFINITE);
    CloseHandle(handles[0]);
    CloseHandle(handles[1]);
    expect(firstProbe.ok && secondProbe.ok,
           "La suite de validacion debe poder ejecutarse en paralelo sin pisar su save temporal.");
#else
    const ValidationSuiteSummary firstSummary = buildValidationSuiteSummary();
    const ValidationSuiteSummary secondSummary = buildValidationSuiteSummary();
    expect(firstSummary.ok && secondSummary.ok,
           "La suite de validacion debe soportar ejecuciones repetidas sin pisar su save temporal.");
#endif
}

void testLoadedPlayersHaveBoundedProfileMetrics() {
    Career career;
    career.initializeLeague(true);
    expect(!career.allTeams.empty(), "La auditoria de perfiles necesita equipos cargados.");

    for (const Team& team : career.allTeams) {
        expect(!team.players.empty(), "Cada club cargado debe conservar jugadores.");
        for (const Player& player : team.players) {
            expect(player.consistency >= 1 && player.consistency <= 100,
                   "La consistencia cargada debe quedar dentro de rango.");
            expect(player.bigMatches >= 1 && player.bigMatches <= 100,
                   "El atributo de partidos grandes debe quedar dentro de rango.");
            expect(player.currentForm >= 1 && player.currentForm <= 100,
                   "La forma actual debe quedar dentro de rango.");
            expect(player.tacticalDiscipline >= 1 && player.tacticalDiscipline <= 100,
                   "La disciplina tactica debe quedar dentro de rango.");
            expect(player.versatility >= 1 && player.versatility <= 100,
                   "La versatilidad debe quedar dentro de rango.");
            expect(player.moraleMomentum >= -25 && player.moraleMomentum <= 25,
                   "El impulso moral no puede salir del rango operativo.");
            expect(player.fatigueLoad >= 0 && player.fatigueLoad <= 100,
                   "La carga de fatiga debe quedar dentro de 0-100.");
            expect(player.unhappinessWeeks >= 0 && player.unhappinessWeeks <= 52,
                   "Las semanas de descontento deben quedar acotadas.");
        }
    }
}

void testMatchSimulationProducesStructuredPhases() {
    Team home = makeTeam("Local Unido", "primera b", 69, 4, 4, "Pressing", "Contra-presion", 600000);
    Team away = makeTeam("Visitante FC", "primera b", 66, 2, 2, "Balanced", "Bloque bajo", 420000);

    const match_engine::MatchSimulationData data = match_engine::simulate(home, away, true, false);
    const MatchResult& result = data.result;

    expect(result.timeline.phases.size() == 6, "El partido debe quedar dividido en seis fases.");
    static const vector<pair<int, int>> expectedPhases = {{1, 15}, {16, 30}, {31, 45}, {46, 60}, {61, 75}, {76, 90}};
    for (size_t i = 0; i < expectedPhases.size(); ++i) {
        const MatchPhaseReport& phase = result.timeline.phases[i];
        expect(phase.minuteStart == expectedPhases[i].first && phase.minuteEnd == expectedPhases[i].second,
               "Los limites de fase no coinciden con la estructura esperada.");
        expect(phase.homePossessionShare + phase.awayPossessionShare == 100,
               "La posesion por fase debe sumar 100.");
        expect(phase.homeProgressions >= phase.homeAttacks && phase.awayProgressions >= phase.awayAttacks,
               "Una fase no puede generar mas ataques que progresiones.");
        expect(phase.homeAttacks >= phase.homeShotsGenerated && phase.awayAttacks >= phase.awayShotsGenerated,
               "No puede haber mas remates que ataques maduros en una fase.");
    }

    expect(result.homePossession + result.awayPossession == 100, "La posesion final debe sumar 100.");
    expect(result.homeGoals == result.stats.homeGoals && result.awayGoals == result.stats.awayGoals,
           "El resultado final debe reflejar las estadisticas acumuladas.");
    expect(result.homeShots == result.stats.homeShots && result.awayShots == result.stats.awayShots,
           "Los tiros del resumen deben coincidir con MatchStats.");
    expect(result.stats.homeShotsOnTarget <= result.homeShots && result.stats.awayShotsOnTarget <= result.awayShots,
           "Los tiros al arco no pueden exceder los tiros totales.");
    expect(!result.timeline.events.empty(), "La linea de tiempo debe contener eventos.");
    expect(result.stats.homeExpectedGoals >= 0.0 && result.stats.awayExpectedGoals >= 0.0,
           "El xG no puede ser negativo.");
    expect(!result.reportLines.empty(), "El motor debe producir lineas de reporte legibles.");
    expect(result.report.phaseSummaries.size() == 6, "El reporte debe resumir las seis fases del partido.");
    expect(!result.report.explanation.likelyReason.empty(),
           "El reporte del partido debe incluir una explicacion probable.");
    expect(!result.report.playerOfTheMatch.empty(),
           "El reporte del partido debe identificar una figura del partido.");

    const string reportText = joinLines(result.reportLines);

    expect(reportText.find("Valoraciones:") != string::npos,
           "El resumen postpartido debe incluir las valoraciones finales de los jugadores.");
    expect(reportText.find("Riesgo tactico:") != string::npos,
           "El resumen del partido debe exponer el riesgo tactico.");
    expect(reportText.find("Disciplina:") != string::npos,
           "El resumen del partido debe explicar el impacto disciplinario.");
}

void testDangerousAttacksAreCountedOncePerThreateningSequence() {
    Team home = makeTeam("Peligro Local", "primera division", 72, 4, 4, "Offensive", "Por bandas", 700000);
    Team away = makeTeam("Peligro Rival", "primera division", 68, 2, 2, "Defensive", "Bloque bajo", 650000);

    setRandomSeed(20260920);
    const MatchSetup setup = match_context::buildMatchSetup(home, away, false, false);

    MatchTimeline timeline;
    MatchStats stats;
    vector<GoalContribution> goals;

    match_event_generator::playPhaseSequences(
        home,
        away,
        setup.home.xi,
        setup.away.xi,
        setup.home,
        setup.away,
        true,
        1,
        15,
        4,
        3,
        3,
        2,
        0.0,
        0.0,
        timeline,
        stats,
        goals);

    resetRandomSeed();

    expect(stats.homeDangerousAttacks == 2,
           "Dos secuencias amenazantes deben registrar exactamente dos ataques peligrosos.");
    expect(stats.awayDangerousAttacks == 0,
           "El defensor no debe recibir ataques peligrosos propios.");

    int markedEvents = 0;
    for (const MatchEvent& event : timeline.events) {
        if (event.impact.homeDangerousAttacksDelta <= 0) continue;

        expect(event.type == MatchEventType::AttackBuildUp ||
                   event.type == MatchEventType::Counterattack,
               "Un ataque peligroso debe marcarse una sola vez en la construccion ofensiva.");

        markedEvents += event.impact.homeDangerousAttacksDelta;
    }

    expect(markedEvents == 2,
           "La linea de tiempo debe contener exactamente dos marcas de ataque peligroso.");
}

void testInteractiveMatchInvokesManagerAtDecisionPoints() {
    Team home = makeTeam("Interactivo Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
    Team away = makeTeam("Interactivo Rival", "primera division", 68, 3, 3, "Counter", "Juego directo", 650000);

    vector<int> decisionMinutes;
    vector<pair<int, int>> dangerousAttacksAtDecision;
    vector<array<int, 9>> homeHeatMapsAtDecision;
    vector<array<int, 9>> awayHeatMapsAtDecision;
    vector<vector<player_rating_system::PlayerLiveRating>> playerStatsAtDecision;
    vector<vector<string>> timelineEventsAtDecision;

    setRandomSeed(424242);

    const match_engine::MatchSimulationData data =
        match_engine::simulateInteractive(
            home,
            away,
            true,
            [&](const match_engine::InteractiveMatchState& state) {
                decisionMinutes.push_back(state.minute);
                dangerousAttacksAtDecision.push_back({
                    state.homeDangerousAttacks,
                    state.awayDangerousAttacks
                });
                homeHeatMapsAtDecision.push_back(state.homeHeatMap);
                awayHeatMapsAtDecision.push_back(state.awayHeatMap);
                playerStatsAtDecision.push_back(state.playerStats);
                timelineEventsAtDecision.push_back(state.timelineEvents);
                return match_engine::ManagerDecision{};
            },
            true,
            false);

    resetRandomSeed();

    const vector<int> expectedMinutes = {15, 30, 45, 60, 75};

    expect(decisionMinutes == expectedMinutes,
           "El Match Center interactivo debe pedir decisiones en 15, 30, 45, 60 y 75.");
    expect(data.result.timeline.phases.size() == 6,
           "La simulacion interactiva debe conservar las seis fases del partido.");
    expect(dangerousAttacksAtDecision.size() == expectedMinutes.size(),
           "Cada punto de decision debe incluir los ataques peligrosos acumulados.");
    expect(homeHeatMapsAtDecision.size() == expectedMinutes.size() &&
           awayHeatMapsAtDecision.size() == expectedMinutes.size(),
           "Cada punto de decision debe incluir los mapas de calor acumulados.");
    expect(playerStatsAtDecision.size() == expectedMinutes.size(),
           "Cada punto de decision debe incluir las estadisticas individuales acumuladas.");
    expect(timelineEventsAtDecision.size() == expectedMinutes.size(),
           "Cada punto de decision debe incluir la linea temporal acumulada del partido.");

    for (size_t i = 0; i < expectedMinutes.size(); ++i) {
        int expectedHomeDangerousAttacks = 0;
        int expectedAwayDangerousAttacks = 0;
        array<int, 9> expectedHomeHeatMap{};
        array<int, 9> expectedAwayHeatMap{};
        player_rating_system::LiveRatings expectedPlayerRatings;
        vector<const MatchEvent*> expectedTimelineEvents;

        for (const MatchEvent& event : data.result.timeline.events) {
            if (event.minute > expectedMinutes[i]) continue;

            expectedPlayerRatings.applyEvent(event);

            const bool timelineEvent =
                event.type == MatchEventType::Shot ||
                event.type == MatchEventType::BigChance ||
                event.type == MatchEventType::Goal ||
                event.type == MatchEventType::Miss ||
                event.type == MatchEventType::Save ||
                event.type == MatchEventType::YellowCard ||
                event.type == MatchEventType::RedCard ||
                event.type == MatchEventType::Injury ||
                event.type == MatchEventType::Corner ||
                event.type == MatchEventType::Counterattack ||
                event.type == MatchEventType::TacticalChange ||
                event.type == MatchEventType::Substitution;

            if (timelineEvent) {
                expectedTimelineEvents.push_back(&event);
            }

            expectedHomeDangerousAttacks +=
                event.impact.homeDangerousAttacksDelta;

            expectedAwayDangerousAttacks +=
                event.impact.awayDangerousAttacksDelta;

            if (event.type == MatchEventType::PossessionPhase ||
                event.type == MatchEventType::Progression ||
                event.type == MatchEventType::AttackBuildUp ||
                event.type == MatchEventType::Counterattack) {
                if (event.zone != MatchFieldZone::Unknown) {
                    const int zoneIndex = static_cast<int>(event.zone) - 1;
                    if (zoneIndex >= 0 && zoneIndex < 9) {
                        if (event.teamName == home.name) {
                            expectedHomeHeatMap[zoneIndex]++;
                        } else if (event.teamName == away.name) {
                            expectedAwayHeatMap[zoneIndex]++;
                        }
                    }
                }
            }
        }

        stable_sort(
            expectedTimelineEvents.begin(),
            expectedTimelineEvents.end(),
            [](const MatchEvent* left, const MatchEvent* right) {
                return left->minute < right->minute;
            });

        const auto expectedPlayerStats = expectedPlayerRatings.topPlayers(100);

        vector<string> expectedTimelineLines;
        expectedTimelineLines.reserve(expectedTimelineEvents.size());

        for (const MatchEvent* event : expectedTimelineEvents) {
            expectedTimelineLines.push_back(
                to_string(event->minute) + "' " +
                event->teamName + ": " +
                event->description);
        }

        expect(
            dangerousAttacksAtDecision[i].first == expectedHomeDangerousAttacks &&
            dangerousAttacksAtDecision[i].second == expectedAwayDangerousAttacks,
            "El Match Center debe mostrar los ataques peligrosos acumulados hasta cada corte.");

        expect(
            homeHeatMapsAtDecision[i] == expectedHomeHeatMap &&
            awayHeatMapsAtDecision[i] == expectedAwayHeatMap,
            "El Match Center interactivo debe mostrar el mapa de calor acumulado hasta cada corte.");

        expect(timelineEventsAtDecision[i] == expectedTimelineLines,
               "La linea temporal interactiva debe incluir solo los eventos relevantes acumulados hasta cada corte y en orden cronologico.");

        expect(playerStatsAtDecision[i].size() == expectedPlayerStats.size(),
               "El Match Center interactivo debe incluir todos los jugadores acumulados hasta cada corte.");

        for (size_t j = 0; j < expectedPlayerStats.size(); ++j) {
            const auto& actual = playerStatsAtDecision[i][j];
            const auto& expected = expectedPlayerStats[j];

            expect(
                actual.playerName == expected.playerName &&
                actual.teamName == expected.teamName &&
                actual.rating == expected.rating &&
                actual.events == expected.events &&
                actual.shots == expected.shots &&
                actual.shotsOnTarget == expected.shotsOnTarget &&
                actual.goals == expected.goals &&
                actual.bigChances == expected.bigChances &&
                actual.expectedGoals == expected.expectedGoals &&
                actual.saves == expected.saves &&
                actual.yellowCards == expected.yellowCards &&
                actual.redCards == expected.redCards,
                "Las estadisticas individuales interactivas deben coincidir con los eventos acumulados hasta cada corte.");
        }
    }
}

void testMatchReplayLineups() {
    using namespace match_replays;
    MatchStartingLineup local{"4-3-3",{0,1,2},{"Portero","Defensa","Titular","Suplente"}};
    MatchStartingLineup visitor{"5-3-2",{0,1,2},{"Arquero","Lateral","Delantero"}};
    local.shirtNumbers={1,4,99,33};
    Action first{45,goal,7,false}, change{45,10,0,false,2,3}, second{45,save,9,false};
    first.shooterIndex=2;
    first.addedMinute=change.addedMinute=second.addedMinute=2;
    change.newFormation="3-5-2";
    second.shooterIndex=3;
    Action last{90,miss,8,true};
    last.shooterIndex=2;
    last.addedMinute=4;
    const auto album=collect("Local","Visita",local,visitor,
        {{3,2,9,false},first,change,second,{52,11,0,true,1,-1},last});
    expect(album.plays.size()==3,"Conservar solo los desenlaces, sin repetir el intento.");
    expect(album.shooter(album.plays[0])=="Titular" && album.shooter(album.plays[1])=="Suplente" &&
           album.shooter(album.plays[2])=="Delantero","Respetar los cambios dentro del mismo minuto.");
    expect(album.plays[0].teams[0].shirt(2)==99 && album.plays[1].teams[0].shirt(2)==33,
           "Respetar el dorsal del suplente en las repeticiones.");
    expect(album.plays[0].teams[0].roster[2]==2 && album.plays[1].teams[0].roster[2]==3 &&
           album.plays[0].teams[0].scheme.forwards==3 && album.plays[1].teams[0].scheme.forwards==2 &&
           album.plays[1].teams[1].present(1) && !album.plays[2].teams[1].present(1),
           "Cada repetición debe conservar la formación y los participantes de su jugada.");
    const auto noLineup=collect("A","B",local,{}, {first});
    const auto noZone=collect("A","B",local,visitor, {{34,goal,0,true}});
    expect(album.plays[2].shot.addedMinute==4 && local.starters[2]==2 &&
           noLineup.plays.empty() && noZone.plays.empty(),
           "Respetar el descuento y omitir los registros incompletos sin alterar la alineación.");
}

void testMatchReplayKeeper() {
    vector<match_replays::Action> actions;
    MatchEvent shot;
    shot.minute=90;
    shot.addedMinute=2;
    shot.zone=MatchFieldZone::FinalRight;
    shot.type=MatchEventType::Shot;
    shot.teamName="Visita";
    shot.shooterIndex=3;
    footballito_match_playback_1454q14d4::appendEvent(actions,shot,"Visita");
    shot.type=MatchEventType::Save;
    shot.teamName="Local";
    shot.playerName="Arquero suplente";
    footballito_match_playback_1454q14d4::appendEvent(actions,shot,"Visita");
    expect(actions.size()==1 && actions.front().type==match_replays::save && actions.front().away &&
           actions.front().keeper=="Arquero suplente" && actions.front().shooterIndex==3 &&
           actions.front().addedMinute==2,"La atajada conserva al arquero real y el sentido del remate visitante.");
}

void testMatchReplayControls() {
    match_replays::Album album;
    album.plays={{{10,4,8,false},{}},{{12,3,8,true},{}},{{78,3,7,false},{}}};
    match_replays::Player video;
    using match_replays::Filter;
    expect(video.show(album,Filter::All) && video.indices.size()==3 && !video.select(-1) &&
           video.show(album,Filter::Goals) && video.indices==vector<int>{1,2} && video.select(1) &&
           !video.show(album,Filter::Saves) && video.selected==1 && !video.select(2),
           "Los filtros sin jugadas y los límites no deben perder la selección.");
    video.slow=true;
    video.tick(501); video.tick(499);
    video.toggle(); video.tick(2000);
    expect(video.elapsed==500 && video.paused,"Pausar también detiene la cámara lenta.");
    video.toggle(); video.tick(7000);
    expect(video.elapsed==video.duration && video.paused,"Conservar el desenlace al terminar.");
    video.toggle();
    expect(!video.paused && video.elapsed==0 && video.selected==1 && video.slow,
           "Reiniciar la misma jugada conservando la velocidad.");
}

struct ClubScenario {
    Career c;
    MatchResult result{};
    WorldMatchRecord world{};
    ClubScenario() {
        c.currentSeason=1;
        c.currentWeek=1;
        c.currentDay=5;
        c.currentDate={2026,1,30};
        c.managerName="DT de prueba";
        c.divisions.push_back({"primera division","data/LigaChilena/primera division","Primera Division"});
        for (int i=0;i<16;++i)
            c.allTeams.push_back(makeTeam("Equipo "+to_string(i),"primera division",70,3,3,"Balanced","Equilibrado"));
        c.setActiveDivision("primera division");
        c.myTeam=c.getActiveTeamAt(0);
        c.schedule={{{0,1},{2,3},{4,5},{6,7},{8,9},{10,11},{12,13},{14,15}}};
        result.homeStarters=result.awayStarters={0,1,2,3,4,5,6,7,8,9,10};
        world.season=world.week=1;
        world.playedDate="30/1/2026";
        world.divisionId=c.activeDivision;
        world.competition="Liga";
        world.homeTeam=c.myTeam->name;
        world.awayTeam=c.getActiveTeamAt(1)->name;
        result.homeGoals=world.homeGoals=1;
        result.awayGoals=world.awayGoals=0;
        MatchEvent goal;
        goal.type=MatchEventType::Goal;
        goal.teamName=world.homeTeam;
        goal.shooterIndex=10;
        goal.assisterIndex=5;
        goal.playerName=c.myTeam->players[10].name;
        result.timeline.events.push_back(goal);
        result.report.playerOfTheMatch=goal.playerName;
    }
    void play() {
        club_management::record(c,*c.myTeam,*c.getActiveTeamAt(1),result,world);
        c.worldMatchHistory.push_back(world);
    }
};

void testClubPress() {
    using namespace club_management;
    ClubScenario game;
    auto& c=game.c;
    int morale=c.myTeam->morale;
    expect(!pressAvailable(c,true) && press(c,false,Answer::Confidence).ok &&
           c.myTeam->morale==morale+3 && !press(c,false,Answer::Challenge).ok,"Solo una rueda de prensa previa.");
    game.play();
    expect(!pressAvailable(c,false) && press(c,true,Answer::Caution).ok &&
           !pressAvailable(c,true),"Una sola intervención tras el partido.");
    c.currentDate.day++;
    expect(!pressAvailable(c,true),"No repetir la conferencia en otra fecha.");
}

void testClubCupPress() {
    using namespace club_management;
    ClubScenario game;
    auto& c=game.c;
    c.schedule.push_back(c.schedule.front());
    c.currentWeek=2;
    c.currentDate={2026,2,4};
    c.currentDay=3;
    c.cupActive=true;
    c.cupRemainingTeams={game.world.awayTeam,c.getActiveTeamAt(2)->name,game.world.homeTeam};
    expect(!pressAvailable(c,false),"Sin conferencia para quien pasa libre en la copa.");
    c.cupRemainingTeams={game.world.awayTeam,game.world.homeTeam};
    expect(press(c,false,Answer::Caution).ok && !pressAvailable(c,false),"Previa de copa el miércoles.");
    CareerService(c).simulateSeasonCupRound();
    expect(press(c,true,Answer::Confidence).ok && !pressAvailable(c,true),"Resultado de copa sin cambiar de fecha.");
}

void testClubPromises() {
    using namespace club_management;
    ClubScenario game;
    auto& c=game.c;
    auto& p=c.myTeam->players[12];
    p.desiredStarts=12;
    for (int i=0;i<3;++i) game.play();
    expect(relationship(c,p).request && talk(c,12,Topic::Promise).ok && !relationship(c,p).request,
           "Responder a una solicitud de titularidad.");
    expect(!talk(c,12,Topic::Encourage).ok,"Una conversación por jugador y día.");
    p.injured=true;
    game.play();
    p.injured=false;
    p.matchesSuspended=1;
    game.play();
    p.matchesSuspended=0;
    game.world.competition="Amistoso";
    game.play();
    expect(relationship(c,p).remaining==3,"Lesiones, sanciones y amistosos no agotan la promesa.");
    game.world.competition="Copa";
    game.result.homeStarters[1]=12;
    game.play();
    game.play();
    const int trust=relationship(c,p).trust;
    expect(relationship(c,p).fulfilled==1 && trust>50,"Dos titularidades cumplen la promesa.");
    c.currentDate.day++;
    expect(talk(c,12,Topic::Promise).ok,"Se puede acordar una nueva promesa.");
    game.result.homeStarters[1]=1;
    for (int i=0;i<3;++i) game.play();
    expect(relationship(c,p).broken==1 && relationship(c,p).trust<trust,"Incumplir reduce la confianza.");
}

void testClubStadium() {
    using namespace club_management;
    ClubScenario game;
    auto& c=game.c;
    auto& home=*c.myTeam;
    expect(configureStadium(c,"Estadio del Sur",0).ok && stadiumName(c,home)=="Estadio del Sur",
           "Personalizar la sede.");
    const Gate popular=estimate(c,home);
    expect(estimate(c,home,nullptr,2).price==24 && estimate(c,home).price==12,
           "Previsualizar una tarifa sin aplicarla al partido.");
    expect(configureStadium(c,"Estadio del Sur",2).ok && estimate(c,home).attendance<popular.attendance,
           "La tarifa modifica la demanda.");
    game.play();
    const auto& g=club(c,home).ground;
    expect(g.pending==g.attendance*24LL && g.pending>0 && g.attendance<=g.capacity,"Taquilla según aforo y tarifa.");
    const auto before=home.budget;
    const auto cost=expansionCost(home);
    expect(upgradeClubService(c,ClubUpgrade::Stadium).ok && home.budget==before-cost &&
           estimate(c,home).capacity==popular.capacity+2500 && g.capacity==popular.capacity,
           "Ampliar sin modificar el partido ya disputado.");
    CareerService(c).processWeeklyFinances({{c.getTeamIdFor(&home),home.points}});
    expect(g.pending==0 && g.revenue>0,"El cierre liquida la recaudación y conserva el registro de taquilla.");
    home.stadiumLevel=5;
    expect(!upgradeClubService(c,ClubUpgrade::Stadium).ok,"Respetar el límite de ampliaciones.");
    const auto proposal=staffProposal(home);
    const auto funds=home.budget;
    expect(reviewStaffStructureService(c).ok && home.budget==funds-proposal.second,"El gasto en personal coincide con la propuesta.");
}

void testClubAwards() {
    using namespace club_management;
    ClubScenario game;
    auto& c=game.c;
    auto& home=*c.myTeam;
    home.players[10].age=21;
    MatchEvent save;
    save.teamName=home.name;
    save.type=MatchEventType::Save;
    save.playerName=home.players[0].name;
    game.result.timeline.events.push_back(save);
    game.play();
    closeMonth(c);
    expect(c.management.awards.empty(),"No cerrar el mes antes de tiempo.");
    c.currentDate={2026,2,4};
    closeMonth(c);
    closeMonth(c);
    const auto& awards=c.management.awards;
    expect(awards.size()==4 && awards[0].name==home.players[10].name && awards[1].name==c.managerName &&
           awards[2].name==save.playerName && awards[2].reason.find("1 atajada · 1 valla invicta")!=string::npos &&
           awards[3].name==home.players[10].name && awards[3].period==202601,"Cuatro premios únicos del mes anterior.");
}

void testClubHistoryAndCoach() {
    using namespace club_management;
    ClubScenario game;
    auto& c=game.c;
    game.play();
    game.play();
    game.world.competition="Amistoso";
    game.play();
    champion(c,c.myTeam->name,"Copa");
    champion(c,c.myTeam->name,"Copa");
    const auto lines=history(c);
    expect(lines.front().find("2 partidos")!=string::npos && lines.back().find("2 goles")!=string::npos &&
           club(c,*c.myTeam).titles.size()==1,"Excluir amistosos y evitar títulos duplicados.");
    expect(coach(c).xp==55 && improve(c,1).ok && !improve(c,0).ok && coach(c).skills[1]==1,
           "Gastar solo los puntos obtenidos.");
    c.myTeam=c.getActiveTeamAt(1);
    expect(coach(c).xp==55 && club(c,*c.myTeam).titles.empty(),"Las habilidades siguen al DT y los títulos al club.");
    c.activeHumanManagerIndex=1;
    expect(coach(c).xp==0,"Separar perfiles de entrenadores.");
}

void testClubPersistence() {
    using namespace club_management;
    ClubScenario game;
    auto& c=game.c;
    configureStadium(c,"Estadio \"El Cóndor\" | Sur",2);
    press(c,false,Answer::Challenge);
    talk(c,6,Topic::Promise);
    game.play();
    champion(c,c.myTeam->name,"Copa");
    c.currentDate={2026,2,1};
    closeMonth(c);
    game.play();
    expect(improve(c,0).ok,"Debe haber un punto para asignar.");
    const auto rows=saveRows(c.management);
    c.saveFile=processScopedTestPath("saves/test_club_management.txt");
    expect(c.saveCareer(),"Guardar la gestión con premios, promesas y nuevas candidaturas.");
    Career loaded;
    loaded.saveFile=c.saveFile;
    expect(loaded.loadCareer() && saveRows(loaded.management)==rows,"Recuperar la gestión completa en una partida real.");
    std::remove(c.saveFile.c_str());
}

void testLiveKickoffs() {
    using namespace footballito_calendar;
    set<string> slots;
    for (int week=1;week<=4;++week) slots.insert(hourLabel(kickoff(1,week,"Club local")));
    expect(slots==set<string>{"12:00","15:30","18:00","20:30"},"Rotar los cuatro turnos de liga.");
    match_day::Fixture match{"A","B","liga",2,0,{{26,MatchEventType::Goal,false}},930};
    expect(match.minuteAt(720,44)<0 && match.at(match.minuteAt(1080,1)).home==2 &&
           match.at(match.minuteAt(930,25)).home==0 && match.at(match.minuteAt(930,26)).home==1,
           "Los resultados dependen de la hora, sin adelantar los goles del mismo turno.");
}

void testLiveAllowance() {
    MatchTimeline t;
    const auto add=[&](int minute,MatchEventType type) {
        MatchEvent event;
        event.minute=minute; event.type=type;
        t.events.push_back(event);
    };
    add(30,MatchEventType::Goal);
    add(41,MatchEventType::Injury);
    add(53,MatchEventType::Goal);
    add(77,MatchEventType::Substitution);
    add(77,MatchEventType::Substitution);
    expect(match_live::allowance(t,45)==2 && match_live::allowance(t,90)==2 &&
           matchClock(90,3)=="90+3'","Cada mitad cuenta sus interrupciones.");
    for(int i=0;i<12;++i) add(88,MatchEventType::Injury);
    expect(match_live::allowance(t,90)==8 && match_live::allowance(t,45)==2,"Límite por mitad.");
}

void testLiveTalks() {
    TeamMatchSnapshot a,b,c;
    match_live::applyTalk(match_engine::TeamTalk::Encourage,-1,a);
    match_live::applyTalk(match_engine::TeamTalk::Praise,1,b);
    match_live::applyTalk(match_engine::TeamTalk::Demand,0,c);
    expect(a.moraleFactor>1 && b.defensiveShape>0 && b.pressResistance>0 &&
           c.attackPower>0 && c.defensePower<0,"La charla modifica el segundo tiempo según la opción.");
}

void testLiveWeather() {
    for (int roll : {0,50,90}) {
        MatchContext context;
        context.weather="Despejado";
        TeamMatchSnapshot team;
        match_live::changeWeather(context,roll);
        match_live::conditions(context,team);
        expect(context.weatherModifier<1 && (roll==0 ? team.lineBreakThreat<0 :
               roll==50 ? team.pressResistance<0 : team.fatigueFactor<1),
               "El viento, la lluvia y el calor afectan aspectos distintos del juego.");
        match_live::changeWeather(context,99);
        expect(context.weather=="Despejado" && context.weatherModifier==1.,"El tiempo vuelve a despejarse.");
    }
}

void testLiveMinutes() {
    using namespace match_engine;
    CareerRuntimeContext runtime=currentCareerRuntimeContext();
    runtime.presentation=WeekSimulationPresentation::MatchCenter;
    runtime.liveMatchState=[](const string&,const string&,const InteractiveMatchState&){};
    ScopedCareerRuntimeContext scope(runtime);
    setRandomSeed(128);
    const auto a=makeTeam("Local","primera division",71,3,3,"Balanced","Equilibrado");
    const auto b=makeTeam("Visita","primera division",69,3,3,"Balanced","Equilibrado");
    int extraGoals=0;
    for(int seed=1;seed<=40;++seed) {
        setRandomSeed(seed);
        int regular=0,pauses=0,lastStop=0,changes=0,extra=0;
        string weather;
        auto sim=simulateInteractive(a,b,true,[&](const InteractiveMatchState& s){
            ManagerDecision d;
            if (s.addedMinute==0) expect(++regular==s.minute,"Sin saltos en el reloj.");
            else ++extra;
            if (s.stoppage) lastStop=s.minute;
            expect(s.minute-lastStop<3,"Siempre hay un saque o una interrupción para dar órdenes.");
            if (s.halftime()) {
                ++pauses;
                d.teamTalk=TeamTalk::Encourage;
                weather=s.weather;
            }
            if (s.minute==46) expect(!weather.empty() && s.weather!=weather,"El clima evoluciona.");
            if (s.stoppage && changes==0 && s.activeXi.size()>=4 && s.availableBench.size()>=4) {
                changes=s.minute;
                d.type=ManagerDecisionType::Substitute;
                d.playerOutIndex=s.activeXi[1]; d.playerInIndex=s.availableBench[0];
                for(int i=1;i<4;++i) d.additionalChanges.emplace_back(s.activeXi[i+1],s.availableBench[i]);
            }
            return d;
        });
        int batch=0,goals=0;
        for(const auto& e:sim.result.timeline.events) {
            if (e.type==MatchEventType::Goal) {++goals; if (e.addedMinute) ++extraGoals;}
            if (e.minute==changes && e.teamName==a.name && e.type==MatchEventType::Substitution) ++batch;
            if (e.addedMinute) expect(e.minute==45 || e.minute==90,"Descuento al final de cada tiempo.");
        }
        expect(regular==90 && pauses==1 && extra>=1 && sim.result.timeline.phases.size()==6 &&
               sim.result.timeline.energy.size()==7,"Un descanso, minutos extra y seis tramos de desgaste.");
        expect(batch>=3 && sim.result.homeSubstitutions<=5 &&
               goals==sim.result.homeGoals+sim.result.awayGoals,"Los cambios y goles se contabilizan una sola vez.");
    }
    resetRandomSeed();
    expect(extraGoals>0,"El motor puede generar goles durante el descuento.");
}

void testMatchdayResults() {
    Career career;
    career.currentSeason=1;
    career.currentWeek=1;
    career.currentDate={2026,1,30};
    career.currentDay=5;
    career.divisions.push_back({"primera division","","Primera"});
    career.divisions.push_back({"primera b","","Primera B"});
    for (int i=0;i<32;++i)
        career.allTeams.push_back(makeTeam("Jornada "+to_string(i),i<16 ? "primera division" : "primera b",
                                            70,3,3,"Balanced","Equilibrado"));
    career.setActiveDivision("primera division");
    career.myTeam=career.getActiveTeamAt(0);
    career.schedule={{{0,1},{2,3},{4,5},{6,7},{8,9},{10,11},{12,13},{14,15}}};
    static shared_ptr<const match_day::Round> seen;
    static match_day::Score finalScore;
    seen.reset();
    CareerRuntimeContext runtime=currentCareerRuntimeContext();
    runtime.presentation=WeekSimulationPresentation::MatchCenter;
    runtime.liveMatchState=[](const string&,const string&,const match_engine::InteractiveMatchState& state){
        if (state.minute==90) {
            seen=state.round;
            finalScore={state.homeGoals,state.awayGoals};
            for (const auto& e : state.timelineEventsDetailed) {
                if (!seen) break;
                const bool away=e.teamName==seen->away;
                if (e.type==MatchEventType::YellowCard) ++(away ? finalScore.awayYellows : finalScore.homeYellows);
                if (e.type==MatchEventType::RedCard) ++(away ? finalScore.awayReds : finalScore.homeReds);
            }
        }
    };
    runtime.liveMatchDecision=[](const match_engine::InteractiveMatchState&){return match_engine::ManagerDecision{};};
    ScopedCareerRuntimeContext scope(runtime);
    setRandomSeed(107);
    int delta=0;
    CareerService service(career);
    service.simulateWeekMatches({{0,1},{2,3}}, {},delta);
    resetRandomSeed();
    expect(seen && seen->weekday==5 && seen->games.size()==3 && seen->before.size()==16,
           "El viernes deben aparecer solo el otro duelo local y los dos simultáneos de Primera B.");
    expect(career.worldMatchHistory.size()==4,"Una sola simulación oficial por encuentro.");
    service.simulateBackgroundDivisionWeek("primera b",5,false);
    expect(career.worldMatchHistory.size()==4,"El calendario no debe duplicar los encuentros del visor.");
    for (const auto& game : seen->games) {
        const Team* local=career.findTeamByName(game.home);
        const Team* visitor=career.findTeamByName(game.away);
        const auto* saved=footballito_calendar::leagueResult(career,1,*local,*visitor);
        expect(saved && game.at(90).home==saved->homeGoals && game.at(90).away==saved->awayGoals,
               "Los marcadores en vivo terminan con el resultado guardado.");
    }
    const auto live=seen->tableAt(90,finalScore);
    for (const auto& game : seen->games) {
        if (game.division != seen->division) continue;
        const auto row = find_if(live.begin(),live.end(),[&](const auto& t){return t.club == game.home;});
        expect(row != live.end() && row->played == int(game.kickoff <= seen->kickoff),
               "El último pitazo propio no adelanta la tabla de los turnos siguientes.");
    }
    auto closing = *seen;
    closing.kickoff = 1230;
    const auto standings=closing.tableAt(90,finalScore);
    career.leagueTable.sortTable();
    expect(standings.size()==career.leagueTable.teams.size(),"La tabla debe incluir a todos los clubes.");
    for (size_t i=0;i<standings.size();++i) {
        const Team* t=career.leagueTable.teams[i];
        expect(standings[i].points==t->points && standings[i].club==t->name &&
               standings[i].difference==t->goalsFor-t->goalsAgainst &&
               standings[i].played==t->wins+t->draws+t->losses,
               "La tabla al 90 debe coincidir con los puntos, partidos, desempates y goles oficiales.");
    }
    expect(career.lastMatchCenter.playerRatingLines.size()>=22,"El resumen incluye a los dos onces.");
    const match_day::Fixture delay{"Local","Visita","liga",2,1,
        {{38,MatchEventType::Goal,false},{45,MatchEventType::Goal,true},{72,MatchEventType::Goal,false}}};
    expect(delay.at(37).home==0 && delay.at(38).home==1 && delay.at(44).away==0 &&
           delay.at(45).away==1 && delay.at(71).home==1 && delay.at(72).home==2,
           "No anticipar los goles de otros partidos.");
    seen.reset();
}

void testMatchdayOrders() {
    using namespace match_orders;
    Team home=makeTeam("Local","primera division",70,3,3,"Balanced","Equilibrado");
    Team away=makeTeam("Rival","primera division",70,3,3,"Balanced","Equilibrado");
    const auto setup=match_context::buildMatchSetup(home,away,false,false);
    const int p=setup.home.xi.at(3), rival=setup.away.xi.at(9);
    for (auto duty : {Duty::Normal,Duty::Attack,Duty::Hold,Duty::Mark}) {
        auto a=setup.home, b=setup.away;
        match_management::applyOrders({{p,duty,rival}},home,away,a,b);
        if (duty==Duty::Attack || duty==Duty::Hold)
            expect((a.attackingInvolvement.at(p)>100)==(duty==Duty::Attack) &&
                   a.attackingInvolvement.at(setup.home.xi.at(1))==100,
                   "La orden ofensiva solo modifica la participación del jugador elegido.");
        if (duty==Duty::Mark)
            expect(b.attackingInvolvement.at(rival)<100 && b.attackingInvolvement.at(setup.away.xi.at(1))==100,
                   "La marca reduce las opciones de pase y tiro del rival seleccionado.");
        expect((duty==Duty::Attack)==(a.attackPower>setup.home.attackPower) &&
               (duty==Duty::Hold)==(a.defensePower>setup.home.defensePower) &&
               (duty==Duty::Mark)==(b.attackPower<setup.away.attackPower),
               "Cada orden debe afectar el rendimiento correspondiente.");
    }
    vector<Order> orders;
    match_orders::set(orders,{p,Duty::Attack});
    match_orders::set(orders,{p,Duty::Mark,rival});
    expect(orders.size()==1 && !valid(orders.front(),setup.home.xi,{}) && !valid(orders.front(),{},setup.away.xi),
           "La orden nueva sustituye a la anterior y la marca termina cuando sale cualquiera.");
    MatchTimeline log;
    expect(!match_management::adaptShape(away,30,-1,log) &&
           match_management::adaptShape(away,45,-2,log) && away.formation=="3-4-3" &&
           !match_management::adaptShape(away,75,-1,log) && match_management::adaptShape(away,80,1,log) &&
           away.formation=="5-3-2" && match_management::adaptShape(away,85,0,log) &&
           away.formation=="4-4-2" && log.events.size()==3, "La IA reacciona al marcador sin repetir órdenes.");
    const auto before=home.players[p].individualInstruction;
    setRandomSeed(924);
    const auto sim=match_engine::simulateInteractive(home,away,true,[](const auto& state) {
        match_engine::ManagerDecision d;
        if (state.minute==15) {
            d.playerOrders={{state.activeXi.at(3),Duty::Attack},{-1,Duty::Mark,10000}};
            d.formation="3-5-2";
        }
        return d;
    });
    resetRandomSeed();
    expect(home.players[p].individualInstruction==before &&
           count_if(sim.result.timeline.events.begin(),sim.result.timeline.events.end(),[](const MatchEvent& e) {
               return e.minute==15 && e.description.find("Atacar más")!=string::npos;})==1,
           "El partido registra la orden y respeta los atributos de la plantilla.");
}

void testMatchdayAssistant() {
    Team t=makeTeam("Consejo","primera division",69,3,3,"Balanced","Equilibrado");
    vector<string> names;
    for (const auto& p:t.players) names.push_back(p.name);
    t.players[4].position=t.players[6].position="DEF";
    t.players[5].position="DEL";
    vector<MatchEnergyFrame> frames{{30,{},vector<int>(names.size(),95)}};
    frames[0].away[4]=45;
    player_rating_system::ParticipantRatings ratings;
    MatchEvent booked;
    booked.teamName=t.name;
    booked.playerName=names[4];
    booked.type=MatchEventType::YellowCard;
    booked.minute=41;
    ratings.update({booked});
    const auto tip=match_advice::recommend(t,{4},{5,6},{},frames,ratings,names,true,35);
    expect(tip.outgoing==4 && tip.incoming==6 && !tip.booked && tip.fresh==95,
           "El asistente de visita elige un suplente del mismo puesto y no anticipa tarjetas.");
    expect(match_advice::recommend(t,{4},{5,6},{4},frames,ratings,names,true,42).outgoing<0,
           "Ignorar debe ocultar ese aviso.");
    t.players[6].injured=true;
    const auto warning=match_advice::recommend(t,{4},{5,6},{},frames,ratings,names,true,42);
    expect(warning.booked && warning.incoming<0,"Avisar de la amarilla sin recomendar un lesionado.");
}

void testMatchdayLimits() {
    setRandomSeed(424242);
    const auto a=makeTeam("Cinco Cambios Local","primera division",70,3,3,"Balanced","Equilibrado");
    const auto b=makeTeam("Cinco Cambios Rival","primera division",68,3,3,"Counter","Juego directo");
    for (int seed=0;seed<32;++seed) {
        setRandomSeed(seed==0 ? 424242 : seed);
        const auto sim=match_engine::simulateInteractive(a,b,true,[](const auto& state) {
            match_engine::ManagerDecision d;
            if (!state.activeXi.empty() && !state.availableBench.empty()) {
                d.type=match_engine::ManagerDecisionType::Substitute;
                d.playerInIndex=state.availableBench.front();
                d.playerOutIndex=state.activeXi.front();
            }
            return d;
        });
        expect(sim.result.homeSubstitutions<=5 && sim.result.awaySubstitutions<=5,
               "Una lesión tampoco debe permitir un sexto cambio.");
        for (const auto* list : {&sim.homeParticipants,&sim.awayParticipants}) {
            const auto& side=list==&sim.homeParticipants ? a : b;
            const auto starters=side.getStartingXIIndices();
            const auto bench=side.getBenchIndices(7);
            expect(set<int>(list->begin(),list->end()).size()==list->size() &&
                   all_of(list->begin(),list->end(),[&](int index) {
                       return match_orders::contains(starters,index) || match_orders::contains(bench,index);
                   }),"Solo deben jugar los convocados y nadie puede reingresar.");
        }
        expect(sim.result.report.playerRatingLines.size()==sim.homeParticipants.size()+sim.awayParticipants.size(),
               "Cada participante debe aparecer exactamente una vez en las notas finales.");
    }
    resetRandomSeed();
}

void testMatchEnergyHistory() {
    Team home = makeTeam("Local", "primera division", 70, 4, 4, "Pressing", "Equilibrado");
    Team away = makeTeam("Visita", "primera division", 71, 3, 3, "Balanced", "Equilibrado");
    for (auto& p : home.players) p.fitness = p.stamina;
    for (auto& p : away.players) p.fitness = p.stamina/2;
    setRandomSeed(3401);
    bool checked = false;
    const auto game = match_engine::simulateInteractive(home,away,true,
        [&](const match_engine::InteractiveMatchState& state) {
            if (state.minute==15) {
                const int starter = state.activeXi.at(0);
                const int reserve = state.availableBench.at(0);
                const int rival = state.awayLineup.starters.at(0);
                expect(matchEnergyAt(state.energy,false,starter,14)==100 &&
                       matchEnergyAt(state.energy,false,starter,15)<100 &&
                       matchEnergyAt(state.energy,false,reserve,15)==100,
                       "La energía solo baja al completar el tramo y respeta a los suplentes.");
                expect(matchEnergyAt(state.energy,true,rival,0)>=49 && matchEnergyAt(state.energy,true,rival,0)<=50 &&
                       matchEnergyAt(state.energy,true,rival,15)<50 &&
                       matchEnergyAt(state.energy,true,-1,15)==-1,
                       "Las energías de ambos clubes son independientes.");
                checked = true;
            }
            return match_engine::ManagerDecision{};
        });
    resetRandomSeed();
    expect(checked && game.result.timeline.energy.size()==7 && game.result.timeline.energy.back().minute==90 &&
           home.players[0].fitness==home.players[0].stamina, "El visor conserva la energía hasta el minuto 90 sin tocar la plantilla.");
    expect(match_engine::simulate(home,away).result.timeline.energy.empty(),
           "Las simulaciones automáticas no necesitan guardar cuadros de energía.");
}

void testCpuFormationVariety() {
    Career career;
    for (int i=0; i<35; ++i)
        career.allTeams.push_back(makeTeam("Club "+to_string(i),i<17 ? "primera division":"segunda division",
                                           70,3,3,"Balanced","Equilibrado"));
    for (auto& t : career.allTeams) {
        t.formation = "4-4-2";
        t.headCoachStyle = "Equilibrado";
        for (auto& p : t.players) { p.skill=70; p.fitness=70; p.currentForm=65; }
    }
    career.myTeam=&career.allTeams[0];
    career.addHumanManager("DT local",career.myTeam->name,60,true);
    career.addHumanManager("DT visitante",career.allTeams[1].name,60,false);
    career.myTeam->formation="5-3-2";
    career.allTeams[1].formation="3-4-3";
    team_ai::initializeFormations(career);
    team_ai::prepareFormations(career,*career.myTeam,career.allTeams[1]);
    expect(career.myTeam->formation=="5-3-2" && career.allTeams[1].formation=="3-4-3",
           "Los dos entrenadores humanos conservan sus esquemas.");
    set<string> schemes;
    for (size_t i=2; i<career.allTeams.size(); ++i) {
        const auto& t = career.allTeams[i];
        schemes.insert(t.formation);
        expect(formations::findScheme(t.formation) && t.formation==team_ai::chooseFormation(t) &&
               t.getStartingXIIndices().size()==11, "Cada club debe alinear once jugadores con un esquema válido y estable.");
    }
    expect(schemes.size()==5,"Los clubes con planteles similares pueden utilizar los cinco esquemas.");
    Team stronger = *career.myTeam, weaker = *career.myTeam;
    for (auto& p : stronger.players) p.skill = 80;
    for (auto& p : weaker.players) p.skill = 60;
    int adapted = 0;
    for (size_t i=2; i<career.allTeams.size(); ++i) {
        const auto& side = career.allTeams[i];
        const auto defensive = team_ai::chooseFormation(side,&stronger);
        const auto attacking = team_ai::chooseFormation(side,&weaker);
        if (defensive != attacking) ++adapted;
        expect(defensive==team_ai::chooseFormation(side,&stronger),
               "La vista previa debe ser estable con el mismo rival y plantilla.");
    }
    expect(adapted>0,"Los clubes pueden adaptar su formación al nivel del rival.");
    Team& team = career.allTeams[3];
    for (auto& p:team.players) if (p.position=="DEF") p.injured=true;
    const auto plan=team_ai::chooseFormation(team,career.myTeam);
    expect(formations::findScheme(plan)->defenders==3, "Las bajas defensivas favorecen una línea de tres.");
    team_ai::adjustCpuTactics(team,*career.myTeam,career.myTeam);
    expect(team.formation==plan,"El once del partido debe respetar la formación prevista.");
}

#ifdef _WIN32
void testMatchdayMotion() {
    namespace motion=footballito_match_motion_1454q14c;
    match_formation::Teams teams{};
    for (bool second : {false,true}) {
        motion::Players base{};
        for (int i=0;i<22;++i) base[i]=teams[i/11].position(i%11,i>=11,second);
        auto regular=base;
        motion::coordinate(regular,teams,151,second,{},0,{});
        auto marked=base;
        motion::coordinate(marked,teams,151,second,{},0,{{2,match_orders::Duty::Mark,9},
                           {6,match_orders::Duty::Attack},{7,match_orders::Duty::Hold}});
        const auto distance=[](match_formation::Point p,match_formation::Point q){
            return std::hypot((p.x-q.x)*105,(p.y-q.y)*68);
        };
        expect(distance(marked[2],marked[20]) < distance(regular[2],regular[20]) &&
               (marked[6].x>regular[6].x)!=second && (marked[7].x<regular[7].x)!=second,
               "Las órdenes siguen al rival y se invierten al cambiar de lado.");
        expect(std::abs(marked[0].y-0.5)<0.09 && std::abs(marked[11].y-0.5)<0.09 &&
               all_of(marked.begin(),marked.end(),[](const auto& p){return p.x>0 && p.x<1 && p.y>0 && p.y<1;}),
               "Arqueros y desmarques conservan los límites del campo.");
    }
}

void testMatchCardSubstitution() {
    gui_win32::MatchCenterUiState m;
    m.minute=45;
    m.activeXi={0,4,6};
    m.availableBench={9,10};
    m.pitchPicker.team=0;
    m.pitchPicker.player=4;
    expect(gui_win32::canChangeSelectedPlayer(m),"Se puede pedir el cambio de un titular propio.");
    m.userIsHome=false;
    expect(!gui_win32::canChangeSelectedPlayer(m),"Los rivales no admiten sustituciones.");
    m.pitchPicker.team=1;
    expect(gui_win32::canChangeSelectedPlayer(m),"Se puede pedir el cambio al jugar de visita.");
    m.changeQueued=true;
    expect(!gui_win32::canChangeSelectedPlayer(m),"Una sustitución pendiente debe conservarse.");
    m.changeQueued=false;
    m.substitutionsUsed=5;
    expect(!gui_win32::canChangeSelectedPlayer(m),"El acceso de la ficha respeta el límite de cambios.");
    m.substitutionsUsed=0;
    m.minute=90;
    expect(!gui_win32::canChangeSelectedPlayer(m),"No se admiten cambios después del último corte.");
    m.minute=75;
    m.availableBench.clear();
    expect(!gui_win32::canChangeSelectedPlayer(m),"La ficha necesita suplentes disponibles.");
}
#endif

void testLiveFormationDecision() {
    for (bool isHome : {true, false}) {
        Team home = makeTeam("Plan Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
        Team away = makeTeam("Plan Visita", "primera division", 68, 3, 3, "Counter", "Juego directo", 650000);
        home.formation = away.formation = "4-4-2";
        const auto& club = isHome ? home : away;
        int incoming = -1, outgoing = -1;
        bool changed = false, rejected = false, resumed = false;
        setRandomSeed(424242);
        const auto game = match_engine::simulateInteractive(home, away, isHome,
            [&](const match_engine::InteractiveMatchState& state) {
                match_engine::ManagerDecision d;
                const auto& lineup = isHome ? state.homeLineup : state.awayLineup;
                expect(lineup.formation == "4-4-2" && lineup.playerNames.size() == club.players.size() &&
                       lineup.playerNames.at(lineup.starters.back()) == club.players.at(lineup.starters.back()).name,
                       "El visor necesita el once original y los nombres de toda la plantilla.");
                if (state.minute == 15) {
                    d.formation = "3-4-3";
                    d.changeTactics = d.changeInstruction = true;
                    d.tactics = "Offensive";
                    d.instruction = "Por bandas";
                    d.type = match_engine::ManagerDecisionType::Substitute;
                    d.playerOutIndex = outgoing = state.activeXi.back();
                    d.playerInIndex = incoming = state.availableBench.at(0);
                } else if (state.minute == 30) {
                    // Una lesión puede obligar al mismo equipo a hacer otro cambio en el tramo.
                    const auto manualChanges = count_if(state.timelineEventsDetailed.begin(),
                        state.timelineEventsDetailed.end(), [&](const MatchEvent& event) {
                            return event.minute == 15 && event.teamName == club.name &&
                                   event.type == MatchEventType::Substitution &&
                                   event.playerOutIndex == outgoing && event.playerInIndex == incoming;
                        });
                    changed = state.currentFormation == "3-4-3" && state.currentTactics == "Offensive" &&
                              state.currentInstruction == "Por bandas" && manualChanges == 1 &&
                              state.substitutionsUsed >= 1 &&
                              find(state.activeXi.begin(),state.activeXi.end(),incoming) != state.activeXi.end();
                    d.formation = "8-8-8";
                } else if (state.minute == 45) {
                    rejected = state.currentFormation == "3-4-3";
                    d.formation = "5-3-2";
                } else if (state.minute == 60) {
                    resumed = state.currentFormation == "5-3-2";
                }
                return d;
            }, true, false);
        resetRandomSeed();
        int changes = 0;
        for (const auto& event : game.result.timeline.events) {
            if (event.newFormation.empty()) continue;
            if (event.teamName != club.name) {
                expect(event.teamName == (isHome ? away : home).name && event.minute >= 45 &&
                       event.minute < 90 && event.type == MatchEventType::TacticalChange &&
                       formations::findScheme(event.newFormation), "El rival solo puede adaptar su propio esquema.");
                continue;
            }
            ++changes;
            expect(event.teamName == club.name && event.type == MatchEventType::TacticalChange &&
                   ((event.minute == 15 && event.newFormation == "3-4-3") ||
                    (event.minute == 45 && event.newFormation == "5-3-2")),
                   "El cambio de esquema debe corresponder al club y al corte táctico.");
        }
        expect(changed && rejected && resumed && changes==2 && home.formation=="4-4-2" && away.formation=="4-4-2",
               "Las órdenes deben combinarse y regir solo para este encuentro.");
    }
}

void testLiveShotIdentity() {
    Team home = makeTeam("Remate Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
    Team away = makeTeam("Remate Visita", "primera division", 68, 3, 3, "Counter", "Juego directo", 650000);
    setRandomSeed(424242);
    const auto game = match_engine::simulateInteractive(home, away, false,
        [](const match_engine::InteractiveMatchState&) { return match_engine::ManagerDecision{}; });
    resetRandomSeed();
    int shots = 0;
    for (const auto& e : game.result.timeline.events) {
        if (e.type != MatchEventType::Shot && e.type != MatchEventType::BigChance &&
            e.type != MatchEventType::Goal && e.type != MatchEventType::Miss) continue;
        ++shots;
        const auto& club = e.teamName == home.name ? home : away;
        expect(e.shooterIndex>=0 && club.players.at(e.shooterIndex).name==e.playerName &&
               e.assisterIndex!=e.shooterIndex && e.assisterIndex<static_cast<int>(club.players.size()),
               "El rematador debe coincidir con el evento de su club.");
    }
    expect(shots>0, "La prueba debe incluir remates.");
}

void testInteractiveMatchAppliesHumanTacticalChange() {
    Team home = makeTeam("Tactica Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
    Team away = makeTeam("Tactica Rival", "primera division", 68, 3, 3, "Counter", "Juego directo", 650000);

    bool sawOffensiveAtMinute30 = false;

    match_engine::simulateInteractive(
        home,
        away,
        true,
        [&](const match_engine::InteractiveMatchState& state) {
            if (state.minute == 15) {
                match_engine::ManagerDecision decision;
                decision.type = match_engine::ManagerDecisionType::ChangeTactics;
                decision.tactics = "Offensive";
                return decision;
            }

            if (state.minute == 30) {
                sawOffensiveAtMinute30 =
                    state.currentTactics == "Offensive";
            }

            return match_engine::ManagerDecision{};
        },
        true,
        false);

    expect(sawOffensiveAtMinute30,
           "Un cambio tactico humano del minuto 15 debe estar activo en la fase siguiente.");
}

void testInteractiveMatchAppliesHumanInstructionChange() {
    Team home = makeTeam("Instruccion Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
    Team away = makeTeam("Instruccion Rival", "primera division", 68, 3, 3, "Counter", "Juego directo", 650000);

    bool sawDirectPlayAtMinute30 = false;

    match_engine::simulateInteractive(
        home,
        away,
        true,
        [&](const match_engine::InteractiveMatchState& state) {
            if (state.minute == 15) {
                match_engine::ManagerDecision decision;
                decision.type = match_engine::ManagerDecisionType::ChangeInstruction;
                decision.instruction = "Juego directo";
                return decision;
            }

            if (state.minute == 30) {
                sawDirectPlayAtMinute30 =
                    state.currentInstruction == "Juego directo";
            }

            return match_engine::ManagerDecision{};
        },
        true,
        false);

    expect(sawDirectPlayAtMinute30,
           "Una instruccion humana del minuto 15 debe estar activa en la fase siguiente.");
}

void testInteractiveMatchAppliesCombinedHumanAdjustments() {
    Team home = makeTeam(
        "Ajuste Combinado Local",
        "primera division",
        70,
        3,
        3,
        "Balanced",
        "Equilibrado",
        700000);

    Team away = makeTeam(
        "Ajuste Combinado Rival",
        "primera division",
        68,
        3,
        3,
        "Counter",
        "Juego directo",
        650000);

    bool sawCombinedAdjustmentAtMinute30 = false;

    match_engine::simulateInteractive(
        home,
        away,
        true,
        [&](const match_engine::InteractiveMatchState& state) {
            if (state.minute == 15) {
                match_engine::ManagerDecision decision;
                decision.changeTactics = true;
                decision.changeInstruction = true;
                decision.tactics = "Offensive";
                decision.instruction = "Por bandas";
                return decision;
            }

            if (state.minute == 30) {
                sawCombinedAdjustmentAtMinute30 =
                    state.currentTactics == "Offensive" &&
                    state.currentInstruction == "Por bandas";
            }

            return match_engine::ManagerDecision{};
        },
        true,
        false);

    expect(
        sawCombinedAdjustmentAtMinute30,
        "Una decision humana debe poder aplicar mentalidad e instruccion en el mismo corte.");
}
void testInteractiveMatchRecentEventsAreChronological() {
    Team home = makeTeam("Eventos Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
    Team away = makeTeam("Eventos Rival", "primera division", 68, 3, 3, "Counter", "Juego directo", 650000);

    bool sawPreviousHumanDecision = false;
    bool eventsAreChronological = true;

    setRandomSeed(424242);

    match_engine::simulateInteractive(
        home,
        away,
        true,
        [&](const match_engine::InteractiveMatchState& state) {
            int previousMinute = -1;

            for (const string& event : state.recentEvents) {
                const size_t separator = event.find('\'');
                if (separator == string::npos) {
                    eventsAreChronological = false;
                    continue;
                }

                const int eventMinute =
                    stoi(event.substr(0, separator));

                if (eventMinute < previousMinute) {
                    eventsAreChronological = false;
                }

                previousMinute = eventMinute;
            }

            if (state.minute == 15) {
                match_engine::ManagerDecision decision;
                decision.type =
                    match_engine::ManagerDecisionType::ChangeTactics;
                decision.tactics = "Offensive";
                return decision;
            }

            if (state.minute == 30) {
                for (const string& event : state.recentEvents) {
                    if (event.find(
                            "cambia la mentalidad a Offensive") !=
                        string::npos) {
                        sawPreviousHumanDecision = true;
                    }
                }
            }

            return match_engine::ManagerDecision{};
        },
        true,
        false);

    expect(sawPreviousHumanDecision,
           "Los eventos recientes deben conservar la decision humana del corte anterior.");
    expect(eventsAreChronological,
           "Los eventos recientes del Match Center deben estar ordenados por minuto.");
}
void testInteractiveMatchExposesAiSubstitutionToMatchCenter() {
    Team home = makeTeam(
        "Usuario Match Center",
        "primera division",
        70,
        3,
        3,
        "Balanced",
        "Equilibrado",
        700000
    );

    Team away = makeTeam(
        "IA Match Center",
        "primera division",
        68,
        3,
        3,
        "Counter",
        "Juego directo",
        650000
    );

    for (Player& player : away.players) {
        player.fitness = 20;
        player.fatigueLoad = 100;
        player.currentForm = 20;
        ensurePlayerProfile(player, true);
    }

    bool sawAiSubstitutionDetailed = false;
    bool sawAiSubstitutionRecent = false;
    bool sawSaleEntra = false;
    const auto homeXI = home.getStartingXIIndices();
    const auto awayXI = away.getStartingXIIndices();

    setRandomSeed(424242);

    match_engine::simulateInteractive(
        home,
        away,
        true,
        [&](const match_engine::InteractiveMatchState& state) {
            for (const MatchEvent& event :
                 state.timelineEventsDetailed) {

                if (event.type != MatchEventType::Substitution ||
                    event.teamName != away.name) {
                    continue;
                }

                sawAiSubstitutionDetailed = true;
                expect(state.homeLineup.formation == home.formation && state.awayLineup.formation == away.formation &&
                       state.homeLineup.starters == homeXI && state.awayLineup.starters == awayXI,
                       "La cancha debe conservar ambos onces originales al sustituir.");
                expect(event.playerOutIndex >= 0 && event.playerInIndex >= 0 &&
                       away.players.at(event.playerInIndex).name == event.playerName,
                       "El relevo rival debe identificar ambos jugadores sin interpretar comentarios.");

                if (event.description.find("sale") != string::npos &&
                    event.description.find("entra") != string::npos) {
                    sawSaleEntra = true;
                }
            }

            for (const string& event : state.recentEvents) {
                if (event.find(away.name) != string::npos &&
                    event.find("sale") != string::npos &&
                    event.find("entra") != string::npos) {

                    sawAiSubstitutionRecent = true;
                }
            }

            return match_engine::ManagerDecision{};
        },
        true,
        false
    );

    resetRandomSeed();

    expect(sawAiSubstitutionDetailed,
           "El Match Center debe recibir la sustitucion realizada por la IA.");

    expect(sawSaleEntra,
           "La sustitucion IA recibida por el Match Center debe indicar quien sale y quien entra.");

    expect(sawAiSubstitutionRecent,
           "La sustitucion IA debe aparecer tambien entre los eventos recientes del Match Center.");
}
void testInteractiveMatchAppliesManualSubstitution() {
    Team home = makeTeam("Cambio Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
    Team away = makeTeam("Cambio Rival", "primera division", 68, 3, 3, "Counter", "Juego directo", 650000);

    int playerOut = -1;
    int playerIn = -1;
    bool substitutionApplied = false;

    setRandomSeed(424242);

    match_engine::simulateInteractive(
        home,
        away,
        true,
        [&](const match_engine::InteractiveMatchState& state) {
            if (state.minute == 15) {
                expect(!state.activeXi.empty(),
                       "La simulacion interactiva debe exponer el XI activo.");
                expect(!state.availableBench.empty(),
                       "La simulacion interactiva debe exponer jugadores disponibles en el banco.");

                playerOut = state.activeXi.front();
                playerIn = state.availableBench.front();

                match_engine::ManagerDecision decision;
                decision.type = match_engine::ManagerDecisionType::Substitute;
                decision.playerOutIndex = playerOut;
                decision.playerInIndex = playerIn;
                return decision;
            }

            if (state.minute == 30) {
                const bool outgoingStillActive =
                    find(state.activeXi.begin(),
                         state.activeXi.end(),
                         playerOut) != state.activeXi.end();

                const bool incomingIsActive =
                    find(state.activeXi.begin(),
                         state.activeXi.end(),
                         playerIn) != state.activeXi.end();

                const bool hasChange = any_of(state.timelineEventsDetailed.begin(), state.timelineEventsDetailed.end(),
                    [&](const MatchEvent& e) {
                        return e.type == MatchEventType::Substitution && e.teamName == home.name &&
                               e.playerOutIndex == playerOut && e.playerInIndex == playerIn && e.minute == 15;
                    });
                substitutionApplied = hasChange &&
                    !outgoingStillActive &&
                    incomingIsActive &&
                    state.substitutionsUsed == 1;
            }

            return match_engine::ManagerDecision{};
        },
        true,
        false);

    resetRandomSeed();

    expect(substitutionApplied,
           "Una sustitucion manual valida debe modificar el XI y contabilizarse.");
}

void testInteractiveMatchRejectsInvalidSubstitution() {
    Team home = makeTeam("Cambio Invalido Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
    Team away = makeTeam("Cambio Invalido Rival", "primera division", 68, 3, 3, "Counter", "Juego directo", 650000);

    vector<int> originalXi;
    bool invalidSubstitutionRejected = false;

    setRandomSeed(424242);

    match_engine::simulateInteractive(
        home,
        away,
        true,
        [&](const match_engine::InteractiveMatchState& state) {
            if (state.minute == 15) {
                originalXi = state.activeXi;

                expect(state.activeXi.size() >= 2,
                       "El XI activo debe tener jugadores suficientes para probar un cambio invalido.");

                match_engine::ManagerDecision decision;
                decision.type = match_engine::ManagerDecisionType::Substitute;
                decision.playerOutIndex = state.activeXi.front();
                decision.playerInIndex = state.activeXi[1];
                return decision;
            }

            if (state.minute == 30) {
                invalidSubstitutionRejected =
                    state.activeXi == originalXi &&
                    state.substitutionsUsed == 0;
            }

            return match_engine::ManagerDecision{};
        },
        true,
        false);

    resetRandomSeed();

    expect(invalidSubstitutionRejected,
           "Una sustitucion con un jugador que ya esta en cancha debe rechazarse.");
}

void testInteractiveMatchAllowsFiveManualSubstitutions() {
    Team home = makeTeam("Cinco Cambios Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
    Team away = makeTeam("Cinco Cambios Rival", "primera division", 68, 3, 3, "Counter", "Juego directo", 650000);

    setRandomSeed(424242);

    const match_engine::MatchSimulationData data =
        match_engine::simulateInteractive(
            home,
            away,
            true,
            [&](const match_engine::InteractiveMatchState& state) {
                if (state.minute == 15 ||
                    state.minute == 30 ||
                    state.minute == 45 ||
                    state.minute == 60 ||
                    state.minute == 75) {

                    expect(!state.activeXi.empty(),
                           "Debe existir un jugador activo para realizar el cambio.");
                    expect(!state.availableBench.empty(),
                           "Debe existir un jugador disponible en el banco.");

                    match_engine::ManagerDecision decision;
                    decision.type = match_engine::ManagerDecisionType::Substitute;
                    decision.playerOutIndex = state.activeXi.front();
                    decision.playerInIndex = state.availableBench.front();
                    return decision;
                }

                return match_engine::ManagerDecision{};
            },
            true,
            false);

    resetRandomSeed();

    expect(data.result.homeSubstitutions == 5,
           "El Match Center interactivo debe permitir cinco sustituciones manuales.");
}

void testInteractiveMatchRejectsPlayerReentry() {
    Team home = makeTeam("Reingreso Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
    Team away = makeTeam("Reingreso Rival", "primera division", 68, 3, 3, "Counter", "Juego directo", 650000);

    int originalPlayer = -1;
    int replacementPlayer = -1;
    bool reentryRejected = false;

    setRandomSeed(424242);

    match_engine::simulateInteractive(
        home,
        away,
        true,
        [&](const match_engine::InteractiveMatchState& state) {
            if (state.minute == 15) {
                originalPlayer = state.activeXi.front();
                replacementPlayer = state.availableBench.front();

                match_engine::ManagerDecision decision;
                decision.type = match_engine::ManagerDecisionType::Substitute;
                decision.playerOutIndex = originalPlayer;
                decision.playerInIndex = replacementPlayer;
                return decision;
            }

            if (state.minute == 30) {
                const bool originalIsAvailable =
                    find(state.availableBench.begin(),
                         state.availableBench.end(),
                         originalPlayer) != state.availableBench.end();

                expect(!originalIsAvailable,
                       "Un jugador que ya participo no debe volver a aparecer como disponible.");

                match_engine::ManagerDecision decision;
                decision.type = match_engine::ManagerDecisionType::Substitute;
                decision.playerOutIndex = replacementPlayer;
                decision.playerInIndex = originalPlayer;
                return decision;
            }

            if (state.minute == 45) {
                const bool originalIsActive =
                    find(state.activeXi.begin(),
                         state.activeXi.end(),
                         originalPlayer) != state.activeXi.end();

                reentryRejected = !originalIsActive;
            }

            return match_engine::ManagerDecision{};
        },
        true,
        false);

    resetRandomSeed();

    expect(reentryRejected,
           "Un jugador sustituido no debe poder volver a entrar al partido.");
}

void testInteractiveMatchSupportsCareerContext() {
    Career career;
    career.allTeams.push_back(
        makeTeam("Career Interactivo", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 800000));
    career.allTeams.push_back(
        makeTeam("Career Rival", "primera division", 69, 4, 3, "Pressing", "Contra-presion", 760000));

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Career Interactivo");

    expect(career.myTeam != nullptr,
           "La prueba interactiva con carrera necesita un club controlado.");

    Team* rival = career.findTeamByName("Career Rival");

    expect(rival != nullptr,
           "La prueba interactiva con carrera necesita un rival.");

    vector<int> decisionMinutes;

    setRandomSeed(424242);

    const match_engine::MatchSimulationData data =
        match_engine::simulateInteractive(
            *career.myTeam,
            *rival,
            &career,
            true,
            [&](const match_engine::InteractiveMatchState& state) {
                decisionMinutes.push_back(state.minute);
                return match_engine::ManagerDecision{};
            },
            true,
            false);

    resetRandomSeed();

    const vector<int> expectedMinutes = {15, 30, 45, 60, 75};

    expect(decisionMinutes == expectedMinutes,
           "La simulacion interactiva con Career debe conservar los cinco puntos de decision.");
    expect(data.result.timeline.phases.size() == 6,
           "La simulacion interactiva con Career debe conservar las seis fases.");
}

void testPlayerAdvancedStatsAreAccumulated() {
    player_rating_system::LiveRatings ratings;

    MatchEvent shot;
    shot.minute = 10;
    shot.teamName = "Stats Local";
    shot.playerName = "Delantero Stats";
    shot.type = MatchEventType::Shot;
    shot.impact.homeShotsDelta = 1;
    shot.impact.homeShotsOnTargetDelta = 1;
    shot.impact.homeExpectedGoalsDelta = 0.32;
    ratings.applyEvent(shot);

    MatchEvent bigChance;
    bigChance.minute = 20;
    bigChance.teamName = "Stats Local";
    bigChance.playerName = "Delantero Stats";
    bigChance.type = MatchEventType::BigChance;
    bigChance.impact.homeShotsDelta = 1;
    bigChance.impact.homeExpectedGoalsDelta = 0.45;
    ratings.applyEvent(bigChance);

    MatchEvent goal;
    goal.minute = 21;
    goal.teamName = "Stats Local";
    goal.playerName = "Delantero Stats";
    goal.type = MatchEventType::Goal;
    ratings.applyEvent(goal);

    MatchEvent yellow;
    yellow.minute = 35;
    yellow.teamName = "Stats Local";
    yellow.playerName = "Delantero Stats";
    yellow.type = MatchEventType::YellowCard;
    ratings.applyEvent(yellow);

    MatchEvent red;
    red.minute = 70;
    red.teamName = "Stats Local";
    red.playerName = "Delantero Stats";
    red.type = MatchEventType::RedCard;
    ratings.applyEvent(red);

    MatchEvent save;
    save.minute = 50;
    save.teamName = "Stats Rival";
    save.playerName = "Arquero Stats";
    save.type = MatchEventType::Save;
    ratings.applyEvent(save);

    const auto players = ratings.topPlayers(10);
    const auto attacker = std::find_if(players.begin(), players.end(), [](const auto& player) { return player.playerName == "Delantero Stats"; });
    const auto keeper = std::find_if(players.begin(), players.end(), [](const auto& player) { return player.playerName == "Arquero Stats"; });

    expect(attacker != players.end(), "Las estadisticas deben conservar al jugador atacante.");
    expect(keeper != players.end(), "Las estadisticas deben conservar al arquero.");
    expect(attacker->shots == 2, "El atacante debe acumular dos tiros.");
    expect(attacker->shotsOnTarget == 1, "El atacante debe acumular un tiro al arco.");
    expect(attacker->bigChances == 1, "El atacante debe acumular una gran ocasion.");
    expect(attacker->goals == 1, "El atacante debe acumular un gol.");
    expect(attacker->expectedGoals > 0.76 && attacker->expectedGoals < 0.78, "El atacante debe acumular el xG de sus intentos.");
    expect(attacker->yellowCards == 1 && attacker->redCards == 1, "El atacante debe acumular sus tarjetas.");
    expect(keeper->saves == 1, "El arquero debe acumular una atajada.");
    expect(keeper->teamName == "Stats Rival", "La atajada debe pertenecer al equipo del arquero.");
}

void testPlayerOfTheMatchMatchesHighestFinalRating() {
    Team home = makeTeam("Ratings Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000);
    Team away = makeTeam("Ratings Rival", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 650000);

    const MatchSetup setup = match_context::buildMatchSetup(home, away, false, false);
    MatchTimeline timeline;
    MatchStats stats;

    const string oldScoreLeader = home.players[0].name;
    const string liveRatingLeader = home.players[1].name;

    timeline.events.push_back({12, home.name, oldScoreLeader, MatchEventType::Shot, "Remate aislado", {}});
    timeline.events.push_back({18, home.name, liveRatingLeader, MatchEventType::AttackBuildUp, "Construccion de ataque", {}});
    for (int minute = 20; minute < 30; ++minute) {
        timeline.events.push_back({minute, home.name, liveRatingLeader, MatchEventType::Progression, "Progresion con balon", {}});
    }

    const MatchReport report = match_report::buildReport(setup, home, away, timeline, stats);

    expect(!report.playerRatingLines.empty(),
           "El reporte debe producir valoraciones para comparar la figura del partido.");

    const string& highestRatingLine = report.playerRatingLines.front();
    const size_t separator = highestRatingLine.find(" | ");
    expect(separator != string::npos,
           "La primera valoracion debe conservar el formato Jugador | Equipo | Nota.");
    const string highestRatedPlayer = highestRatingLine.substr(0, separator);

    expect(report.playerOfTheMatch == highestRatedPlayer,
           "La figura del partido debe ser exactamente el jugador con la valoracion final mas alta.");
}

void testHighPressRaisesPhaseFatigue() {
    Team highPress = makeTeam("Presion Alta", "primera division", 72, 5, 5, "Pressing", "Contra-presion", 800000);
    Team lowBlock = makeTeam("Bloque Bajo", "primera division", 72, 1, 2, "Defensive", "Pausar juego", 800000);
    Team opponent = makeTeam("Rival Control", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 800000);

    const MatchSetup highSetup = match_context::buildMatchSetup(highPress, opponent, false, false);
    const MatchSetup lowSetup = match_context::buildMatchSetup(lowBlock, opponent, false, false);

    const MatchPhaseEvaluation highEval =
        match_phase::evaluatePhase(highSetup, highPress, opponent, highSetup.home, highSetup.away, 0, 1, 15);
    const MatchPhaseEvaluation lowEval =
        match_phase::evaluatePhase(lowSetup, lowBlock, opponent, lowSetup.home, lowSetup.away, 0, 1, 15);

    expect(highEval.report.homeFatigueGain > lowEval.report.homeFatigueGain,
           "La presion alta debe aumentar el desgaste de fase.");
    expect(highEval.report.intensity > lowEval.report.intensity,
           "La presion alta debe elevar la intensidad del tramo.");
}

void testLowBlockSuppressesChanceQuality() {
    Team home = makeTeam("Control Interior", "primera division", 72, 3, 3, "Balanced", "Equilibrado", 700000);
    Team lowBlock = makeTeam("Muralla", "primera division", 68, 1, 2, "Defensive", "Bloque bajo", 680000);
    Team openGame = makeTeam("Abierto", "primera division", 68, 4, 4, "Offensive", "Por bandas", 680000);

    setRandomSeed(20260320);
    const MatchSetup lowBlockSetup = match_context::buildMatchSetup(home, lowBlock, false, false);
    setRandomSeed(20260320);
    const MatchSetup openSetup = match_context::buildMatchSetup(home, openGame, false, false);

    setRandomSeed(424242);
    const MatchPhaseEvaluation lowBlockEval =
        match_phase::evaluatePhase(lowBlockSetup, home, lowBlock, lowBlockSetup.home, lowBlockSetup.away, 1, 16, 30);
    setRandomSeed(424242);
    const MatchPhaseEvaluation openEval =
        match_phase::evaluatePhase(openSetup, home, openGame, openSetup.home, openSetup.away, 1, 16, 30);
    resetRandomSeed();

    expect(lowBlockEval.report.homeChanceProbability < openEval.report.homeChanceProbability,
           "Un bloque bajo debe recortar la calidad media de las llegadas rivales.");
    expect(lowBlockEval.report.homeDefensiveRisk < openEval.report.homeDefensiveRisk,
           "El local no deberia quedar mas expuesto ante un rival de bloque bajo que ante uno abierto.");
}

void testCompetitionRulesLoadFromCsv() {
    expect(reloadCompetitionConfigs(), "Las reglas de competicion deben poder cargarse desde competition_rules.csv.");
    const string divName1 = "primera division";
    const string divName2 = "tercera division b";
    const CompetitionConfig primera = getCompetitionConfig(divName1);
    const CompetitionConfig terceraB = getCompetitionConfig(divName2);

    expect(primera.baseIncome == 60000, "La Primera Division debe leer ingresos base desde el CSV externo.");
    expect(terceraB.groups.enabled && terceraB.groups.groupSize == 14,
           "La Tercera B debe conservar su configuracion zonal desde el CSV.");
    expect(competitionConfigWarnings().empty(),
           "El archivo de reglas externas no deberia generar advertencias en el escenario base.");
}

void testRuntimeValidationFlagsBrokenLoadedSquad() {
    Career career;
    career.divisions.push_back({"primera division", "data/LigaChilena/primera division", "Primera Division"});

    Team broken("Plantel Roto");
    broken.division = "primera division";
    broken.players.push_back(makePlayer("Duplicado", "DEF", 61, 65, 27, 66, 66));
    broken.players.push_back(makePlayer("Duplicado", "N/A", 60, 64, 28, 64, 64));
    broken.players.push_back(makePlayer("Sin Arquero", "MED", 62, 68, 23, 71, 71));
    career.allTeams.push_back(broken);

    const RuntimeValidationSummary summary = validateLoadedCareerData(career, 8);
    expect(!summary.ok, "La validacion en carga debe fallar con planteles estructuralmente invalidos.");
    expect(summary.errorCount >= 2, "La validacion en carga debe contar errores de duplicados y posiciones invalidas.");
}

void testStartupValidationSummaryExposesExternalAudit() {
    const StartupValidationSummary summary = buildStartupValidationSummary(3, true);
    const DataValidationReport report = buildRosterDataValidationReport();

    expect(summary.errorCount == report.errorCount,
           "La validacion de arranque debe reflejar el mismo conteo de errores que la auditoria profunda.");
    expect(summary.warningCount == report.warningCount,
           "La validacion de arranque debe reflejar el mismo conteo de advertencias que la auditoria profunda.");
    expect(!summary.lines.empty(), "La validacion de arranque debe devolver un resumen legible.");
    if (report.errorCount > 0) {
        expect(!summary.ok, "La validacion de arranque no puede marcarse sana si la base externa tiene errores.");
    }
}

void testCompetitionGroupTableScopesActiveGroup() {
    // FOOTBALLITO_SEGUNDA_TESTS_1443
    // Tercera B mantiene grupos Norte y Sur.
    Career grouped;

    for (int i = 0; i < 28; ++i) {
        const bool north = i < 14;
        const string name =
            string(north ? "Norte " : "Sur ") +
            to_string((i % 14) + 1);

        grouped.allTeams.push_back(
            makeTeam(
                name, "tercera division b",
                62, 3, 3, "Balanced", "Equilibrado"
            )
        );

        grouped.allTeams.back().points =
            north ? (40 - i) : (50 - (i - 14));
    }

    grouped.setActiveDivision("tercera division b");
    grouped.myTeam = grouped.getActiveTeamAt(0);

    expect(grouped.myTeam != nullptr,
           "Tercera B debe conservar el equipo dirigido.");

    expect(grouped.usesGroupFormat(),
           "Tercera B debe mantener sus grupos regionales.");

    const LeagueTable northTable =
        buildCompetitionGroupTable(grouped, true);

    // FOOTBALLITO_TERCERA_B_ZONAS_1449
    const LeagueTable southTable =
        buildCompetitionGroupTable(grouped, false);

    expect(northTable.title == "Zona Norte" &&
               southTable.title == "Zona Sur",
           "Tercera B debe mostrar Zona Norte y Zona Sur.");

    expect(southTable.teams.size() == 14,
           "Tercera B Sur debe conservar 14 clubes.");

    expect(northTable.teams.size() == 14,
           "Tercera B Norte debe tener 14 equipos.");

    expect(!northTable.teams.empty() &&
               northTable.teams.front()->name == "Norte 1",
           "La tabla Norte debe ordenarse por rendimiento.");

    const LeagueTable relevantGrouped =
        buildRelevantCompetitionTable(grouped);

    expect(relevantGrouped.teams.size() == 14 &&
               relevantGrouped.teams.front()->name == "Norte 1",
           "El club de Tercera B debe consultar su grupo.");

    const CareerState groupedState =
        CareerState::fromCareer(grouped);

    expect(groupedState.activeTeamCount == 28,
           "Tercera B debe conservar sus 28 equipos.");

    expect(groupedState.usesGroupFormat(),
           "CareerState debe reconocer los grupos de Tercera B.");

    // Segunda Division Profesional es una sola liga.
    Career single;

    for (int i = 0; i < 14; ++i) {
        const string name = i == 0
            ? "Segunda Lider"
            : "Segunda Club " + to_string(i + 1);

        single.allTeams.push_back(
            makeTeam(
                name, "segunda division",
                62, 3, 3, "Balanced", "Equilibrado"
            )
        );

        single.allTeams.back().points = 60 - i;
    }

    single.setActiveDivision("segunda division");
    single.myTeam = single.getActiveTeamAt(0);

    expect(single.myTeam != nullptr,
           "Segunda debe conservar el equipo dirigido.");

    expect(!single.usesGroupFormat(),
           "Segunda Profesional no debe usar Norte ni Sur.");

    expect(single.groupNorthIdx.empty() &&
               single.groupSouthIdx.empty(),
           "Segunda no debe construir indices de grupos.");

    const LeagueTable singleTable =
        buildRelevantCompetitionTable(single);

    expect(singleTable.teams.size() == 14,
           "La tabla unica de Segunda debe tener 14 equipos.");

    expect(!singleTable.teams.empty() &&
               singleTable.teams.front()->name == "Segunda Lider",
           "La tabla unica debe ordenar a los 14 clubes.");

    const CareerState singleState =
        CareerState::fromCareer(single);

    expect(singleState.activeTeamCount == 14,
           "CareerState debe reconocer los 14 equipos de Segunda.");

    expect(!singleState.usesGroupFormat(),
           "CareerState no debe dividir Segunda en grupos.");
}

void testTeamRepositoryResolvesStableIds() {
    Career career;
    career.allTeams.clear();

    career.allTeams.emplace_back("Repo Norte");
    career.allTeams.back().division = "primera division";
    career.allTeams.emplace_back("Repo Sur");
    career.allTeams.back().division = "primera division";
    career.refreshActiveDivisionTeamLinks("primera division");
    career.myTeam = career.findTeamByName("Repo Sur");
    career.currentSeason = 2;
    career.currentWeek = 7;

    TeamRepository repository(career);
    const TeamId firstId = repository.getTeamIdByName("Repo Norte");
    const TeamId managedId = repository.getTeamIdFor(career.myTeam);

    expect(firstId != kInvalidTeamId, "TeamRepository debe resolver IDs por nombre.");
    expect(repository.getTeamById(firstId) == &career.allTeams[0], "TeamId debe apuntar al equipo correcto.");
    expect(repository.getActiveTeamByScheduleIndex(1) == career.myTeam,
           "El acceso por indice de calendario debe validar y devolver el equipo activo.");
    expect(managedId == career.getActiveTeamIdAt(1), "Career debe exponer IDs seguros para equipos activos.");
    expect(career.hasSyncedActiveTeamIds(),
           "Career debe mantener una lista paralela de IDs activos.");
    expect(career.leagueTable.teams.size() == 2 && career.leagueTable.teams[1] == career.myTeam,
           "La tabla activa debe reconstruirse desde el acceso seguro de equipos activos.");

    CareerState snapshot = CareerState::fromCareer(career);
    expect(snapshot.currentSeason == 2 && snapshot.currentWeek == 7,
           "CareerState debe capturar temporada y semana desde Career.");
    expect(snapshot.activeDivision == "primera division", "CareerState debe capturar la division activa.");
    expect(snapshot.activeTeamCount == 2, "CareerState debe capturar el conteo de equipos activos.");

    career.allTeams.emplace_back("Repo Reserva");
    career.allTeams.back().division = "primera division";
    career.activeTeams.push_back(&career.allTeams[2]);
    expect(!career.hasSyncedActiveTeamIds(), "El test conserva IDs desactualizados para cubrir fallback legacy.");
    expect(career.getActiveTeamCount() == 3,
           "Career debe caer a activeTeams si activeTeamIds queda desincronizado.");
    expect(career.getActiveTeamAt(2) == &career.allTeams[2],
           "El acceso activo debe resolver el equipo agregado aunque falte sincronizar IDs.");
    expect(career.getActiveTeamIdAt(2) == career.getTeamIdFor(&career.allTeams[2]),
           "El acceso por ID debe caer al puntero legacy cuando la lista paralela esta desfasada.");
    career.refreshActiveDivisionTeamLinks("primera division");
    expect(career.hasSyncedActiveTeamIds() && career.leagueTable.teams.size() == 3,
           "Career debe poder relinkear la division activa y reconstruir IDs/tabla sin rehacer calendario.");
    expect(career.activeDivision == "primera division",
           "El relink activo debe fijar la division canonica desde el parametro recibido.");
    expect(find(career.leagueTable.teams.begin(), career.leagueTable.teams.end(), &career.allTeams[2]) != career.leagueTable.teams.end(),
           "El relink activo debe mantener al equipo agregado dentro de la tabla reconstruida.");
}

void testCareerServiceWrapperProducesGameplayOutputs() {
    Career career;
    career.currentSeason = 1;
    career.currentWeek = 5;
    career.allTeams.push_back(makeTeam("Servicio FC", "primera division", 66, 3, 3, "Balanced", "Equilibrado"));
    career.allTeams.push_back(makeTeam("Servicio Rival", "primera division", 64, 2, 3, "Defensive", "Pausar juego"));
    career.refreshActiveDivisionTeamLinks("primera division");
    career.myTeam = career.getActiveTeamAt(0);
    career.boardConfidence = 42;
    career.myTeam->assistantCoach = 42;
    career.myTeam->fitnessCoach = 39;
    career.myTeam->performanceAnalyst = 38;
    career.myTeam->players[0].injured = true;
    career.myTeam->players[0].injuryWeeks = 2;
    for (size_t i = 1; i <= 3; ++i) {
        career.myTeam->players[i].fitness = 48;
    }
    career.myTeam->players[4].contractWeeks = 4;

    CareerService service(career);
    service.dispatchStaffBriefing();
    service.addSquadAlerts();
    service.generateWeeklyNarrative();

    const string inbox = joinLines(career.managerInbox);
    expect(inbox.find("Staff") != string::npos || inbox.find("Plantel") != string::npos,
           "CareerService debe escribir alertas reales en el inbox compilado.");
    expect(inbox.find("Contratos") != string::npos,
           "CareerService debe traducir renovaciones urgentes a alerta de directiva.");
    expect(!career.newsFeed.empty(), "CareerService debe generar narrativa semanal real.");

    // Force an urgent medical recommendation to test weekly staff communications.
    career.myTeam->players[1].injured = true;
    career.myTeam->players[2].injured = true;
    career.myTeam->players[3].injured = true;

    const size_t inboxBeforeBriefing = career.managerInbox.size();
    const size_t newsBeforeBriefing = career.newsFeed.size();

    service.dispatchWeeklyStaffBriefing();

    expect(career.managerInbox.size() == inboxBeforeBriefing + 3,
           "El briefing semanal debe agregar dos mensajes Staff y un Resumen medico.");
    expect(career.managerInbox[inboxBeforeBriefing].find("[Staff]") == 0 &&
               career.managerInbox[inboxBeforeBriefing + 1].find("[Staff]") == 0 &&
               career.managerInbox[inboxBeforeBriefing + 2].find("[Resumen]") == 0,
           "El briefing semanal debe conservar los canales Staff y Resumen.");
    expect(career.newsFeed.size() == newsBeforeBriefing + 1,
           "El briefing semanal urgente debe generar una noticia del staff.");

    // Exercise physical, offensive and contractual weekly squad news.
    career.currentWeek = 12;
    for (auto& player : career.myTeam->players) {
        player.fitness = 20;
        player.matchesPlayed = 6;
        player.goals = 0;
    }
    for (size_t i = 0; i < 2; ++i) {
        career.myTeam->players[i].promisedRole = "Titular";
        career.myTeam->players[i].startsThisSeason = 0;
    }

    const size_t newsBeforeSquadAlerts = career.newsFeed.size();
    service.addWeeklySquadNewsAlerts();

    expect(career.newsFeed.size() == newsBeforeSquadAlerts + 3,
           "Las alertas semanales deben generar tres noticias del plantel.");
    expect(career.newsFeed[newsBeforeSquadAlerts].find("Alerta fisica:") != string::npos,
           "Debe generarse una alerta fisica.");
    expect(career.newsFeed[newsBeforeSquadAlerts + 1].find("Alerta ofensiva:") != string::npos,
           "Debe generarse una alerta ofensiva.");
    expect(career.newsFeed[newsBeforeSquadAlerts + 2].find("Alerta de vestuario:") != string::npos,
           "Debe generarse una alerta de promesas contractuales.");

    // Verify weekly narratives after a win, including squad and contract news.
    career.myTeam->morale = 70;
    career.myTeam->fanBase = 70;

    const size_t newsBeforeNarratives = career.newsFeed.size();
    service.generateWeeklyNarratives(3);

    const string weeklyNarratives = joinLines(career.newsFeed);
    expect(career.newsFeed.size() > newsBeforeNarratives,
           "Las narrativas semanales deben agregar noticias.");
    expect(weeklyNarratives.find("atraviesa un momento de confianza") != string::npos,
           "Una victoria con moral alta debe generar una noticia de confianza.");
    expect(weeklyNarratives.find("La aficion responde con entusiasmo") != string::npos,
           "Una victoria con aficion alta debe generar una noticia de apoyo.");
    expect(weeklyNarratives.find("Contrato al limite:") != string::npos,
           "Las narrativas deben informar sobre contratos proximos a vencer.");

    // Deterministic regression for weekly manager career events.
    career.managerName = "DT Prueba";
    career.managerReputation = 90;
    career.boardExpectedFinish = 2;
    career.myTeam->points = 30;
    career.getActiveTeamAt(1)->points = 0;

    for (size_t i = 0; i < 2; ++i) {
        career.myTeam->players[i].age = 20;
        career.myTeam->players[i].matchesPlayed = 5;
    }

    bool sawInterview = false;
    bool sawYouthRecognition = false;
    bool sawJobRumor = false;

    setRandomSeed(20260929);
    for (int attempt = 0; attempt < 200; ++attempt) {
        service.generateWeeklyManagerCareerEvents();
        for (const auto& item : career.newsFeed) {
            if (item.find("Entrevista:") != string::npos) sawInterview = true;
            if (item.find("Perfil de manager:") != string::npos) sawYouthRecognition = true;
            if (item.find("Rumor de banquillo:") != string::npos) sawJobRumor = true;
        }
    }
    resetRandomSeed();

    expect(sawInterview, "Los eventos del entrenador deben permitir entrevistas.");
    expect(sawYouthRecognition, "Los eventos deben reconocer el trabajo juvenil.");
    expect(sawJobRumor, "Los eventos deben generar rumores de otros clubes.");

    // Regression: weekly manager reputation must respect club status and limits.
    Career noClub;
    noClub.managerReputation = 63;
    CareerService(noClub).updateWeeklyManagerReputation();
    expect(noClub.managerReputation == 63,
           "La reputacion semanal no debe cambiar si el entrenador no tiene club.");

    Career reputationCareer;
    reputationCareer.currentWeek = 5;
    reputationCareer.allTeams.push_back(
        makeTeam("Reputacion Local", "primera division", 66, 3, 3, "Balanced", "Equilibrado"));
    reputationCareer.allTeams.push_back(
        makeTeam("Reputacion Rival", "primera division", 64, 3, 3, "Balanced", "Equilibrado"));
    reputationCareer.refreshActiveDivisionTeamLinks("primera division");
    reputationCareer.myTeam = reputationCareer.getActiveTeamAt(0);
    reputationCareer.managerReputation = 50;
    reputationCareer.boardExpectedFinish = 3;
    reputationCareer.boardConfidence = 55;
    reputationCareer.myTeam->morale = 50;
    reputationCareer.myTeam->goalsFor = 0;

    expect(reputationCareer.currentCompetitiveRank() > 0,
           "El club debe tener una posicion competitiva valida.");

    CareerService reputationService(reputationCareer);
    reputationService.updateWeeklyManagerReputation();

    expect(reputationCareer.managerReputation > 50,
           "Cumplir las expectativas de la directiva debe mejorar la reputacion semanal.");

    reputationCareer.managerReputation = 100;
    reputationService.updateWeeklyManagerReputation();

    expect(reputationCareer.managerReputation == 100,
           "La reputacion semanal no debe superar el maximo de 100.");

    // Regression: weekly manager dismissal and club selection.
    Career dismissalCareer;
    dismissalCareer.managerName = "DT Prueba Despido";
    dismissalCareer.managerReputation = 90;

    dismissalCareer.allTeams.push_back(
        makeTeam("Club Inicial Despido", "primera division", 66, 3, 3, "Balanced", "Equilibrado"));
    dismissalCareer.allTeams.push_back(
        makeTeam("Oferta Despido A", "primera division", 64, 3, 3, "Balanced", "Equilibrado"));
    dismissalCareer.allTeams.push_back(
        makeTeam("Oferta Despido B", "primera division", 62, 3, 3, "Balanced", "Equilibrado"));

    dismissalCareer.refreshActiveDivisionTeamLinks("primera division");
    dismissalCareer.myTeam = dismissalCareer.getActiveTeamAt(0);
    dismissalCareer.boardConfidence = 45;
    dismissalCareer.boardWarningWeeks = 0;

    Team* originalDismissalClub = dismissalCareer.myTeam;
    CareerService dismissalService(dismissalCareer);

    dismissalService.handleWeeklyManagerStatus();

    expect(dismissalCareer.myTeam == originalDismissalClub,
           "No debe despedirse al entrenador cuando la directiva esta conforme.");
    expect(dismissalCareer.newsFeed.empty(),
           "No debe generarse noticia de despido sin motivo.");

    dismissalCareer.boardConfidence = 19;

    static Team* selectedDismissalOffer = nullptr;
    selectedDismissalOffer = nullptr;

    CareerRuntimeContext dismissalRuntime = currentCareerRuntimeContext();
    dismissalRuntime.managerJobSelection =
        +[](const Career&, const vector<Team*>& jobs) -> int {
            if (jobs.size() < 2) return -1;
            selectedDismissalOffer = jobs[1];
            return 1;
        };

    {
        ScopedCareerRuntimeContext dismissalScope(dismissalRuntime);
        dismissalService.handleWeeklyManagerStatus();
    }

    expect(selectedDismissalOffer != nullptr,
           "El despido debe ofrecer al menos dos clubes al entrenador.");
    expect(dismissalCareer.myTeam == selectedDismissalOffer,
           "El cambio de club debe respetar la seleccion del entrenador.");
    expect(dismissalCareer.managerReputation == 82,
           "El despido debe descontar ocho puntos de reputacion.");

    const string dismissalNews = joinLines(dismissalCareer.newsFeed);
    expect(dismissalNews.find("fue despedido") != string::npos,
           "El despido debe registrarse en las noticias.");
    expect(dismissalNews.find("Llega tras un despido reciente.") != string::npos,
           "El nuevo club debe registrar el motivo del cambio.");

    // Regression: a dismissed manager must not retain the old club
    // when the manager becomes unemployed.
    dismissalCareer.myTeam = nullptr;
    dismissalCareer.syncActiveHumanManager();

    expect(dismissalCareer.humanManagers.size() == 1 &&
               dismissalCareer.humanManagers.front().teamName.empty(),
           "Un entrenador sin club debe tener el equipo vacio en su perfil.");

    dismissalCareer.applyActiveHumanManager();

    expect(dismissalCareer.myTeam == nullptr,
           "Recuperar el perfil desempleado no debe reasignar el club anterior.");

    // Regression: rejecting all jobs must not assign the first offer.
    dismissalCareer.myTeam = originalDismissalClub;
    dismissalCareer.syncActiveHumanManager();
    dismissalCareer.boardConfidence = 19;

    dismissalRuntime.managerJobSelection =
        +[](const Career&, const vector<Team*>&) -> int {
            return -1;
        };

    {
        ScopedCareerRuntimeContext rejectionScope(dismissalRuntime);
        dismissalService.handleWeeklyManagerStatus();
    }

    expect(dismissalCareer.myTeam == nullptr,
           "Rechazar todas las ofertas debe dejar al entrenador sin club.");
    expect(!dismissalCareer.humanManagers.empty() &&
               dismissalCareer.humanManagers.front().teamName.empty(),
           "Rechazar las ofertas debe limpiar el club del perfil.");

    dismissalCareer.applyActiveHumanManager();

    expect(dismissalCareer.myTeam == nullptr,
           "El perfil desempleado no debe recuperar automaticamente un equipo.");

    // Regression: the job market must work without a managed club.
    const vector<Team*> unemployedCandidates =
        buildJobMarket(dismissalCareer);

    expect(!unemployedCandidates.empty(),
           "Un entrenador desempleado debe tener destinos potenciales.");

    expect(unemployedCandidates.size() <= 8,
           "El mercado laboral normal debe limitar los destinos disponibles.");

    // Regression: an unemployed manager can accept a new club.
    const ServiceResult invalidUnemployedJob = takeManagerJobService(
        dismissalCareer,
        "__FOOTBALLITO_CLUB_INEXISTENTE__",
        "Prueba de oferta invalida.");

    expect(!invalidUnemployedJob.ok && dismissalCareer.myTeam == nullptr,
           "Una oferta de un club inexistente debe rechazarse sin cambiar la carrera.");

    expect(!dismissalCareer.allTeams.empty(),
           "La prueba de recontratacion necesita clubes disponibles.");

    if (!dismissalCareer.allTeams.empty()) {
        const string newEmploymentClub = dismissalCareer.allTeams.back().name;
        const int unemploymentSeason = dismissalCareer.currentSeason;
        const int unemploymentWeek = dismissalCareer.currentWeek;

        const ServiceResult acceptedUnemployedJob = takeManagerJobService(
            dismissalCareer,
            newEmploymentClub,
            "Contratacion tras periodo sin club.");

        expect(acceptedUnemployedJob.ok &&
                   dismissalCareer.myTeam != nullptr &&
                   dismissalCareer.myTeam->name == newEmploymentClub,
               "Un entrenador desempleado debe poder aceptar un nuevo club.");

        expect(!dismissalCareer.humanManagers.empty() &&
                   dismissalCareer.humanManagers.front().teamName ==
                       newEmploymentClub,
               "La recontratacion debe actualizar el perfil del entrenador.");

        expect(dismissalCareer.currentSeason == unemploymentSeason &&
                   dismissalCareer.currentWeek == unemploymentWeek,
               "Aceptar un nuevo club no debe reiniciar el calendario.");
    }

    // Regression: rejecting and then accepting a later weekly job offer.
    dismissalCareer.myTeam = nullptr;
    dismissalCareer.syncActiveHumanManager();

    // The weekly employment service only requires an active calendar.
    // No real matches or saved careers are used by this test.
    if (dismissalCareer.schedule.empty()) {
        dismissalCareer.schedule.resize(1);
    }

    const int unemployedSeasonBeforeOffers =
        dismissalCareer.currentSeason;
    const int unemployedWeekBeforeOffers =
        dismissalCareer.currentWeek;

    static int unemployedOfferDecisionCalls = 0;
    static Team* acceptedUnemployedOffer = nullptr;

    unemployedOfferDecisionCalls = 0;
    acceptedUnemployedOffer = nullptr;

    CareerRuntimeContext unemployedRuntime =
        currentCareerRuntimeContext();

    unemployedRuntime.managerJobSelection =
        +[](const Career&, const vector<Team*>& jobs) -> int {
            ++unemployedOfferDecisionCalls;

            // Reject the first round.
            if (unemployedOfferDecisionCalls == 1 || jobs.empty()) {
                return -1;
            }

            // Accept the second round.
            acceptedUnemployedOffer = jobs.front();
            return 0;
        };

    {
        ScopedCareerRuntimeContext unemployedScope(
            unemployedRuntime
        );

        dismissalService.handleWeeklyManagerStatus();

        expect(unemployedOfferDecisionCalls == 1,
               "El entrenador desempleado debe recibir nuevas oportunidades.");

        expect(dismissalCareer.myTeam == nullptr &&
                   !dismissalCareer.humanManagers.empty() &&
                   dismissalCareer.humanManagers.front().teamName.empty(),
               "Rechazar una nueva ronda debe mantener al entrenador sin club.");

        dismissalService.handleWeeklyManagerStatus();
    }

    expect(unemployedOfferDecisionCalls == 2,
           "Debe permitirse una segunda ronda de oportunidades laborales.");

    expect(acceptedUnemployedOffer != nullptr &&
               dismissalCareer.myTeam == acceptedUnemployedOffer,
           "Aceptar una oferta posterior debe asignar el club elegido.");

    expect(acceptedUnemployedOffer != nullptr &&
               !dismissalCareer.humanManagers.empty() &&
               dismissalCareer.humanManagers.front().teamName ==
                   acceptedUnemployedOffer->name,
           "La nueva contratacion debe actualizar el perfil activo.");

    expect(dismissalCareer.currentSeason == unemployedSeasonBeforeOffers &&
               dismissalCareer.currentWeek == unemployedWeekBeforeOffers,
           "Las decisiones laborales no deben reiniciar el calendario.");

    expect(joinLines(dismissalCareer.newsFeed).find(
               "Nuevo empleo tras periodo sin club.") != string::npos,
           "La contratacion posterior debe quedar registrada en las noticias.");

    // Regression: weekday advancement while the manager is unemployed.
    dismissalCareer.myTeam = nullptr;
    dismissalCareer.syncActiveHumanManager();
    dismissalCareer.currentDate = footballito_calendar::Date{2026, 1, 30};
    dismissalCareer.currentDay = 5;

    const int seasonBeforeUnemployedDays = dismissalCareer.currentSeason;
    const int weekBeforeUnemployedDays = dismissalCareer.currentWeek;
    const string managerBeforeUnemployedDays = dismissalCareer.managerName;

    const ServiceResult unemployedSaturday =
        simulateCareerDayService(dismissalCareer);

    expect(unemployedSaturday.ok &&
               dismissalCareer.currentDate.year == 2026 &&
               dismissalCareer.currentDate.month == 1 &&
               dismissalCareer.currentDate.day == 31 &&
               dismissalCareer.currentDay == 6,
           "Un entrenador sin club debe avanzar del viernes al sabado.");

    const ServiceResult unemployedSunday =
        simulateCareerDayService(dismissalCareer);

    expect(unemployedSunday.ok &&
               dismissalCareer.currentDate.year == 2026 &&
               dismissalCareer.currentDate.month == 2 &&
               dismissalCareer.currentDate.day == 1 &&
               dismissalCareer.currentDay == 7,
           "Un entrenador sin club debe avanzar del sabado al domingo.");

    expect(dismissalCareer.myTeam == nullptr &&
               !dismissalCareer.humanManagers.empty() &&
               dismissalCareer.humanManagers.front().teamName.empty(),
           "Avanzar dias desempleado no debe asignar un club.");

    expect(dismissalCareer.managerName == managerBeforeUnemployedDays &&
               dismissalCareer.currentSeason == seasonBeforeUnemployedDays &&
               dismissalCareer.currentWeek == weekBeforeUnemployedDays,
           "Avanzar dias desempleado debe preservar el manager y la semana.");

    // Regression: complete Sunday while unemployed.
    // League fixtures must continue without assigning a club.
    dismissalCareer.schedule.assign(
        12,
        vector<pair<int, int>>{{0, 1}}
    );

    dismissalCareer.currentWeek = 1;
    dismissalCareer.currentDate =
        footballito_calendar::Date{2026, 2, 1};
    dismissalCareer.currentDay = 7;
    dismissalCareer.leagueMatchesPlayedThisWeek = false;

    const int unemployedWeeklySeason =
        dismissalCareer.currentSeason;

    const string unemployedWeeklyManager =
        dismissalCareer.managerName;

    Team* unemployedFixtureHome =
        dismissalCareer.getActiveTeamAt(0);

    expect(unemployedFixtureHome != nullptr,
           "La jornada desempleada necesita un club local valido.");

    const int playedBeforeUnemployedWeek =
        unemployedFixtureHome
            ? unemployedFixtureHome->wins +
              unemployedFixtureHome->draws +
              unemployedFixtureHome->losses
            : 0;

    CareerRuntimeContext unemployedWeekRuntime =
        currentCareerRuntimeContext();

    unemployedWeekRuntime.managerJobSelection =
        +[](const Career&, const vector<Team*>&) -> int {
            return -1;
        };

    ServiceResult unemployedWeeklyCloseResult;

    {
        ScopedCareerRuntimeContext unemployedWeekScope(
            unemployedWeekRuntime
        );

        unemployedWeeklyCloseResult =
            simulateCareerDayService(dismissalCareer);
    }

    expect(unemployedWeeklyCloseResult.ok &&
               dismissalCareer.currentDate.year == 2026 &&
               dismissalCareer.currentDate.month == 2 &&
               dismissalCareer.currentDate.day == 2 &&
               dismissalCareer.currentDay == 1,
           "El domingo desempleado debe cerrarse y avanzar al lunes.");

    expect(dismissalCareer.currentWeek == 2 &&
               dismissalCareer.currentSeason == unemployedWeeklySeason,
           "La jornada sin club debe avanzar una semana sin reiniciar temporada.");

    expect(dismissalCareer.myTeam == nullptr &&
               !dismissalCareer.humanManagers.empty() &&
               dismissalCareer.humanManagers.front().teamName.empty(),
           "Rechazar ofertas durante el cierre semanal debe preservar el desempleo.");

    expect(dismissalCareer.managerName == unemployedWeeklyManager,
           "El cierre semanal sin club debe conservar el nombre del entrenador.");

    expect(unemployedFixtureHome != nullptr &&
               unemployedFixtureHome->wins +
               unemployedFixtureHome->draws +
               unemployedFixtureHome->losses >
                   playedBeforeUnemployedWeek,
           "Los partidos de liga deben seguir disputandose sin club dirigido.");

    expect(!dismissalCareer.leagueMatchesPlayedThisWeek,
           "La nueva semana debe quedar lista para disputar partidos.");
}

void testTransferAppealRefreshesWithSquadAndWeek() {
    Career career;
    career.currentWeek = 1;
    Team buyer = makeTeam("Comprador", "primera b", 67, 3, 3, "Balanced", "Equilibrado");
    const Team seller = makeTeam("Vendedor", "primera division", 72, 3, 3, "Balanced", "Equilibrado");
    for (auto& player : buyer.players) {
        player.chemistry = 60;
        player.happiness = 70;
        player.wantsToLeave = false;
        player.promisedRole.clear();
        player.startsThisSeason = 0;
    }
    buyer.players[0].promisedRole = "Titular";
    buyer.players[1].promisedRole = "Titular";

    auto checkScan = [&](const string& climate, int risks) {
        const auto strategy = ai_transfer_manager::buildClubTransferStrategy(career, buyer);
        const auto snapshot = dressing_room_service::buildSnapshot(buyer, career.currentWeek);
        expect(strategy.appeal.climate == climate && strategy.appeal.climate == snapshot.climate &&
                   strategy.appeal.promiseRiskCount == risks && risks == snapshot.promiseRiskCount &&
                   strategy.appeal.score == clubAppealScore(career, buyer),
               "El mercado debe usar el vestuario y la reputacion vigentes en cada consulta.");
        for (const auto& player : seller.players) {
            for (auto promise : {NegotiationPromise::None, NegotiationPromise::Starter,
                                 NegotiationPromise::Rotation, NegotiationPromise::Prospect}) {
                string scanReason, directReason;
                const bool scan = playerRejectsMove(strategy.appeal, buyer, seller, player, promise, scanReason);
                const bool direct = playerRejectsMove(career, buyer, seller, player, promise, directReason);
                expect(scan == direct && scanReason == directReason,
                       "La evaluacion del mercado debe coincidir con la negociacion individual.");
            }
        }
    };

    checkScan("Estable", 0);
    career.currentWeek = 12;
    checkScan("Estable", 2);
    for (size_t i = 0; i < 4; ++i) buyer.players[i].happiness = 30;
    checkScan("Tenso", 2);
    buyer.players.erase(buyer.players.begin());
    checkScan("Inestable", 1);
}

void testTransferEvaluationPenalizesUnaffordableDeals() {
    Career career;
    career.currentSeason = 4;
    career.managerReputation = 84;

    Team buyer = makeTeam("Club Comprador", "primera division", 66, 3, 3, "Balanced", "Equilibrado", 90000);
    buyer.sponsorWeekly = 60000;
    buyer.debt = 0;
    buyer.fanBase = 42;
    buyer.trainingFacilityLevel = 4;
    buyer.youthFacilityLevel = 3;
    ensureTeamIdentity(buyer);

    Team seller = makeTeam("Club Vendedor", "primera division", 74, 3, 3, "Balanced", "Equilibrado", 900000);
    ensureTeamIdentity(seller);

    ClubTransferStrategy strategy = ai_transfer_manager::buildClubTransferStrategy(career, buyer);

    Player expensiveVeteran = makePlayer("Veterano Caro", "DEL", 81, 82, 27, 71, 72);
    expensiveVeteran.value = 900000;
    expensiveVeteran.releaseClause = 1500000;
    expensiveVeteran.wage = 52000;
    expensiveVeteran.contractWeeks = 88;
    expensiveVeteran.currentForm = 76;

    TransferTarget expensiveTarget =
        ai_transfer_manager::evaluateTarget(career, buyer, seller, expensiveVeteran, strategy);
    expect(!expensiveTarget.availableForLoan, "Un jugador de 27 anos no deberia marcarse como prestable.");
    expect(expensiveTarget.affordabilityScore < 0,
           "Una operacion muy cara debe penalizarse por presupuesto.");

    Player youngProspect = makePlayer("Proyecto Cesion", "MED", 72, 86, 20, 74, 76);
    youngProspect.value = 650000;
    youngProspect.releaseClause = 1200000;
    youngProspect.wage = 9000;
    youngProspect.contractWeeks = 104;
    youngProspect.currentForm = 61;

    TransferTarget loanTarget =
        ai_transfer_manager::evaluateTarget(career, buyer, seller, youngProspect, strategy);
    expect(loanTarget.availableForLoan, "Un juvenil con contrato largo debe quedar disponible para cesion.");
    expect(loanTarget.affordabilityScore > expensiveTarget.affordabilityScore,
           "La IA debe valorar mejor una cesion asumible que una compra imposible.");
}

void testTransferNegotiationBuildsStructuredDeal() {
    Career career;
    career.currentSeason = 5;
    career.managerReputation = 78;

    Team buyer = makeTeam("Comprador Tactico", "primera division", 72, 4, 4, "Pressing", "Contra-presion", 2200000);
    buyer.sponsorWeekly = 140000;
    buyer.fanBase = 72;
    buyer.trainingFacilityLevel = 5;
    buyer.youthFacilityLevel = 4;
    ensureTeamIdentity(buyer);

    Team seller = makeTeam("Vendedor Historico", "primera b", 69, 3, 3, "Balanced", "Equilibrado", 480000);
    seller.fanBase = 18;
    seller.trainingFacilityLevel = 2;
    seller.youthFacilityLevel = 2;
    ensureTeamIdentity(seller);

    Player target = makePlayer("Mediapunta Premium", "MED", 77, 82, 24, 75, 77);
    target.value = 520000;
    target.releaseClause = 900000;
    target.wage = 24000;
    target.contractWeeks = 84;
    target.currentForm = 74;
    target.consistency = 70;
    target.ambition = 68;
    target.professionalism = 73;

    const NegotiationState state = runTransferNegotiation(
        career, buyer, seller, target, NegotiationProfile::Balanced, NegotiationPromise::Starter);

    expect(state.clubAccepted, "La negociacion estructurada debe cerrar el acuerdo con el club en este escenario.");
    expect(state.playerAccepted, "La negociacion estructurada debe cerrar el acuerdo con el jugador en este escenario.");
    expect(state.round >= 5, "La negociacion debe registrar varias rondas de ida y vuelta.");
    expect(state.agreedFee >= state.sellerExpectation * 90 / 100,
           "El fee acordado debe aproximarse a la expectativa del vendedor.");
    expect(state.agreedWage >= target.wage, "El salario acordado no puede empeorar el contrato actual del jugador.");
    expect(!state.roundSummaries.empty(), "La negociacion debe devolver trazabilidad de sus rondas.");
}

void testTransferShortlistRewardsScoutedNeed() {
    Career career;
    career.currentSeason = 3;
    career.managerReputation = 75;

    career.allTeams.push_back(makeTeam("Comprador Scout", "primera division", 64, 3, 3, "Balanced", "Equilibrado", 1800000));
    career.allTeams.push_back(makeTeam("Vendedor A", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("Vendedor B", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 900000));
    Team& buyer = career.allTeams[0];
    Team& sellerA = career.allTeams[1];
    Team& sellerB = career.allTeams[2];
    buyer.players.erase(buyer.players.begin() + 5, buyer.players.begin() + 8);

    Player targetA = makePlayer("Objetivo Scouteado", "MED", 76, 84, 22, 77, 78);
    targetA.value = 420000;
    targetA.releaseClause = 780000;
    targetA.wage = 14000;
    sellerA.addPlayer(targetA);
    career.scoutingShortlist.push_back(sellerA.name + "|" + targetA.name);

    Player targetB = makePlayer("Alternativa", "MED", 75, 80, 25, 74, 75);
    targetB.value = 410000;
    targetB.releaseClause = 760000;
    targetB.wage = 14500;
    sellerB.addPlayer(targetB);

    const vector<TransferTarget> shortlist = transfer_market::buildTransferShortlist(career, buyer, 5);
    expect(!shortlist.empty(), "El mercado debe construir una shortlist para el club comprador.");
    expect(shortlist.front().onShortlist, "Un objetivo ya scouteado debe subir en la prioridad de fichaje.");
}

void testSquadPlannerFlagsUnusedSeniorSaleCandidates() {
    Team team = makeTeam("Plantel Largo", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 650000);

    Player& expendableA = team.players[12];
    expendableA.age = 31;
    expendableA.startsThisSeason = 0;
    expendableA.matchesPlayed = 0;
    expendableA.potential = expendableA.skill + 1;
    expendableA.fitness = 53;
    expendableA.wantsToLeave = true;

    Player& expendableB = team.players[13];
    expendableB.age = 29;
    expendableB.startsThisSeason = 0;
    expendableB.matchesPlayed = 1;
    expendableB.potential = expendableB.skill + 2;
    expendableB.happiness = 42;

    const SquadNeedReport report = ai_squad_planner::analyzeSquad(team);
    expect(report.unusedSeniorPlayers >= 2,
           "La IA de plantilla debe contar veteranos casi sin uso para planificar salidas.");
    expect(report.salePressure >= 1,
           "La IA de plantilla debe generar presion de venta cuando el plantel acumula piezas marginales.");
    expect(find(report.saleCandidates.begin(), report.saleCandidates.end(), expendableA.name) != report.saleCandidates.end(),
           "Un jugador veterano, poco usado y con deseo de salida debe entrar en candidatos de venta.");
}

void testSeasonTransitionAdvancesCareerWithoutUiDependencies() {
    Career career;
    career.currentSeason = 6;
    career.currentWeek = 34;
    career.managerName = "Test Manager";
    career.managerReputation = 70;

    career.allTeams.push_back(makeTeam("Campeon Capital", "primera division", 76, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("Puerto Unido", "primera division", 73, 3, 3, "Balanced", "Equilibrado", 820000));
    career.allTeams.push_back(makeTeam("Valle FC", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 510000));
    career.allTeams.push_back(makeTeam("Mineros del Sur", "primera division", 66, 2, 2, "Defensive", "Pausar juego", 480000));

    career.allTeams.push_back(makeTeam("Ascenso Norte", "primera b", 71, 3, 3, "Balanced", "Equilibrado", 420000));
    career.allTeams.push_back(makeTeam("Ascenso Sur", "primera b", 70, 3, 3, "Balanced", "Equilibrado", 410000));
    career.allTeams.push_back(makeTeam("Primera B Central", "primera b", 64, 2, 2, "Balanced", "Equilibrado", 340000));
    career.allTeams.push_back(makeTeam("Primera B Costa", "primera b", 63, 2, 2, "Balanced", "Equilibrado", 330000));

    career.setActiveDivision("primera division");
    expect(career.getActiveTeamCount() == 4, "La division activa debe cargar el bloque de equipos principal.");

    career.myTeam = career.findTeamByName("Campeon Capital");
    expect(career.myTeam != nullptr, "El equipo del usuario debe existir en el fixture.");

    const vector<int> points = {68, 61, 29, 23};
    for (int i = 0; i < career.getActiveTeamCount(); ++i) {
        Team* activeTeam = career.getActiveTeamAt(i);
        expect(activeTeam != nullptr, "La prueba necesita equipos activos validos.");
        if (!activeTeam) continue;
        activeTeam->points = points[static_cast<size_t>(i)];
        activeTeam->goalsFor = 30 - i * 3;
        activeTeam->goalsAgainst = 12 + i * 4;
        activeTeam->wins = points[static_cast<size_t>(i)] / 3;
    }
    career.leagueTable.sortTable();

    auto& veteran = career.myTeam->players.front();
    veteran.age = 32;
    veteran.matchesPlayed = 23;
    veteran.startsThisSeason = 17;
    veteran.goals = 8;
    veteran.assists = 3;
    veteran.seasonYellowCards = 4;
    veteran.seasonRedCards = 1;
    veteran.contractWeeks = 100;
    const int closingSkill = veteran.skill;
    player_dev::recordWeek(career);
    SeasonTransitionSummary summary = endSeason(career);

    const auto& next = career.myTeam->players.front();
    expect(next.seasonHistory.size() == 1 && next.weeklyProgress.empty() &&
               next.matchesPlayed == 0 && next.startsThisSeason == 0 && next.goals == 0,
           "El cambio de temporada debe archivar el curso y reiniciar solo el progreso semanal y los contadores.");
    const auto& previous = next.seasonHistory.front();
    expect(previous.season == 6 && previous.matches == 23 && previous.starts == 17 &&
               previous.goals == 8 && previous.assists == 3 && previous.yellowCards == 4 &&
               previous.redCards == 1 && previous.skill == closingSkill && next.skill == closingSkill-1,
           "La media de cierre y los totales deben guardarse antes de envejecer al jugador.");

    expect(summary.champion == "Campeon Capital", "La transicion debe reconocer al campeon de la tabla.");
    expect(!summary.lines.empty(), "La transicion de temporada debe devolver un resumen legible.");
    expect(career.currentSeason == 7, "El cierre de temporada debe avanzar el ano de carrera.");
    expect(career.currentWeek == 1, "El cierre de temporada debe reiniciar la semana actual.");
    expect(!career.history.empty(), "El historial de carrera debe registrar la temporada cerrada.");
    expect(career.history.back().champion == "Campeon Capital",
           "El historial debe guardar el campeon del ano que termino.");
    expect(career.activeDivision == career.myTeam->division,
           "Tras la transicion la carrera debe seguir la division real del club usuario.");
    expect(!career.schedule.empty(), "La nueva temporada debe reconstruir su calendario.");
}

void testSimulatedLeagueWeekRoundTripPreservesResults() {
    Career career;
    career.currentSeason = 3;
    career.currentWeek = 1;
    career.managerName = "QA Jornada Persistente";
    career.managerReputation = 70;
    career.cupActive = false;
    career.divisions.push_back({"primera division", "data/LigaChilena/primera division", "Primera Division"});
    career.divisions.push_back({"primera b", "data/LigaChilena/primera b", "Primera B"});

    for (int i = 0; i < 4; ++i) {
        career.allTeams.push_back(makeTeam(
            "QA Jornada Primera " + std::to_string(i + 1),
            "primera division",
            70 - i,
            3, 3,
            "Balanced", "Equilibrado", 600000
        ));
    }

    for (int i = 0; i < 4; ++i) {
        career.allTeams.push_back(makeTeam(
            "QA Jornada B " + std::to_string(i + 1),
            "primera b",
            66 - i,
            3, 3,
            "Balanced", "Equilibrado", 400000
        ));
    }

    career.setActiveDivision("primera division");
    career.myTeam =
        career.findTeamByName("QA Jornada Primera 1");

    expect(career.myTeam != nullptr,
           "La prueba necesita un club del entrenador.");

    expect(career.schedule.size() >= 4,
           "La carrera debe generar varias jornadas.");

    for (auto& team : career.allTeams) {
        for (auto& player : team.players) {
            player.contractWeeks = 104;
            player.wantsToLeave = false;
        }
    }

    // Simular una jornada mediante el motor real.
    {
        CareerRuntimeContext runtime =
            currentCareerRuntimeContext();

        runtime.presentation =
            WeekSimulationPresentation::Compact;

        ScopedCareerRuntimeContext scope(runtime);
        simulateCareerWeek(career);
    }

    int backgroundPlayed = 0;

    for (int i = 0; i < 4; ++i) {
        const string name =
            "QA Jornada B " + std::to_string(i + 1);

        const Team* team = career.findTeamByName(name);

        expect(team != nullptr,
               "No debe desaparecer un club secundario.");

        if (team == nullptr) continue;

        const int played =
            team->wins + team->draws + team->losses;

        expect(played == 1,
               "Cada club secundario debe disputar un partido.");

        backgroundPlayed += played;
    }

    expect(backgroundPlayed == 4,
           "La jornada debe simular los cuatro clubes de Primera B.");

    const string savePath = processScopedTestPath(
        "saves/test_simulated_week_roundtrip.txt"
    );

    career.saveFile = savePath;

    expect(career.saveCareer(),
           "La carrera con resultados simulados debe guardarse.");

    Career loaded;
    loaded.saveFile = savePath;

    expect(loaded.loadCareer(),
           "La carrera simulada debe cargarse.");

    expect(loaded.currentSeason == career.currentSeason,
           "La carga debe conservar la temporada.");

    expect(loaded.currentWeek == career.currentWeek,
           "La carga debe conservar la jornada.");
    expect(loaded.myTeam && !loaded.myTeam->players.empty() &&
               loaded.myTeam->players.front().weeklyProgress.size()==1 &&
               loaded.myTeam->players.front().weeklyProgress.front().week==1,
           "Una semana simulada debe dejar una medicion aun despues de cargar.");

    expect(loaded.allTeams.size() == career.allTeams.size(),
           "La carga debe conservar los ocho clubes.");

    expect(loaded.activeDivision == career.activeDivision,
           "La carga debe conservar la division activa.");

    for (int i = 0; i < 4; ++i) {
        const string name =
            "QA Jornada B " + std::to_string(i + 1);

        const Team* original = career.findTeamByName(name);
        const Team* restored = loaded.findTeamByName(name);

        expect(original != nullptr && restored != nullptr,
               "Los clubes deben existir tras la carga.");

        if (original == nullptr || restored == nullptr) continue;

        expect(restored->wins == original->wins,
               "La carga debe conservar las victorias.");

        expect(restored->draws == original->draws,
               "La carga debe conservar los empates.");

        expect(restored->losses == original->losses,
               "La carga debe conservar las derrotas.");

        expect(restored->points == original->points,
               "La carga debe conservar los puntos.");
    }
}

void testFullSeasonSimulatedFiveDivisions() {
    setRandomSeed(31);

    struct RestoreRandomSeed {
        ~RestoreRandomSeed() { resetRandomSeed(); }
    } restoreRandomSeed;

    Career career;
    career.currentSeason = 12;
    career.currentWeek = 1;
    career.managerName = "QA Temporada Completa";
    career.managerReputation = 70;
    career.cupActive = false;

    const vector<pair<string, int>> divisions = {
        {"primera division", 16},
        {"primera b", 16},
        {"segunda division", 14},
        {"tercera division a", 14},
        {"tercera division b", 28}
    };

    for (const auto& division : divisions) {
        career.divisions.push_back({
            division.first,
            "data/LigaChilena/" + division.first,
            division.first
        });

        for (int i = 0; i < division.second; ++i) {
            career.allTeams.push_back(makeTeam(
                "QA FullSeason " + division.first + " " +
                    std::to_string(i + 1),
                division.first,
                65 + (i % 10),
                3, 3,
                "Balanced", "Equilibrado",
                300000
            ));
        }
    }

    expect(career.allTeams.size() == 88,
           "La prueba necesita 88 clubes ficticios.");

    const string managedClub = "QA FullSeason primera division 1";

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName(managedClub);

    expect(career.myTeam != nullptr,
           "No se encontro el club del entrenador.");

    for (auto& team : career.allTeams) {
        for (auto& player : team.players) {
            player.contractWeeks = 104;
            player.wantsToLeave = false;
        }
    }

    vector<pair<string, string>> firstYearDivisions;

    firstYearDivisions.reserve(career.allTeams.size());

    for (const auto& team : career.allTeams) {
        firstYearDivisions.push_back({
            team.name,
            team.division
        });
    }

    const int originalSeason = career.currentSeason;
    const size_t originalHistory = career.history.size();
    const int totalWeeks =
        static_cast<int>(career.schedule.size());

    expect(totalWeeks == 30,
           "Primera Division debe tener 30 jornadas.");

    CareerRuntimeContext runtime =
        currentCareerRuntimeContext();

    runtime.presentation =
        WeekSimulationPresentation::Compact;

    ScopedCareerRuntimeContext scope(runtime);

    for (int week = 1; week <= totalWeeks; ++week) {
        expect(career.currentSeason == originalSeason,
               "La temporada termino antes de la ultima jornada.");

        expect(career.currentWeek == week,
               "La jornada actual no coincide.");

        expect(!career.schedule.empty(),
               "El calendario desaparecio antes del cierre.");

        simulateCareerWeek(career);
        if (week == 29) {
            const auto verifyRegularDivision =
                [&](const string& divisionId,
                    int expectedClubs,
                    int expectedMatches) {

                const vector<Team*> clubs =
                    career.getDivisionTeams(divisionId);

                expect(
                    static_cast<int>(clubs.size()) == expectedClubs,
                    "Cantidad incorrecta de clubes en " + divisionId
                );

                for (const Team* club : clubs) {
                    const int played =
                        club->wins + club->draws + club->losses;

                    expect(
                        played == expectedMatches,
                        "Calendario incompleto o con partidos extra en " +
                            divisionId + ": " + club->name +
                            " | jugados=" + to_string(played) +
                            " | esperados=" +
                            to_string(expectedMatches)
                    );
                }
            };

            verifyRegularDivision("primera division", 16, 29);
            verifyRegularDivision("primera b", 16, 29);
            verifyRegularDivision("segunda division", 14, 26);
            verifyRegularDivision("tercera division a", 14, 26);

            const vector<Team*> terceraB =
                career.getDivisionTeams("tercera division b");

            expect(
                terceraB.size() == 28,
                "Cantidad incorrecta de clubes de Tercera B."
            );

            for (const Team* club : terceraB) {
                const int played =
                    club->wins + club->draws + club->losses;

                expect(
                    played == 13,
                    "Calendario incorrecto en Tercera B: " +
                        club->name + " | jugados=" +
                        to_string(played) + " | esperados=13"
                );
            }

            std::cout
                << "[FIVE_DIVISION_FIXTURE_PROGRESS]"
                << " primera=29"
                << " primera_b=29"
                << " segunda=26"
                << " tercera_a=26"
                << " tercera_b_norte=13"
                << " tercera_b_sur=13"
                << '\n';
        }

        if (week < totalWeeks) {
            expect(career.currentSeason == originalSeason,
                   "Cambio de temporada anticipado.");

            expect(career.currentWeek == week + 1,
                   "La simulacion no avanzo una jornada.");

            if (week == 1 ||
                week == totalWeeks / 2 ||
                week == totalWeeks - 1) {

                const auto primera =
                    career.getDivisionTeams("primera division");

                expect(primera.size() == 16,
                       "Primera Division perdio clubes.");

                for (const Team* team : primera) {
                    const int played =
                        team->wins + team->draws + team->losses;

                    expect(
                        played == week,
                        "Partidos disputados incorrectos en " +
                            team->name +
                            " | Jornada " +
                            std::to_string(week) +
                            " | Partidos " +
                            std::to_string(played)
                    );

                    expect(team->points >= 0,
                           "Se detectaron puntos negativos.");
                }
            }

            if (week == totalWeeks / 2) {
                for (const auto& division : divisions) {
                    bool hasPlayed = false;

                    for (const Team* team :
                         career.getDivisionTeams(division.first)) {

                        if (team->wins + team->draws +
                            team->losses > 0) {
                            hasPlayed = true;
                            break;
                        }
                    }

                    expect(
                        hasPlayed,
                        "Sin partidos disputados en " +
                            division.first
                    );
                }
            }
        }
    }

    expect(career.currentSeason == originalSeason + 1,
           "No se produjo el cambio automatico de temporada.");

    expect(career.currentWeek == 1,
           "La nueva temporada no comenzo en semana 1.");

    expect(career.history.size() == originalHistory + 1,
           "No se registro el cierre de temporada.");

    expect(career.allTeams.size() == 88,
           "Se perdieron o duplicaron clubes.");

    for (const auto& division : divisions) {
        expect(
            static_cast<int>(
                career.getDivisionTeams(division.first).size()
            ) == division.second,
            "Cantidad incorrecta de clubes en " +
                division.first
        );
    }

    expect(career.myTeam != nullptr &&
               career.myTeam->name == managedClub,
           "No se conservo el club del entrenador.");

    expect(career.activeDivision == career.myTeam->division,
           "La division activa no sigue al entrenador.");

    expect(career.getActiveTeamCount() > 1,
           "La nueva division activa no tiene rivales.");

    expect(!career.schedule.empty(),
           "La siguiente temporada no tiene calendario.");

    const string secondSeasonSavePath = processScopedTestPath(
        "saves/test_full_season_transition_roundtrip.txt"
    );

    career.saveFile = secondSeasonSavePath;

    expect(career.saveCareer(),
           "La temporada completada debe poder guardarse.");

    Career loaded;
    loaded.saveFile = secondSeasonSavePath;

    expect(loaded.loadCareer(),
           "Debe poder cargarse la nueva temporada.");

    expect(loaded.currentSeason == career.currentSeason,
           "La carga no conserva el numero de temporada.");

    expect(loaded.currentWeek == 1,
           "La carrera cargada debe comenzar en semana 1.");

    expect(loaded.history.size() == career.history.size(),
           "La carga no conserva el historial de temporadas.");

    expect(loaded.allTeams.size() == 88,
           "La carga no conserva los 88 clubes.");

    expect(loaded.myTeam != nullptr &&
               loaded.myTeam->name == managedClub,
           "La carga no conserva el equipo del entrenador.");

    expect(loaded.activeDivision == career.activeDivision,
           "La carga no conserva la division activa.");

    expect(!loaded.schedule.empty() &&
               loaded.schedule.size() == career.schedule.size(),
           "La carga no conserva el calendario nuevo.");

    expect(
        firstYearDivisions.size() == loaded.allTeams.size(),
        "La transicion modifico el total de clubes."
    );

    int primeraToPrimeraB = 0;
    int primeraBToPrimera = 0;
    int primeraBToSegunda = 0;
    int segundaToPrimeraB = 0;
    int totalMoved = 0;

    for (const auto& initial : firstYearDivisions) {
        const Team* current =
            loaded.findTeamByName(initial.first);

        expect(
            current != nullptr,
            "Desaparecio un club: " + initial.first
        );

        int originalLevel = -1;
        int currentLevel = -1;

        for (size_t i = 0; i < divisions.size(); ++i) {
            if (divisions[i].first == initial.second) {
                originalLevel = static_cast<int>(i);
            }

            if (divisions[i].first == current->division) {
                currentLevel = static_cast<int>(i);
            }
        }

        expect(
            originalLevel >= 0 && currentLevel >= 0,
            "Division desconocida en " + initial.first
        );

        if (originalLevel != currentLevel) {
            expect(
                originalLevel + 1 == currentLevel ||
                    currentLevel + 1 == originalLevel,
                "Salto irregular de division: " + initial.first
            );

            ++totalMoved;
        }

        if (initial.second == "primera division" &&
            current->division == "primera b") {
            ++primeraToPrimeraB;
        }

        if (initial.second == "primera b" &&
            current->division == "primera division") {
            ++primeraBToPrimera;
        }

        if (initial.second == "primera b" &&
            current->division == "segunda division") {
            ++primeraBToSegunda;
        }

        if (initial.second == "segunda division" &&
            current->division == "primera b") {
            ++segundaToPrimeraB;
        }
    }

    expect(
        primeraToPrimeraB == 2,
        "Se esperaban dos descensos de Primera a Primera B."
    );

    expect(
        primeraBToPrimera == 2,
        "Se esperaban dos ascensos de Primera B a Primera."
    );

    expect(
        primeraBToSegunda == 1,
        "Se esperaba un descenso de Primera B a Segunda."
    );

    expect(
        segundaToPrimeraB == 1,
        "Se esperaba un ascenso de Segunda a Primera B."
    );

    expect(
        totalMoved >= 6,
        "No se registraron todos los movimientos esperados."
    );

    std::cout
        << "[PROMOTION_RELEGATION_FIRST_YEAR]"
        << " primera_down=" << primeraToPrimeraB
        << " primera_b_up=" << primeraBToPrimera
        << " primera_b_down=" << primeraBToSegunda
        << " segunda_up=" << segundaToPrimeraB
        << " total_moved=" << totalMoved
        << '\n';

    const int secondSeason = loaded.currentSeason;

    simulateCareerWeek(loaded);

    expect(loaded.currentSeason == secondSeason,
           "La segunda temporada termino anticipadamente.");

    expect(loaded.currentWeek == 2,
           "La carrera cargada no avanzo a la segunda jornada.");

    for (const Team* team :
         loaded.getDivisionTeams(loaded.activeDivision)) {

        const int played =
            team->wins + team->draws + team->losses;

        expect(played == 1,
               "La segunda temporada no registro correctamente " +
                   team->name);
    }

    const int secondSeasonWeeks =
        static_cast<int>(loaded.schedule.size());

    expect(secondSeasonWeeks >= 2 &&
               secondSeasonWeeks <= 60,
           "La segunda temporada tiene un calendario invalido.");

    const size_t historyAfterFirstSeason =
        loaded.history.size();

    for (int week = 2; week <= secondSeasonWeeks; ++week) {
        expect(loaded.currentSeason == secondSeason,
               "La segunda temporada termino anticipadamente.");

        expect(loaded.currentWeek == week,
               "Jornada inesperada en la segunda temporada.");

        expect(!loaded.schedule.empty(),
               "El calendario desaparecio durante la segunda temporada.");

        simulateCareerWeek(loaded);

        if (week < secondSeasonWeeks) {
            expect(loaded.currentSeason == secondSeason,
                   "Cambio de temporada anticipado.");

            expect(loaded.currentWeek == week + 1,
                   "No se avanzo correctamente la jornada.");

            expect(loaded.allTeams.size() == 88,
                   "Se perdieron clubes durante la segunda temporada.");
        }
    }

    expect(loaded.currentSeason == secondSeason + 1,
           "No se completo automaticamente la segunda temporada.");

    expect(loaded.currentWeek == 1,
           "La tercera temporada no comenzo en semana 1.");

    expect(
        loaded.history.size() == historyAfterFirstSeason + 1,
        "No se registro el cierre de la segunda temporada."
    );

    expect(loaded.allTeams.size() == 88,
           "La segunda transicion modifico el total de clubes.");

    for (const auto& division : divisions) {
        expect(
            static_cast<int>(
                loaded.getDivisionTeams(division.first).size()
            ) == division.second,
            "Cantidad incorrecta de clubes tras dos temporadas en " +
                division.first
        );
    }

    const Team* originalClubAfterTwo =
        loaded.findTeamByName(managedClub);

    expect(originalClubAfterTwo != nullptr,
           "El club original desaparecio tras dos temporadas.");

    expect(loaded.managerName == "QA Temporada Completa",
           "Se perdio la identidad del entrenador.");

    if (loaded.myTeam != nullptr) {
        expect(
            loaded.findTeamByName(loaded.myTeam->name) ==
                loaded.myTeam,
            "El entrenador esta vinculado a un club inexistente."
        );

        expect(
            loaded.activeDivision == loaded.myTeam->division,
            "La division activa no sigue al club actual."
        );
    } else {
        expect(
            !loaded.activeDivision.empty(),
            "La carrera sin club perdio su division visible."
        );
    }

    expect(loaded.getActiveTeamCount() > 1,
           "La tercera temporada no tiene rivales suficientes.");

    expect(!loaded.schedule.empty(),
           "La tercera temporada no tiene calendario.");

    const string saveAfterTwo = processScopedTestPath(
        "saves/test_full_season_two_year_roundtrip.txt"
    );

    loaded.saveFile = saveAfterTwo;

    expect(loaded.saveCareer(),
           "No se pudo guardar la carrera tras dos temporadas.");

    Career restored;
    restored.saveFile = saveAfterTwo;

    expect(restored.loadCareer(),
           "No se pudo cargar la tercera temporada.");

    expect(restored.managerName == loaded.managerName,
           "La carga cambio la identidad del entrenador.");

    expect(restored.currentSeason == loaded.currentSeason &&
               restored.currentWeek == 1,
           "La carga no conserva el inicio de la tercera temporada.");

    expect(restored.history.size() == loaded.history.size(),
           "La carga no conserva el historial de temporadas.");

    expect(restored.allTeams.size() == 88,
           "La carga no conserva los 88 clubes.");

    expect(
        (restored.myTeam == nullptr) ==
            (loaded.myTeam == nullptr),
        "La carga modifico el estado laboral del entrenador."
    );

    if (loaded.myTeam != nullptr &&
        restored.myTeam != nullptr) {
        expect(
            restored.myTeam->name == loaded.myTeam->name,
            "La carga cambio el club del entrenador."
        );
    }

    expect(restored.findTeamByName(managedClub) != nullptr,
           "La carga perdio el club original.");

    expect(!restored.schedule.empty(),
           "La carrera cargada no tiene calendario.");

    std::cout << "[MANAGER_CONTINUITY] state="
              << (restored.myTeam ? "employed" : "unemployed")
              << " | season=" << restored.currentSeason
              << '\n';

    const vector<string> lowerSeasonCases = {
        "segunda division",
        "tercera division a",
        "tercera division b"
    };

    for (const string& targetDivision : lowerSeasonCases) {
        Career lowerCareer;
        lowerCareer.currentSeason = 32;
        lowerCareer.currentWeek = 1;
        lowerCareer.managerName = "QA Divisiones Inferiores";
        lowerCareer.managerReputation = 70;
        lowerCareer.cupActive = false;

        for (const auto& division : divisions) {
            lowerCareer.divisions.push_back({
                division.first,
                "data/LigaChilena/" + division.first,
                division.first
            });

            for (int i = 0; i < division.second; ++i) {
                lowerCareer.allTeams.push_back(makeTeam(
                    "QA Lower " + division.first + " " +
                        std::to_string(i + 1),
                    division.first,
                    65 + (i % 10),
                    3, 3,
                    "Balanced", "Equilibrado",
                    300000
                ));
            }
        }

        expect(
            lowerCareer.allTeams.size() == 88,
            "El escenario inferior no contiene 88 clubes."
        );

        lowerCareer.setActiveDivision(targetDivision);

        const string managedLowerClub =
            "QA Lower " + targetDivision + " 1";

        lowerCareer.myTeam =
            lowerCareer.findTeamByName(managedLowerClub);

        expect(
            lowerCareer.myTeam != nullptr,
            "No se encontro el club de la division inferior."
        );

        for (auto& team : lowerCareer.allTeams) {
            for (auto& player : team.players) {
                player.contractWeeks = 104;
                player.wantsToLeave = false;
            }
        }

        vector<pair<string, string>> originalLowerDivisions;

        for (const auto& team : lowerCareer.allTeams) {
            originalLowerDivisions.push_back({
                team.name, team.division
            });
        }

        const int startingSeason = lowerCareer.currentSeason;
        const int lowerRounds =
            static_cast<int>(lowerCareer.schedule.size());

        expect(
            lowerRounds > 0 && lowerRounds <= 52,
            "Calendario inferior invalido: " + targetDivision
        );

        for (int round = 0; round < lowerRounds; ++round) {
            expect(
                lowerCareer.currentSeason == startingSeason,
                "La temporada inferior termino anticipadamente: " +
                    targetDivision
            );

            simulateCareerWeek(lowerCareer);
        }

        expect(
            lowerCareer.currentSeason == startingSeason + 1,
            "No avanzo la temporada inferior: " + targetDivision
        );

        expect(
            lowerCareer.allTeams.size() == 88,
            "Se perdieron clubes al cerrar " + targetDivision
        );

        for (const auto& initial : originalLowerDivisions) {
            const Team* current =
                lowerCareer.findTeamByName(initial.first);

            expect(
                current != nullptr,
                "Desaparecio el club: " + initial.first
            );

            int oldLevel = -1;
            int newLevel = -1;

            for (size_t i = 0; i < divisions.size(); ++i) {
                if (divisions[i].first == initial.second) {
                    oldLevel = static_cast<int>(i);
                }

                if (divisions[i].first == current->division) {
                    newLevel = static_cast<int>(i);
                }
            }

            expect(
                oldLevel >= 0 && newLevel >= 0,
                "Division desconocida: " + initial.first
            );

            expect(
                oldLevel == newLevel ||
                    oldLevel + 1 == newLevel ||
                    newLevel + 1 == oldLevel,
                "Movimiento irregular: " + initial.first
            );
        }

        const auto movements =
            [&](const string& from, const string& to) {
                int result = 0;

                for (const auto& initial : originalLowerDivisions) {
                    if (initial.second != from) continue;

                    const Team* current =
                        lowerCareer.findTeamByName(initial.first);

                    if (current && current->division == to) {
                        ++result;
                    }
                }

                return result;
            };

        const int segundaToPrimeraB =
            movements("segunda division", "primera b");

        const int primeraBToSegunda =
            movements("primera b", "segunda division");

        const int segundaToTerceraA =
            movements("segunda division", "tercera division a");

        const int terceraAToSegunda =
            movements("tercera division a", "segunda division");

        const int terceraAToTerceraB =
            movements("tercera division a", "tercera division b");

        const int terceraBToTerceraA =
            movements("tercera division b", "tercera division a");

        std::cout
            << "[LOWER_DIVISION_SEASON]"
            << " active=" << targetDivision
            << " rounds=" << lowerRounds
            << " segunda_to_primera_b=" << segundaToPrimeraB
            << " primera_b_to_segunda=" << primeraBToSegunda
            << " segunda_to_tercera_a=" << segundaToTerceraA
            << " tercera_a_to_segunda=" << terceraAToSegunda
            << " tercera_a_to_tercera_b=" << terceraAToTerceraB
            << " tercera_b_to_tercera_a=" << terceraBToTerceraA
            << '\n';

        expect(
            !lowerCareer.history.empty(),
            "No se registro el historial de " + targetDivision
        );

        const auto& lowerRecord = lowerCareer.history.back();

        expect(
            lowerRecord.season == startingSeason &&
                lowerRecord.division == targetDivision,
            "El historial corresponde a otra temporada o division."
        );

        const auto historyContainsName =
            [](const string& text, const string& name) {
                const auto isAlphaNumeric = [](char c) {
                    return (c >= 'A' && c <= 'Z') ||
                           (c >= 'a' && c <= 'z') ||
                           (c >= '0' && c <= '9');
                };

                size_t searchFrom = 0;

                while (true) {
                    size_t at = text.find(name, searchFrom);

                    if (at == string::npos) {
                        return false;
                    }

                    const size_t after = at + name.size();

                    const bool leftOK =
                        at == 0 || !isAlphaNumeric(text[at - 1]);

                    const bool rightOK =
                        after == text.size() ||
                        !isAlphaNumeric(text[after]);

                    if (leftOK && rightOK) {
                        return true;
                    }

                    searchFrom = at + 1;
                }
            };

        int identityPromoted = 0;
        int identityRelegated = 0;
        int identityPlayoffB = 0;

        for (const auto& initial : originalLowerDivisions) {
            const Team* current =
                lowerCareer.findTeamByName(initial.first);

            expect(
                current != nullptr,
                "Club ausente al comprobar historial: " +
                    initial.first
            );

            const bool inPromoted = historyContainsName(
                lowerRecord.promoted, initial.first
            );

            const bool inRelegated = historyContainsName(
                lowerRecord.relegated, initial.first
            );

            expect(
                !(inPromoted && inRelegated),
                "Club registrado simultaneamente como ascendido y "
                "descendido: " + initial.first
            );

            bool expectedPromoted = false;
            bool expectedRelegated = false;

            if (targetDivision == "segunda division") {
                expectedPromoted =
                    initial.second == "segunda division" &&
                    current->division == "primera b";

                expectedRelegated =
                    initial.second == "segunda division" &&
                    current->division == "tercera division a";
            }
            else if (targetDivision == "tercera division a") {
                expectedPromoted =
                    initial.second == "tercera division a" &&
                    current->division == "segunda division";

                expectedRelegated =
                    initial.second == "tercera division a" &&
                    current->division == "tercera division b";

                if (inPromoted &&
                    initial.second == "tercera division b") {
                    expect(
                        current->division == "tercera division a",
                        "Ganador de promocion B no ascendio: " +
                            initial.first
                    );

                    ++identityPlayoffB;
                    expectedPromoted = true;
                }
            }
            else if (targetDivision == "tercera division b") {
                expectedPromoted =
                    initial.second == "tercera division b" &&
                    current->division == "tercera division a";

                expectedRelegated =
                    initial.second == "tercera division a" &&
                    current->division == "tercera division b";
            }

            expect(
                inPromoted == expectedPromoted,
                "Historial de ascensos no coincide para: " +
                    initial.first
            );

            expect(
                inRelegated == expectedRelegated,
                "Historial de descensos no coincide para: " +
                    initial.first
            );

            if (inPromoted) {
                ++identityPromoted;
            }

            if (inRelegated) {
                ++identityRelegated;
            }

            if (inPromoted || inRelegated) {
                std::cout
                    << "[LOWER_IDENTITY_CLUB]"
                    << " active=" << targetDivision
                    << " club=" << initial.first
                    << " from=" << initial.second
                    << " to=" << current->division
                    << " record="
                    << (inPromoted ? "promoted" : "relegated")
                    << '\n';
            }
        }

        const Team* recordedChampion =
            lowerCareer.findTeamByName(lowerRecord.champion);

        expect(
            recordedChampion != nullptr,
            "Campeon ausente en historial: " + targetDivision
        );

        string championOriginalDivision;

        for (const auto& initial : originalLowerDivisions) {
            if (initial.first == lowerRecord.champion) {
                championOriginalDivision = initial.second;
                break;
            }
        }

        expect(
            championOriginalDivision == targetDivision,
            "El campeon no pertenecia a la division activa."
        );

        const string championDestination =
            targetDivision == "segunda division"
                ? "primera b"
                : targetDivision == "tercera division a"
                    ? "segunda division"
                    : "tercera division a";

        expect(
            recordedChampion->division == championDestination,
            "El campeon registrado no ascendio: " +
                lowerRecord.champion
        );

        if (targetDivision == "tercera division a") {
            expect(
                identityPlayoffB == terceraBToTerceraA - 2,
                "No coinciden los ganadores de promocion B "
                "registrados en el historial."
            );
        }

        std::cout
            << "[LOWER_DIVISION_IDENTITY]"
            << " active=" << targetDivision
            << " champion=" << lowerRecord.champion
            << " promoted_recorded=" << identityPromoted
            << " relegated_recorded=" << identityRelegated
            << " playoff_b_recorded=" << identityPlayoffB
            << '\n';
        if (targetDivision == "segunda division") {
            expect(
                segundaToPrimeraB == 1 &&
                    primeraBToSegunda == 1,
                "Intercambio incorrecto Segunda/Primera B."
            );

            expect(
                segundaToTerceraA == 2 &&
                    terceraAToSegunda == 2,
                "Intercambio incorrecto Segunda/Tercera A."
            );
        }

        if (targetDivision == "tercera division a") {
            expect(
                terceraAToSegunda == 2 &&
                    segundaToTerceraA == 2,
                "Intercambio incorrecto Tercera A/Segunda."
            );

            expect(
                terceraAToTerceraB >= 2 &&
                    terceraBToTerceraA >= 2 &&
                    terceraAToTerceraB == terceraBToTerceraA,
                "Intercambio incorrecto Tercera A/Tercera B."
            );
        }

        if (targetDivision == "tercera division b") {
            expect(
                terceraBToTerceraA >= 2 &&
                    terceraAToTerceraB >= 2 &&
                    terceraBToTerceraA == terceraAToTerceraB,
                "Intercambio incorrecto Tercera B/Tercera A."
            );
        }

        for (const auto& division : divisions) {
            expect(
                static_cast<int>(
                    lowerCareer.getDivisionTeams(division.first).size()
                ) == division.second,
                "La cantidad de clubes cambio en " + division.first
            );
        }
    }
    // Q14H.306EH: prueba independiente de clasificaciones conocidas.
    for (const string& active : vector<string>{
             "segunda division",
             "tercera division a"
         }) {
        Career controlledCareer;
        controlledCareer.currentSeason = 41;
        controlledCareer.currentWeek = 1;
        controlledCareer.managerName = "QA Clasificacion Controlada";
        controlledCareer.managerReputation = 70;
        controlledCareer.cupActive = false;

        for (const auto& division : divisions) {
            controlledCareer.divisions.push_back({
                division.first,
                "data/LigaChilena/" + division.first,
                division.first
            });

            for (int i = 0; i < division.second; ++i) {
                Team team = makeTeam(
                    "QA Controlled " + division.first + " " +
                        std::to_string(i + 1),
                    division.first,
                    65 + (i % 10),
                    3, 3,
                    "Balanced", "Equilibrado",
                    300000
                );

                team.points = 90 - i * 5;
                team.wins = 24 - i;
                team.draws = i;
                team.losses = i;
                team.goalsFor = 60 - i;
                team.goalsAgainst = 15 + i;

                controlledCareer.allTeams.push_back(team);
            }
        }

        expect(
            controlledCareer.allTeams.size() == 88,
            "La clasificacion controlada no tiene 88 clubes."
        );

        controlledCareer.setActiveDivision(active);
        controlledCareer.myTeam = nullptr;

        vector<Team*> activeBefore =
            controlledCareer.getDivisionTeams(active);

        expect(
            activeBefore.size() == 14,
            "La categoria controlada no tiene 14 clubes."
        );

        const string prefix = "QA Controlled " + active + " ";

        // En Segunda hay empate en puntos entre 1 y 2.
        // El club 2 tiene mejor diferencia de goles.
        if (active == "segunda division") {
            Team* first = controlledCareer.findTeamByName(
                prefix + "1"
            );

            Team* second = controlledCareer.findTeamByName(
                prefix + "2"
            );

            expect(
                first != nullptr && second != nullptr,
                "No se encontraron los clubes del desempate."
            );

            first->points = 90;
            first->goalsFor = 50;
            first->goalsAgainst = 25;

            second->points = 90;
            second->goalsFor = 65;
            second->goalsAgainst = 20;
        }

        const string expectedChampion =
            active == "segunda division"
                ? prefix + "2"
                : prefix + "1";

        const string expectedRelegated1 = prefix + "13";
        const string expectedRelegated2 = prefix + "14";

        const string higher =
            active == "segunda division"
                ? "primera b"
                : "segunda division";

        const string lower =
            active == "segunda division"
                ? "tercera division a"
                : "tercera division b";

        controlledCareer.leagueTable.sortTable();

        expect(
            !controlledCareer.leagueTable.teams.empty(),
            "La tabla controlada esta vacia."
        );

        expect(
            controlledCareer.leagueTable.teams.front()->name ==
                expectedChampion,
            "El ordenamiento no selecciono al campeon esperado."
        );

        expect(
            controlledCareer.leagueTable.teams[
                controlledCareer.leagueTable.teams.size() - 2
            ]->name == expectedRelegated1,
            "La tabla no tiene al penultimo esperado."
        );

        expect(
            controlledCareer.leagueTable.teams.back()->name ==
                expectedRelegated2,
            "La tabla no tiene al ultimo esperado."
        );

        const int previousSeason =
            controlledCareer.currentSeason;

        SeasonTransitionSummary controlledResult =
            endSeason(controlledCareer);

        expect(
            controlledCareer.currentSeason == previousSeason + 1,
            "No avanzo la temporada controlada."
        );

        expect(
            controlledResult.champion == expectedChampion,
            "El campeon final no coincide con la tabla conocida."
        );

        const Team* championAfter =
            controlledCareer.findTeamByName(expectedChampion);

        const Team* relegated1After =
            controlledCareer.findTeamByName(expectedRelegated1);

        const Team* relegated2After =
            controlledCareer.findTeamByName(expectedRelegated2);

        expect(
            championAfter != nullptr &&
                championAfter->division == higher,
            "El campeon conocido no ascendio correctamente."
        );

        expect(
            relegated1After != nullptr &&
                relegated1After->division == lower,
            "El penultimo conocido no descendio correctamente."
        );

        expect(
            relegated2After != nullptr &&
                relegated2After->division == lower,
            "El ultimo conocido no descendio correctamente."
        );

        expect(
            std::find(
                controlledResult.promotedTeams.begin(),
                controlledResult.promotedTeams.end(),
                expectedChampion
            ) != controlledResult.promotedTeams.end(),
            "El resumen omitio al campeon conocido."
        );

        expect(
            std::find(
                controlledResult.relegatedTeams.begin(),
                controlledResult.relegatedTeams.end(),
                expectedRelegated1
            ) != controlledResult.relegatedTeams.end(),
            "El resumen omitio al penultimo conocido."
        );

        expect(
            std::find(
                controlledResult.relegatedTeams.begin(),
                controlledResult.relegatedTeams.end(),
                expectedRelegated2
            ) != controlledResult.relegatedTeams.end(),
            "El resumen omitio al ultimo conocido."
        );

        expect(
            controlledCareer.allTeams.size() == 88,
            "La transicion controlada perdio clubes."
        );

        std::cout
            << "[CONTROLLED_STANDINGS_IDENTITY]"
            << " active=" << active
            << " champion=" << expectedChampion
            << " relegated_1=" << expectedRelegated1
            << " relegated_2=" << expectedRelegated2
            << " season=" << controlledCareer.currentSeason
            << '\n';
    }
    std::cout << "[FULL_SEASON_TWO_YEAR] completed=2"
              << " | clubs=" << loaded.allTeams.size()
              << " | season=" << loaded.currentSeason
              << '\n';
}

void testFiveDivisionConsecutiveSeasonsPreserveStructure() {
    Career career;
    career.currentSeason = 12;
    career.currentWeek = 34;
    career.managerName = "Five Divisions QA";
    career.managerReputation = 70;

    const vector<pair<string, int>> divisions = {
        {"primera division", 16},
        {"primera b", 16},
        {"segunda division", 14},
        {"tercera division a", 16},
        {"tercera division b", 26}
    };

    int totalExpected = 0;

    for (const auto& division : divisions) {
        for (int i = 0; i < division.second; ++i) {
            const string name =
                "QA FiveDiv " + division.first + " " +
                std::to_string(i + 1);

            career.allTeams.push_back(makeTeam(
                name,
                division.first,
                65 + (i % 10),
                3,
                3,
                "Balanced",
                "Equilibrado",
                300000
            ));
        }

        totalExpected += division.second;
    }

    expect(totalExpected == 88,
           "La prueba debe crear 88 clubes ficticios.");

    expect(static_cast<int>(career.allTeams.size()) == 88,
           "La carrera debe iniciar con 88 clubes.");

    career.setActiveDivision("primera division");

    const string managedClub = "QA FiveDiv primera division 1";

    career.myTeam = career.findTeamByName(managedClub);

    expect(career.myTeam != nullptr,
           "El club del entrenador debe existir.");

    const int firstSeason = career.currentSeason;
    const size_t firstHistorySize = career.history.size();

    for (int year = 0; year < 5; ++year) {
        career.currentWeek = 34;

        const SeasonTransitionSummary summary = endSeason(career);

        expect(
            career.currentSeason == firstSeason + year + 1,
            "La temporada debe avanzar exactamente un ano."
        );

        expect(
            career.currentWeek == 1,
            "La semana debe reiniciarse al cerrar temporada."
        );

        expect(
            career.history.size() ==
                firstHistorySize + static_cast<size_t>(year + 1),
            "Debe agregarse un registro por temporada."
        );

        expect(
            !summary.lines.empty(),
            "Cada cierre debe producir un resumen."
        );

        expect(
            career.allTeams.size() == 88,
            "No deben perderse ni crearse clubes adicionales."
        );

        int divisionTotal = 0;

        for (const auto& division : divisions) {
            const auto teams =
                career.getDivisionTeams(division.first);

            expect(
                static_cast<int>(teams.size()) == division.second,
                "Cantidad incorrecta de clubes en " +
                    division.first
            );

            divisionTotal += static_cast<int>(teams.size());
        }

        expect(
            divisionTotal == 88,
            "Los clubes deben distribuirse entre las cinco divisiones."
        );

        for (const Team& team : career.allTeams) {
            int occurrences = 0;

            for (const Team& candidate : career.allTeams) {
                if (candidate.name == team.name) {
                    ++occurrences;
                }
            }

            expect(
                occurrences == 1,
                "Un club aparece duplicado tras el cambio de temporada."
            );
        }

        expect(
            career.myTeam != nullptr &&
                career.myTeam->name == managedClub,
            "La carrera debe conservar el club del entrenador."
        );

        expect(
            career.activeDivision == career.myTeam->division,
            "La division activa debe seguir al club del entrenador."
        );

        expect(
            !career.schedule.empty(),
            "La nueva temporada debe tener calendario."
        );

        const int activeTeams = career.getActiveTeamCount();

        expect(
            activeTeams > 1,
            "La division activa debe contener equipos."
        );

        for (const auto& round : career.schedule) {
            for (const auto& match : round) {
                expect(
                    match.first >= 0 &&
                    match.second >= 0 &&
                    match.first < activeTeams &&
                    match.second < activeTeams &&
                    match.first != match.second,
                    "El nuevo calendario contiene un partido invalido."
                );
            }
        }
    }
}

void testFiveConsecutiveSeasonTransitionsPreserveCareer() {
    Career career;
    career.currentSeason = 6;
    career.currentWeek = 34;
    career.managerName = "Five Seasons QA";
    career.managerReputation = 70;

    career.divisions.push_back({"primera division", "data/LigaChilena/primera division", "Primera Division"});
    career.divisions.push_back({"primera b", "data/LigaChilena/primera b", "Primera B"});

    career.allTeams.push_back(makeTeam("QA Primera Norte", "primera division", 76, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("QA Primera Sur", "primera division", 73, 3, 3, "Balanced", "Equilibrado", 820000));
    career.allTeams.push_back(makeTeam("QA Primera Costa", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 510000));
    career.allTeams.push_back(makeTeam("QA Primera Valle", "primera division", 66, 2, 2, "Defensive", "Pausar juego", 480000));

    career.allTeams.push_back(makeTeam("QA Ascenso Norte", "primera b", 71, 3, 3, "Balanced", "Equilibrado", 420000));
    career.allTeams.push_back(makeTeam("QA Ascenso Sur", "primera b", 70, 3, 3, "Balanced", "Equilibrado", 410000));
    career.allTeams.push_back(makeTeam("QA Ascenso Costa", "primera b", 64, 2, 2, "Balanced", "Equilibrado", 340000));
    career.allTeams.push_back(makeTeam("QA Ascenso Valle", "primera b", 63, 2, 2, "Balanced", "Equilibrado", 330000));

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("QA Primera Norte");

    expect(career.myTeam != nullptr,
           "La carrera multitemporada necesita un equipo valido.");

    const vector<string> teamNames = {
        "QA Primera Norte", "QA Primera Sur",
        "QA Primera Costa", "QA Primera Valle",
        "QA Ascenso Norte", "QA Ascenso Sur",
        "QA Ascenso Costa", "QA Ascenso Valle"
    };

    const size_t initialTeams = career.allTeams.size();
    const size_t initialHistory = career.history.size();

    // Esta prueba fuerza cierres sucesivos; no simula los partidos.
    for (int seasonIndex = 0; seasonIndex < 5; ++seasonIndex) {
        const int previousSeason = career.currentSeason;
        career.currentWeek = 34;

        const SeasonTransitionSummary summary = endSeason(career);

        expect(career.currentSeason == previousSeason + 1,
               "Cada transicion debe avanzar exactamente una temporada.");

        expect(career.currentWeek == 1,
               "Cada nueva temporada debe comenzar en semana 1.");

        expect(career.history.size() ==
                   initialHistory + static_cast<size_t>(seasonIndex + 1),
               "Cada temporada cerrada debe agregar un registro al historial.");

        const int activeCount = career.getActiveTeamCount();

        expect(!career.schedule.empty() || activeCount < 2,
               "Calendario vacio con dos o mas equipos activos. Division: " +
                   career.activeDivision +
                   " | Equipos: " + std::to_string(activeCount));

        expect(career.allTeams.size() == initialTeams,
               "Las transiciones no deben perder ni duplicar clubes.");

        expect(!summary.lines.empty(),
               "Cada cierre debe producir un resumen de temporada.");

        for (const string& name : teamNames) {
            int occurrences = 0;

            for (const Team& team : career.allTeams) {
                if (team.name == name) {
                    ++occurrences;
                }
            }

            expect(occurrences == 1,
                   "Cada club debe existir exactamente una vez tras el cierre.");
        }

        expect(career.findTeamByName("QA Primera Norte") != nullptr,
               "El club del entrenador debe conservarse entre temporadas.");
    }
}

void testUnemployedCareerSurvivesSeasonEnd() {
    // Regression: an unemployed manager must survive the last
    // Sunday, the season rollover and the following league week.
    Career career;
    career.currentSeason = 6;
    career.currentWeek = 1;
    career.currentDate = footballito_calendar::Date{2026, 2, 1};
    career.currentDay = 7;
    career.managerName = "DT Transicion Laboral Ficticio";
    career.managerReputation = 74;

    for (int i = 0; i < 4; ++i) {
        career.allTeams.push_back(
            makeTeam(
                "Laboral Primera " + to_string(i + 1),
                "primera division",
                73 - i * 2,
                3, 3,
                "Balanced", "Equilibrado",
                700000
            )
        );
    }

    for (int i = 0; i < 4; ++i) {
        career.allTeams.push_back(
            makeTeam(
                "Laboral Ascenso " + to_string(i + 1),
                "primera b",
                69 - i * 2,
                3, 3,
                "Balanced", "Equilibrado",
                500000
            )
        );
    }

    career.setActiveDivision("primera division");
    career.myTeam =
        career.findTeamByName("Laboral Primera 1");

    expect(
        career.myTeam != nullptr &&
        career.getActiveTeamCount() == 4,
        "La prueba necesita una liga ficticia valida."
    );

    career.syncActiveHumanManager();

    career.schedule.assign(
        1,
        vector<pair<int, int>>{{0, 1}, {2, 3}}
    );

    career.myTeam = nullptr;
    career.syncActiveHumanManager();

    const string managerBefore = career.managerName;
    const int seasonBefore = career.currentSeason;
    const size_t historyBefore = career.history.size();

    expect(
        career.activeHumanManagerIndex >= 0 &&
        career.activeHumanManagerIndex <
            static_cast<int>(career.humanManagers.size()) &&
        career.humanManagers[
            static_cast<size_t>(career.activeHumanManagerIndex)
        ].teamName.empty(),
        "El entrenador debe comenzar desempleado."
    );

    CareerRuntimeContext runtime = currentCareerRuntimeContext();

    runtime.managerJobSelection =
        +[](const Career&, const vector<Team*>&) -> int {
            return -1;
        };

    {
        ScopedCareerRuntimeContext scope(runtime);

        const ServiceResult finalSunday =
            simulateCareerDayService(career);

        expect(
            finalSunday.ok,
            "El ultimo domingo debe cerrarse sin club."
        );

        expect(
            career.currentSeason == seasonBefore + 1 &&
            career.currentWeek == 1,
            "El entrenador desempleado debe pasar a la siguiente temporada."
        );

        expect(
            career.currentDate.year == 2026 &&
            career.currentDate.month == 2 &&
            career.currentDate.day == 2 &&
            career.currentDay == 1,
            "El cierre del domingo debe avanzar al lunes."
        );

        expect(
            career.myTeam == nullptr &&
            career.managerName == managerBefore,
            "La nueva temporada no debe asignar un club ni cambiar el manager."
        );

        expect(
            career.activeHumanManagerIndex >= 0 &&
            career.activeHumanManagerIndex <
                static_cast<int>(career.humanManagers.size()) &&
            career.humanManagers[
                static_cast<size_t>(career.activeHumanManagerIndex)
            ].teamName.empty(),
            "El perfil debe seguir desempleado tras el cambio de temporada."
        );

        expect(
            career.activeDivision == "primera division" &&
            career.getActiveTeamCount() > 0 &&
            career.schedule.size() >= 2,
            "La temporada siguiente debe conservar una liga y su calendario."
        );

        expect(
            career.history.size() > historyBefore,
            "El cierre de temporada debe registrar el historial."
        );
        expect(
            career.history.back().club == "Sin club" &&
                career.history.back().finish == 0 &&
                career.history.back().note.find("Entrenador sin club") != string::npos,
            "El historial debe identificar la temporada cerrada sin club."
        );

        for (int day = 0; day < 7; ++day) {
            const ServiceResult advance =
                simulateCareerDayService(career);

            expect(
                advance.ok,
                "El calendario debe seguir avanzando en la nueva temporada."
            );
        }
    }

    expect(
        career.currentSeason == seasonBefore + 1 &&
        career.currentWeek == 2 &&
        career.currentDate.year == 2026 &&
        career.currentDate.month == 2 &&
        career.currentDate.day == 9 &&
        career.currentDay == 1,
        "Una semana posterior debe terminar el siguiente domingo."
    );

    expect(
        career.myTeam == nullptr &&
        career.managerName == managerBefore &&
        career.activeHumanManagerIndex >= 0 &&
        career.activeHumanManagerIndex <
            static_cast<int>(career.humanManagers.size()) &&
        career.humanManagers[
            static_cast<size_t>(career.activeHumanManagerIndex)
        ].teamName.empty(),
        "Rechazar ofertas debe mantener el desempleo entre temporadas."
    );
}

void testSeasonTransitionPromotesByStandingsNotSquadValue() {
    Career career;
    career.currentSeason = 4;
    career.currentWeek = 34;
    career.managerName = "Standing Manager";

    career.allTeams.push_back(makeTeam("Primera Lider", "primera division", 74, 3, 3, "Balanced", "Equilibrado", 950000));
    career.allTeams.push_back(makeTeam("Primera Medio", "primera division", 71, 3, 3, "Balanced", "Equilibrado", 820000));
    career.allTeams.push_back(makeTeam("Primera Tenso", "primera division", 68, 2, 2, "Defensive", "Bloque bajo", 540000));
    career.allTeams.push_back(makeTeam("Primera Descenso", "primera division", 67, 2, 2, "Defensive", "Pausar juego", 500000));

    career.allTeams.push_back(makeTeam("Primera B Lider", "primera b", 71, 3, 3, "Balanced", "Equilibrado", 430000));
    career.allTeams.push_back(makeTeam("Primera B Liguilla", "primera b", 69, 3, 3, "Balanced", "Equilibrado", 410000));
    career.allTeams.push_back(makeTeam("Primera B Medio", "primera b", 66, 2, 2, "Balanced", "Equilibrado", 360000));
    career.allTeams.push_back(makeTeam("Primera B Fondo", "primera b", 64, 2, 2, "Defensive", "Bloque bajo", 320000));

    career.allTeams.push_back(makeTeam("Segunda Deportivo", "segunda division", 63, 3, 3, "Balanced", "Equilibrado", 260000));
    career.allTeams.push_back(makeTeam("Segunda Rico", "segunda division", 72, 3, 3, "Balanced", "Equilibrado", 980000));
    career.allTeams.push_back(makeTeam("Segunda Centro", "segunda division", 66, 2, 2, "Balanced", "Equilibrado", 420000));
    career.allTeams.push_back(makeTeam("Segunda Fondo", "segunda division", 61, 2, 2, "Defensive", "Pausar juego", 240000));

    auto setStanding = [](Team* team, int points, int wins, int draws, int goalsFor, int goalsAgainst) {
        expect(team != nullptr, "La prueba de ascensos por tabla necesita equipos existentes.");
        team->points = points;
        team->wins = wins;
        team->draws = draws;
        team->losses = max(0, 30 - wins - draws);
        team->goalsFor = goalsFor;
        team->goalsAgainst = goalsAgainst;
    };

    setStanding(career.findTeamByName("Primera Lider"), 68, 21, 5, 52, 24);
    setStanding(career.findTeamByName("Primera Medio"), 56, 17, 5, 45, 28);
    setStanding(career.findTeamByName("Primera Tenso"), 31, 8, 7, 27, 43);
    setStanding(career.findTeamByName("Primera Descenso"), 22, 5, 7, 21, 49);

    setStanding(career.findTeamByName("Segunda Deportivo"), 61, 18, 7, 46, 24);
    setStanding(career.findTeamByName("Segunda Rico"), 34, 9, 7, 33, 37);
    setStanding(career.findTeamByName("Segunda Centro"), 49, 14, 7, 41, 31);
    setStanding(career.findTeamByName("Segunda Fondo"), 20, 5, 5, 22, 48);

    career.setActiveDivision("primera b");
    career.myTeam = career.findTeamByName("Primera B Lider");
    expect(career.myTeam != nullptr, "La prueba de ascensos por tabla necesita club usuario.");

    setStanding(career.findTeamByName("Primera B Lider"), 67, 20, 7, 51, 22);
    setStanding(career.findTeamByName("Primera B Liguilla"), 59, 17, 8, 44, 29);
    setStanding(career.findTeamByName("Primera B Medio"), 38, 10, 8, 31, 38);
    setStanding(career.findTeamByName("Primera B Fondo"), 21, 5, 6, 20, 47);
    career.leagueTable.sortTable();

    SeasonTransitionSummary summary = endSeason(career);

    expect(!summary.lines.empty(), "La transicion debe seguir devolviendo resumen legible.");

    // FOOTBALLITO_SEGUNDA_TESTS_1443
    const vector<string> segundaCandidates = {
        "Segunda Deportivo",
        "Segunda Rico",
        "Segunda Centro",
        "Segunda Fondo"
    };

    int promotedFromSegunda = 0;

    for (const string& name : segundaCandidates) {
        Team* team = career.findTeamByName(name);

        if (team && team->division == "primera b") {
            promotedFromSegunda++;
        }
    }

    Team* segundaChampion =
        career.findTeamByName("Segunda Deportivo");

    expect(promotedFromSegunda == 1,
           "Primera B debe recibir un ascendido desde Segunda.");

    expect(segundaChampion &&
               segundaChampion->division == "primera b",
           "El lider de la tabla unica de Segunda debe ascender.");

    expect(segundaChampion &&
               segundaChampion->budget == 260000 + 50000,
           "El campeon de Segunda debe recibir el bonus de ascenso.");
}

void testTerceraATerceraBTransitionConsistency() {
    auto populateWorld = [](Career& career, int terceraACount = 16) {
        career.currentSeason = 12;
        career.currentWeek = 30;
        career.managerName = "Tercera A B Sync Manager";

        for (int i = 0; i < 4; ++i) {
            career.allTeams.push_back(
                makeTeam("Segunda AB " + to_string(i + 1),
                         "segunda division",
                         67 - i,
                         3,
                         3,
                         "Balanced",
                         "Equilibrado",
                         520000 - i * 20000));
        }

        for (int i = 0; i < terceraACount; ++i) {
            int skill = 64;

            if (i == 12) skill = 30;
            if (i == 13) skill = 29;
            if (i == 14) skill = 55;
            if (i == 15) skill = 54;

            career.allTeams.push_back(
                makeTeam("Tercera A AB " + to_string(i + 1),
                         "tercera division a",
                         skill,
                         3,
                         3,
                         "Balanced",
                         "Equilibrado",
                         400000 - i * 5000));
        }

        for (int i = 0; i < 14; ++i) {
            int skill = 62;

            if (i == 0) skill = 82;
            if (i == 1) skill = 92;
            if (i == 2) skill = 91;

            career.allTeams.push_back(
                makeTeam("Tercera B Norte AB " + to_string(i + 1),
                         "tercera division b",
                         skill,
                         3,
                         3,
                         "Balanced",
                         "Equilibrado",
                         220000 - i * 1000));
        }

        for (int i = 0; i < 14; ++i) {
            int skill = 62;

            if (i == 0) skill = 83;
            if (i == 1) skill = 93;
            if (i == 2) skill = 90;

            career.allTeams.push_back(
                makeTeam("Tercera B Sur AB " + to_string(i + 1),
                         "tercera division b",
                         skill,
                         3,
                         3,
                         "Balanced",
                         "Equilibrado",
                         230000 - i * 1000));
        }

        auto setStanding = [](Team* team,
                              int points,
                              int wins,
                              int draws,
                              int goalsFor,
                              int goalsAgainst) {
            expect(team != nullptr,
                   "La prueba Tercera A/B necesita todos sus equipos.");

            if (!team) return;

            team->points = points;
            team->wins = wins;
            team->draws = draws;
            team->losses = max(0, 30 - wins - draws);
            team->goalsFor = goalsFor;
            team->goalsAgainst = goalsAgainst;
        };

        for (int i = 0; i < 4; ++i) {
            setStanding(
                career.findTeamByName("Segunda AB " + to_string(i + 1)),
                65 - i * 12,
                19 - i * 3,
                5,
                48 - i * 4,
                23 + i * 6);
        }

        for (int i = 0; i < terceraACount; ++i) {
            setStanding(
                career.findTeamByName("Tercera A AB " + to_string(i + 1)),
                90 - i * 4,
                max(2, 25 - i),
                4,
                60 - i,
                18 + i * 2);
        }

        for (int i = 0; i < 14; ++i) {
            setStanding(
                career.findTeamByName("Tercera B Norte AB " + to_string(i + 1)),
                82 - i * 4,
                max(2, 23 - i),
                4,
                55 - i,
                18 + i * 2);

            setStanding(
                career.findTeamByName("Tercera B Sur AB " + to_string(i + 1)),
                81 - i * 4,
                max(2, 22 - i),
                5,
                54 - i,
                19 + i * 2);
        }
    };

    auto containsName = [](const vector<string>& names, const string& name) {
        return find(names.begin(), names.end(), name) != names.end();
    };

    Career activeB;
    populateWorld(activeB);
    activeB.setActiveDivision("tercera division b");
    activeB.myTeam = activeB.findTeamByName("Tercera B Norte AB 1");

    expect(activeB.myTeam != nullptr,
           "La prueba necesita un club usuario en Tercera B.");

    const int startingSeason = activeB.currentSeason;

    const long long southChampionInitialBudget =
        activeB.findTeamByName("Tercera B Sur AB 1")->budget;

    const long long a13InitialBudget =
        activeB.findTeamByName("Tercera A AB 13")->budget;
    const long long a14InitialBudget =
        activeB.findTeamByName("Tercera A AB 14")->budget;
    const long long a15InitialBudget =
        activeB.findTeamByName("Tercera A AB 15")->budget;
    const long long a16InitialBudget =
        activeB.findTeamByName("Tercera A AB 16")->budget;

    setRandomSeed(20261008);
    SeasonTransitionSummary summaryB = endSeason(activeB);
    resetRandomSeed();

    // FOOTBALLITO_TERCERA_B_WINNERS_TEST_1451H
    // Comprobar que el ganador de cada cruce llegue a la promocion.
    auto findSummaryLine = [&](const string& prefix) -> string {
        for (const string& line : summaryB.lines) {
            if (line.rfind(prefix, 0) == 0) {
                return line;
            }
        }
        return "";
    };

    auto crossWinner = [&](const string& label,
                           const string& first,
                           const string& second) -> string {
        const string penaltyPrefix =
            label + " definido por penales: ";

        const string penaltyLine =
            findSummaryLine(penaltyPrefix);

        if (!penaltyLine.empty()) {
            return penaltyLine.substr(penaltyPrefix.size());
        }

        const string globalPrefix =
            label + " global: " + first + " ";

        const string globalLine =
            findSummaryLine(globalPrefix);

        expect(!globalLine.empty(),
               label + " debe registrar el marcador global.");

        const string suffix = " " + second;

        expect(
            globalLine.size() > globalPrefix.size() + suffix.size() &&
                globalLine.compare(
                    globalLine.size() - suffix.size(),
                    suffix.size(),
                    suffix) == 0,
            label + " debe registrar correctamente los dos equipos.");

        const string score = globalLine.substr(
            globalPrefix.size(),
            globalLine.size() - globalPrefix.size() - suffix.size());

        const size_t separator = score.find('-');

        expect(separator != string::npos,
               label + " necesita un marcador con guion.");

        const int firstGoals = stoi(score.substr(0, separator));
        const int secondGoals = stoi(score.substr(separator + 1));

        expect(firstGoals != secondGoals,
               label + " necesita desempate si el global esta igualado.");

        return firstGoals > secondGoals ? first : second;
    };

    const string firstWinner = crossWinner(
        "Cruce 1",
        "Tercera B Sur AB 2",
        "Tercera B Norte AB 3");

    const string secondWinner = crossWinner(
        "Cruce 2",
        "Tercera B Norte AB 2",
        "Tercera B Sur AB 3");

    expect(
        !findSummaryLine(
            "Promocion Tercera A/B 1 ida: " +
            firstWinner + " ").empty(),
        "El ganador del Cruce 1 debe jugar la promocion.");

    expect(
        !findSummaryLine(
            "Promocion Tercera A/B 2 ida: " +
            secondWinner + " ").empty(),
        "El ganador del Cruce 2 debe jugar la promocion.");

    // Q14H.306EM: reconstruccion independiente del marcador global.
    const auto parsePromotionLeg = [&](
        const string& label,
        const string& phase,
        const string& home,
        const string& away
    ) -> pair<int, int> {
        const string prefix =
            label + " " + phase + ": " + home + " ";
        const string suffix = " " + away;
        const string line = findSummaryLine(prefix);

        expect(!line.empty(),
               "Falta " + phase + " de " + label);

        expect(
            line.size() > prefix.size() + suffix.size() &&
            line.compare(
                line.size() - suffix.size(),
                suffix.size(), suffix
            ) == 0,
            "Los clubes del partido no coinciden: " + label
        );

        const string score = line.substr(
            prefix.size(),
            line.size() - prefix.size() - suffix.size()
        );

        const size_t separator = score.find('-');

        expect(
            separator != string::npos,
            "Marcador no valido en " + label
        );

        const int homeGoals = stoi(score.substr(0, separator));
        const int awayGoals = stoi(score.substr(separator + 1));

        expect(
            homeGoals >= 0 && awayGoals >= 0,
            "Se encontraron goles negativos."
        );

        return {homeGoals, awayGoals};
    };

    const auto verifyPromotionResult = [&](
        int number,
        const string& bName,
        const string& aName
    ) {
        const string label =
            "Promocion Tercera A/B " + to_string(number);

        const auto ida = parsePromotionLeg(
            label, "ida", bName, aName
        );

        const auto vuelta = parsePromotionLeg(
            label, "vuelta", aName, bName
        );

        const int bGoals = ida.first + vuelta.second;
        const int aGoals = ida.second + vuelta.first;

        const string expectedGlobal =
            label + " global: " +
            bName + " " +
            to_string(bGoals) + "-" + to_string(aGoals) +
            " " + aName;

        expect(
            findSummaryLine(label + " global: ") ==
                expectedGlobal,
            "El marcador global no coincide con ida y vuelta: " +
                label
        );

        const string penaltyPrefix =
            label + " definido por penales: ";

        const string penaltyLine =
            findSummaryLine(penaltyPrefix);

        string expectedWinner;

        if (bGoals > aGoals) {
            expectedWinner = bName;
        } else if (aGoals > bGoals) {
            expectedWinner = aName;
        } else {
            expect(
                !penaltyLine.empty(),
                "Empate global sin definicion por penales: " +
                    label
            );

            expectedWinner =
                penaltyLine.substr(penaltyPrefix.size());

            expect(
                expectedWinner == bName ||
                    expectedWinner == aName,
                "El ganador por penales no participa en " +
                    label
            );
        }

        if (bGoals != aGoals) {
            expect(
                penaltyLine.empty(),
                "Se registraron penales sin empate global."
            );
        }

        const string selectedWinner = crossWinner(
            label, bName, aName
        );

        expect(
            selectedWinner == expectedWinner,
            "El ganador no coincide con los resultados: " +
                label
        );

        const Team* bTeam =
            activeB.findTeamByName(bName);

        const Team* aTeam =
            activeB.findTeamByName(aName);

        expect(
            bTeam != nullptr && aTeam != nullptr,
            "Falta un club despues de " + label
        );

        const bool bWon = expectedWinner == bName;

        expect(
            bTeam->division ==
                (bWon ? "tercera division a" :
                        "tercera division b"),
            "Destino incorrecto del club de Tercera B: " +
                bName
        );

        expect(
            aTeam->division ==
                (bWon ? "tercera division b" :
                        "tercera division a"),
            "Destino incorrecto del club de Tercera A: " +
                aName
        );

        const bool bRecorded = std::find(
            summaryB.promotedTeams.begin(),
            summaryB.promotedTeams.end(),
            bName
        ) != summaryB.promotedTeams.end();

        const bool aRecorded = std::find(
            summaryB.relegatedTeams.begin(),
            summaryB.relegatedTeams.end(),
            aName
        ) != summaryB.relegatedTeams.end();

        expect(
            bRecorded == bWon && aRecorded == bWon,
            "El historial de movimientos no corresponde "
            "al ganador de " + label
        );

        std::cout
            << "[PROMOTION_A_B_WINNER]"
            << " tie=" << number
            << " b=" << bName
            << " a=" << aName
            << " aggregate=" << bGoals << "-" << aGoals
            << " winner=" << expectedWinner
            << " b_promoted=" << (bWon ? 1 : 0)
            << '\n';
    };

    verifyPromotionResult(
        1, firstWinner, "Tercera A AB 13"
    );

    verifyPromotionResult(
        2, secondWinner, "Tercera A AB 14"
    );
    Team* northChampion =
        activeB.findTeamByName("Tercera B Norte AB 1");
    Team* southChampion =
        activeB.findTeamByName("Tercera B Sur AB 1");

    expect(northChampion &&
               northChampion->division == "tercera division a" &&
               northChampion->morale == 50,
           "El campeon Norte debe ascender y comenzar la nueva temporada con moral normalizada en 50.");

    expect(southChampion &&
               southChampion->division == "tercera division a" &&
               southChampion->morale == 50,
           "El campeon Sur debe ascender y comenzar la nueva temporada con moral normalizada en 50.");

    expect(southChampion &&
               southChampion->budget == southChampionInitialBudget + 25000,
           "El campeon zonal fuera del grupo del usuario debe recibir exactamente $25000.");

    Team* a13 = activeB.findTeamByName("Tercera A AB 13");
    Team* a14 = activeB.findTeamByName("Tercera A AB 14");
    Team* a15 = activeB.findTeamByName("Tercera A AB 15");
    Team* a16 = activeB.findTeamByName("Tercera A AB 16");

    expect(a15 &&
               a15->division == "tercera division b" &&
               a15->budget == a15InitialBudget - 15000 &&
               a15->morale == 50,
           "El 15 de Tercera A debe bajar con penalizacion y moral normalizada al iniciar la nueva temporada.");

    expect(a16 &&
               a16->division == "tercera division b" &&
               a16->budget == a16InitialBudget - 15000 &&
               a16->morale == 50,
           "El 16 de Tercera A debe bajar con penalizacion y moral normalizada al iniciar la nueva temporada.");

    expect(a13 &&
               a13->division == "tercera division b" &&
               a13->budget == a13InitialBudget - 15000 &&
               a13->morale == 50,
           "El 13 de Tercera A debe bajar al perder la promocion y comenzar la nueva temporada con moral 50.");

    expect(a14 &&
               a14->division == "tercera division b" &&
               a14->budget == a14InitialBudget - 15000 &&
               a14->morale == 50,
           "El 14 de Tercera A debe bajar al perder la promocion y comenzar la nueva temporada con moral 50.");

    vector<string> promotionPool = {
        "Tercera B Norte AB 2",
        "Tercera B Norte AB 3",
        "Tercera B Sur AB 2",
        "Tercera B Sur AB 3",
    };

    int promotionWinners = 0;

    for (const string& name : promotionPool) {
        Team* team = activeB.findTeamByName(name);

        if (team && team->division == "tercera division a") {
            promotionWinners++;
            expect(team->morale == 50,
                   "El ganador de promocion debe comenzar la nueva temporada con moral normalizada en 50.");
        }
    }

    expect(promotionWinners == 2,
           "La semilla de regresion debe producir dos ganadores de promocion desde Tercera B.");

    expect(summaryB.promotedTeams.size() == 4,
           "El resumen de Tercera B debe registrar dos ascensos directos y dos por promocion.");

    expect(summaryB.relegatedTeams.size() == 4,
           "El resumen de Tercera B debe registrar los cuatro clubes que bajan desde Tercera A.");

    expect(containsName(summaryB.relegatedTeams, "Tercera A AB 13") &&
               containsName(summaryB.relegatedTeams, "Tercera A AB 14") &&
               containsName(summaryB.relegatedTeams, "Tercera A AB 15") &&
               containsName(summaryB.relegatedTeams, "Tercera A AB 16"),
           "El resumen debe incluir descensos directos y descensos por promocion.");

    expect(!activeB.history.empty(),
           "La temporada de Tercera B debe quedar guardada en el historial.");

    expect(activeB.history.back().relegated.find("Tercera A AB 13") != string::npos &&
               activeB.history.back().relegated.find("Tercera A AB 14") != string::npos &&
               activeB.history.back().relegated.find("Tercera A AB 15") != string::npos &&
               activeB.history.back().relegated.find("Tercera A AB 16") != string::npos,
           "El historial debe guardar todos los descensos desde Tercera A.");

    expect(activeB.getDivisionTeams("tercera division a").size() == 16,
           "Tercera A debe conservar 16 clubes tras el intercambio completo.");

    expect(activeB.getDivisionTeams("tercera division b").size() == 28,
           "Tercera B debe conservar 28 clubes tras el intercambio completo.");

    expect(activeB.myTeam == northChampion &&
               activeB.activeDivision == "tercera division a",
           "La carrera debe seguir al club usuario cuando asciende desde Tercera B.");

    expect(activeB.currentSeason == startingSeason + 1 &&
               activeB.currentWeek == 1,
           "El cierre de Tercera B debe avanzar correctamente la temporada.");

    Career activeA;
    populateWorld(activeA);
    activeA.setActiveDivision("tercera division a");
    activeA.myTeam = activeA.findTeamByName("Tercera A AB 1");
    activeA.leagueTable.sortTable();

    Team* mirrorNorthChampion =
        activeA.findTeamByName("Tercera B Norte AB 1");
    Team* mirrorSouthChampion =
        activeA.findTeamByName("Tercera B Sur AB 1");

    expect(mirrorNorthChampion && mirrorSouthChampion,
           "La prueba espejo necesita ambos campeones zonales.");

    const long long mirrorNorthBudget = mirrorNorthChampion->budget;
    const long long mirrorSouthBudget = mirrorSouthChampion->budget;

    setRandomSeed(20261008);
    SeasonTransitionSummary summaryA = endSeason(activeA);
    resetRandomSeed();

    mirrorNorthChampion =
        activeA.findTeamByName("Tercera B Norte AB 1");
    mirrorSouthChampion =
        activeA.findTeamByName("Tercera B Sur AB 1");

    expect(mirrorNorthChampion &&
               mirrorNorthChampion->division == "tercera division a" &&
               mirrorNorthChampion->budget == mirrorNorthBudget + 25000 &&
               mirrorNorthChampion->morale == 50,
           "Con Tercera A activa el campeon Norte debe recibir el mismo bono y terminar el reinicio con moral 50.");

    expect(mirrorSouthChampion &&
               mirrorSouthChampion->division == "tercera division a" &&
               mirrorSouthChampion->budget == mirrorSouthBudget + 25000 &&
               mirrorSouthChampion->morale == 50,
           "Con Tercera A activa el campeon Sur debe recibir el mismo bono y terminar el reinicio con moral 50.");

    expect(!summaryA.lines.empty(),
           "La transicion espejo de Tercera A debe seguir generando resumen.");

    // FOOTBALLITO_TERCERA_A_14_TEST_1451F
    // Mantiene el escenario historico de 16 y agrega el formato 2026 de 14.
    auto verifyFourteenClubWorld = [&](const string& activeDivision) {
        Career scenario;
        populateWorld(scenario, 14);

        scenario.setActiveDivision(activeDivision);

        const string managerClub =
            activeDivision == "tercera division a"
                ? "Tercera A AB 1"
                : "Tercera B Norte AB 1";

        scenario.myTeam = scenario.findTeamByName(managerClub);

        expect(scenario.myTeam != nullptr,
               "La prueba de 14 clubes necesita un equipo usuario.");

        if (activeDivision == "tercera division a") {
            scenario.leagueTable.sortTable();
        }

        const int previousSeason = scenario.currentSeason;

        setRandomSeed(20261008);
        SeasonTransitionSummary result = endSeason(scenario);
        resetRandomSeed();

        expect(
            scenario.getDivisionTeams("tercera division a").size() == 14,
            "Tercera A debe conservar 14 clubes despues de la transicion.");

        expect(
            scenario.getDivisionTeams("tercera division b").size() == 28,
            "Tercera B debe conservar 28 clubes despues de la transicion.");

        Team* thirteenth =
            scenario.findTeamByName("Tercera A AB 13");
        Team* fourteenth =
            scenario.findTeamByName("Tercera A AB 14");

        expect(
            thirteenth &&
                thirteenth->division == "tercera division b" &&
                fourteenth &&
                fourteenth->division == "tercera division b",
            "Los puestos 13 y 14 deben descender directamente.");

        for (size_t i = 0; i < result.relegatedTeams.size(); ++i) {
            for (size_t j = i + 1; j < result.relegatedTeams.size(); ++j) {
                expect(
                    result.relegatedTeams[i] != result.relegatedTeams[j],
                    "Un club no puede figurar dos veces entre los descendidos.");
            }
        }

        expect(
            scenario.currentSeason == previousSeason + 1,
            "La transicion de 14 clubes debe avanzar una temporada.");
    };

    verifyFourteenClubWorld("tercera division a");
    verifyFourteenClubWorld("tercera division b");
}
void testSegundaUsesTerceraAChampionAndPlayoffWinner() {
    Career career;
    career.currentSeason = 9;
    career.currentWeek = 30;
    career.managerName = "Segunda Tercera A Sync Manager";

    for (int i = 0; i < 4; ++i) {
        career.allTeams.push_back(
            makeTeam("Primera B Segunda Sync " + to_string(i + 1),
                     "primera b",
                     66 - i,
                     3,
                     3,
                     "Balanced",
                     "Equilibrado",
                     500000 - i * 20000));
    }

    for (int i = 0; i < 14; ++i) {
        career.allTeams.push_back(
            makeTeam("Segunda Tercera Sync " + to_string(i + 1),
                     "segunda division",
                     64 - (i % 7),
                     3,
                     3,
                     "Balanced",
                     "Equilibrado",
                     360000 - i * 5000));
    }

    const vector<pair<string, long long>> terceraATeams = {
        {"Tercera A Campeon Sync", 300000},
        {"Tercera A Segundo Sync", 295000},
        {"Tercera A Tercero Sync", 290000},
        {"Tercera A Cuarto Sync", 285000},
        {"Tercera A Quinto Sync", 280000},
        {"Tercera A Sexto Sync", 275000},
        {"Tercera A Septimo Sync", 270000},
        {"Tercera A Octavo Sync", 265000},
        {"Tercera A Noveno Sync", 260000},
        {"Tercera A Decimo Sync", 255000},
        {"Tercera A Once Sync", 250000},
        {"Tercera A Doce Sync", 245000},
        {"Tercera A Trece Sync", 240000},
        {"Tercera A Catorce Sync", 235000},
        {"Tercera A Quince Sync", 230000},
        {"Tercera A Dieciseis Sync", 225000},
    };

    for (size_t i = 0; i < terceraATeams.size(); ++i) {
        int skill = 67;

        if (i == 0) skill = 72;
        if (i == 1) skill = 35;
        if (i == 2) skill = 90;
        if (i == 3) skill = 88;
        if (i == 4) skill = 86;

        career.allTeams.push_back(
            makeTeam(terceraATeams[i].first,
                     "tercera division a",
                     skill,
                     3,
                     3,
                     "Balanced",
                     "Equilibrado",
                     terceraATeams[i].second));
    }

    auto setStanding = [](Team* team,
                          int points,
                          int wins,
                          int draws,
                          int goalsFor,
                          int goalsAgainst) {
        expect(team != nullptr,
               "La prueba Segunda/Tercera A necesita equipos existentes.");

        if (!team) return;

        team->points = points;
        team->wins = wins;
        team->draws = draws;
        team->losses = max(0, 30 - wins - draws);
        team->goalsFor = goalsFor;
        team->goalsAgainst = goalsAgainst;
    };

    for (int i = 0; i < 4; ++i) {
        setStanding(
            career.findTeamByName("Primera B Segunda Sync " + to_string(i + 1)),
            60 - i * 10,
            18 - i * 2,
            6,
            45 - i * 3,
            24 + i * 5);
    }

    for (int i = 0; i < 7; ++i) {
        setStanding(
            career.findTeamByName("Segunda Tercera Sync " + to_string(i + 1)),
            70 - i * 6,
            20 - i,
            5,
            48 - i * 2,
            22 + i * 3);

        setStanding(
            career.findTeamByName("Segunda Tercera Sync " + to_string(i + 8)),
            68 - i * 6,
            19 - i,
            5,
            46 - i * 2,
            23 + i * 3);
    }

    for (size_t i = 0; i < terceraATeams.size(); ++i) {
        setStanding(
            career.findTeamByName(terceraATeams[i].first),
            82 - static_cast<int>(i) * 4,
            max(3, 24 - static_cast<int>(i)),
            4,
            58 - static_cast<int>(i),
            18 + static_cast<int>(i) * 2);
    }

    career.setActiveDivision("segunda division");
    career.myTeam = nullptr;

    const int startingSeason = career.currentSeason;

    setRandomSeed(20261008);
    SeasonTransitionSummary summary = endSeason(career);
    resetRandomSeed();
    auto hasSummaryPrefix = [&](const string& prefix) {
        return any_of(
            summary.lines.begin(),
            summary.lines.end(),
            [&](const string& line) {
                return line.rfind(prefix, 0) == 0;
            });
    };

    // FOOTBALLITO_TERCERA_A_PLAYOFF_TEST_1450
    // Tercera A: semifinales ida/vuelta y final a partido unico.
    // Segunda Profesional: sin repechaje ni playoff propio.
    auto expectTwoLegTerceraATie = [&](const string& label) {
        expect(hasSummaryPrefix(label + " ida: "),
               label + " de Tercera A debe registrar la ida.");

        expect(hasSummaryPrefix(label + " vuelta: "),
               label + " de Tercera A debe registrar la vuelta.");

        expect(hasSummaryPrefix(label + " global: "),
               label + " de Tercera A debe registrar el global.");
    };

    expectTwoLegTerceraATie("Semifinal 1");
    expectTwoLegTerceraATie("Semifinal 2");

    expect(
        !hasSummaryPrefix("Repechaje 4") &&
        !hasSummaryPrefix("Cuartos 1") &&
        !hasSummaryPrefix("Cuartos 2") &&
        !hasSummaryPrefix("Cuartos 3") &&
        !hasSummaryPrefix("Final playoff ida: ") &&
        !hasSummaryPrefix("Final playoff vuelta: ") &&
        !hasSummaryPrefix("Final playoff global: "),
        "Segunda Profesional no debe disputar su antiguo playoff.");

    expect(
        !hasSummaryPrefix("Final playoff Tercera A ida: ") &&
        !hasSummaryPrefix("Final playoff Tercera A vuelta: ") &&
        !hasSummaryPrefix("Final playoff Tercera A global: "),
        "La final de Tercera A debe ser a partido unico.");
    const string playoffPrefix = "Ganador playoff Tercera A: ";
    string playoffWinnerName;

    for (const string& line : summary.lines) {
        if (line.rfind(playoffPrefix, 0) == 0) {
            playoffWinnerName = line.substr(playoffPrefix.size());
            break;
        }
    }

    expect(!playoffWinnerName.empty(),
           "Con Segunda activa debe disputarse realmente el playoff de Tercera A.");

    expect(playoffWinnerName != "Tercera A Segundo Sync",
           "La semilla de regresion debe producir un ganador distinto del segundo de la tabla.");

    Team* champion = career.findTeamByName("Tercera A Campeon Sync");
    Team* second = career.findTeamByName("Tercera A Segundo Sync");
    Team* playoffWinner = career.findTeamByName(playoffWinnerName);

    expect(champion && champion->division == "segunda division",
           "El campeon de Tercera A debe ascender a Segunda.");

    expect(playoffWinner && playoffWinner->division == "segunda division",
           "El ganador real del playoff de Tercera A debe ascender a Segunda.");

    expect(second && second->division == "tercera division a",
           "El segundo de Tercera A no debe ascender si pierde el playoff.");

    long long playoffInitialBudget = -1;

    for (const auto& entry : terceraATeams) {
        if (entry.first == playoffWinnerName) {
            playoffInitialBudget = entry.second;
            break;
        }
    }

    expect(playoffInitialBudget >= 0,
           "Debe poder recuperarse el presupuesto inicial del ganador del playoff.");

    expect(champion && champion->budget == 340000,
           "El campeon de Tercera A debe recibir $40000 por ascender a Segunda.");

    expect(playoffWinner &&
               playoffWinner->budget == playoffInitialBudget + 40000,
           "El ganador del playoff debe recibir el mismo bono de ascenso.");

    int promotedFromTerceraA = 0;

    for (const auto& entry : terceraATeams) {
        Team* team = career.findTeamByName(entry.first);

        if (team && team->division == "segunda division") {
            promotedFromTerceraA++;
        }
    }

    expect(promotedFromTerceraA == 2,
           "Segunda debe recibir exactamente dos clubes desde Tercera A.");

    expect(career.getDivisionTeams("segunda division").size() == 14,
           "Segunda debe conservar 14 clubes tras los intercambios.");

    expect(career.getDivisionTeams("tercera division a").size() == 16,
           "Tercera A debe conservar 16 clubes tras dos ascensos y dos descensos.");

    expect(career.activeDivision == "segunda division",
           "Sin club usuario la carrera debe conservar Segunda como division activa.");

    expect(career.currentSeason == startingSeason + 1,
           "La transicion Segunda/Tercera A debe avanzar una temporada.");
}
// FOOTBALLITO_2026_SCHEDULES_1284
void testFootballito2026LeagueSchedules() {
    auto verify = [](const std::string& divisionId,
                     bool grouped,
                     int expectedRounds,
                     int matchesPerRound,
                     int expectedGames,
                     int expectedByes) {
        Career career;

        for (int i = 0; i < 14; ++i) {
            career.allTeams.push_back(makeTeam(
                "Fixture 2026 Club " + std::to_string(i + 1),
                divisionId,
                60, 3, 3,
                "Balanced",
                "Equilibrado",
                100000));
        }

        career.setActiveDivision(divisionId);

        expect(career.getActiveTeamCount() == 14,
               "La liga 2026 debe contener 14 clubes.");
        expect(
            static_cast<int>(career.schedule.size()) == expectedRounds,
            "Cantidad incorrecta de jornadas para " + divisionId);

        std::vector<int> games(14, 0);
        std::vector<int> homeGames(14, 0);
        std::vector<int> awayGames(14, 0);
        std::vector<int> byes(14, 0);
        std::vector<std::vector<int>> directed(
            14, std::vector<int>(14, 0));

        int totalMatches = 0;

        for (const auto& round : career.schedule) {
            expect(
                static_cast<int>(round.size()) == matchesPerRound,
                "Cantidad incorrecta de partidos por jornada.");

            std::vector<int> playedThisRound(14, 0);

            for (const auto& fixture : round) {
                const int home = fixture.first;
                const int away = fixture.second;

                expect(
                    home >= 0 && home < 14 &&
                    away >= 0 && away < 14 && home != away,
                    "El calendario contiene un partido invalido.");

                expect(!grouped || home / 7 == away / 7,
                       "Segunda contiene un partido entre grupos.");

                ++playedThisRound[home];
                ++playedThisRound[away];

                expect(
                    playedThisRound[home] == 1 &&
                    playedThisRound[away] == 1,
                    "Un club juega dos veces en una jornada.");

                ++games[home];
                ++games[away];
                ++homeGames[home];
                ++awayGames[away];
                ++directed[home][away];
                ++totalMatches;
            }

            for (int i = 0; i < 14; ++i) {
                if (playedThisRound[i] == 0) {
                    ++byes[i];
                }
            }
        }

        const int expectedTotal = grouped ? 84 : 182;
        const int expectedHome = grouped ? 6 : 13;

        expect(totalMatches == expectedTotal,
               "La liga tiene un total incorrecto de partidos.");

        for (int i = 0; i < 14; ++i) {
            expect(games[i] == expectedGames,
                   "Un club tiene partidos faltantes o extra.");
            expect(homeGames[i] == expectedHome,
                   "Cantidad incorrecta de partidos como local.");
            expect(awayGames[i] == expectedHome,
                   "Cantidad incorrecta de partidos como visita.");
            expect(byes[i] == expectedByes,
                   "Cantidad incorrecta de descansos.");

            for (int j = 0; j < 14; ++j) {
                const bool mustPlay =
                    i != j && (!grouped || i / 7 == j / 7);

                expect(
                    directed[i][j] == (mustPlay ? 1 : 0),
                    "Falta o sobra un partido de ida y vuelta.");
            }
        }
    };

    // FOOTBALLITO_SEGUNDA_FIXTURE_1446
    verify("segunda division", false, 26, 7, 26, 0);
    verify("tercera division a", false, 26, 7, 26, 0);
}

// FOOTBALLITO_LEGACY_LOAD_1289
void testFootballitoLegacyCareerLoad2026() {
    const char* selected =
        std::getenv("FOOTBALLITO_LEGACY_CAREERS_1289");

    if (selected == nullptr || selected[0] == '\0') {
        return;
    }

    const std::string requested(selected);
    std::size_t cursor = 0;
    int verified = 0;

    while (cursor < requested.size()) {
        const std::size_t end = requested.find(';', cursor);
        const std::string filename = requested.substr(
            cursor,
            end == std::string::npos
                ? std::string::npos
                : end - cursor
        );

        expect(
            !filename.empty() &&
            filename.find_first_of("/\\:") == std::string::npos &&
            filename.size() >= 5 &&
            filename.substr(filename.size() - 4) == ".txt",
            "Nombre de archivo de carrera invalido."
        );

        Career career;
        career.saveFile = "saves/" + filename;

        career.initializeLeague(true);

        expect(
            career.loadCareer(),
            "No se pudo cargar la carrera antigua: " + filename
        );

        expect(
            !career.allTeams.empty(),
            "La carrera antigua no recupero sus equipos."
        );

        expect(
            career.currentSeason >= 1,
            "La carrera antigua tiene una temporada invalida."
        );

        expect(
            !career.activeDivision.empty(),
            "La carrera antigua no recupero su division."
        );

        expect(
            career.getActiveTeamCount() >= 2,
            "La carrera antigua no reconstruyo la liga activa."
        );

        expect(
            career.myTeam != nullptr,
            "La carrera antigua no recupero el club controlado."
        );

        std::cout
            << "[LEGACY_LOAD] " << filename
            << " | season=" << career.currentSeason
            << " | week=" << career.currentWeek
            << " | division=" << career.activeDivision
            << " | teams=" << career.allTeams.size()
            << " | active=" << career.getActiveTeamCount()
            << " | controlled=" << career.myTeam->name
            << '\n';

        ++verified;

        if (end == std::string::npos) {
            break;
        }

        cursor = end + 1;
    }

    expect(
        verified == 2,
        "Se deben verificar exactamente dos carreras antiguas."
    );
}

void testSegundaTerceraARelegationConsistency() {
    auto populateCareer = [](Career& career) {
        career.currentSeason = 12;
        career.currentWeek = 30;
        career.managerName =
            "Segunda Relegation Sync Manager";

        for (int i = 0; i < 4; ++i) {
            career.allTeams.push_back(
                makeTeam(
                    "Primera B Relegation Sync " +
                        to_string(i + 1),
                    "primera b",
                    68 - i,
                    3,
                    3,
                    "Balanced",
                    "Equilibrado",
                    520000 - i * 20000));
        }

        for (int i = 0; i < 14; ++i) {
            int skill = 60;

            if (i == 6 || i == 13) skill = 95;
            if (i == 4 || i == 11) skill = 20;
            if (i == 5 || i == 12) skill = 30;

            career.allTeams.push_back(
                makeTeam(
                    "Segunda Relegation Sync " +
                        to_string(i + 1),
                    "segunda division",
                    skill,
                    3,
                    3,
                    "Balanced",
                    "Equilibrado",
                    400000 - i * 5000));
        }

        for (int i = 0; i < 16; ++i) {
            int skill = 68 - (i % 5);

            if (i == 0) skill = 80;
            if (i == 1) skill = 45;
            if (i == 2) skill = 88;
            if (i == 3) skill = 86;
            if (i == 4) skill = 84;

            career.allTeams.push_back(
                makeTeam(
                    "Tercera A Relegation Sync " +
                        to_string(i + 1),
                    "tercera division a",
                    skill,
                    3,
                    3,
                    "Balanced",
                    "Equilibrado",
                    300000 - i * 4000));
        }

        auto setStanding =
            [](Team* team,
               int points,
               int wins,
               int draws,
               int goalsFor,
               int goalsAgainst,
               int matches) {
                expect(
                    team != nullptr,
                    "La prueba Segunda/Tercera A necesita equipos existentes.");

                if (!team) return;

                team->points = points;
                team->wins = wins;
                team->draws = draws;
                team->losses =
                    max(
                        0,
                        matches - wins - draws);
                team->goalsFor = goalsFor;
                team->goalsAgainst = goalsAgainst;
            };

        for (int i = 0; i < 4; ++i) {
            setStanding(
                career.findTeamByName(
                    "Primera B Relegation Sync " +
                    to_string(i + 1)),
                60 - i * 10,
                18 - i * 2,
                6,
                46 - i * 3,
                22 + i * 5,
                30);
        }

        for (int i = 0; i < 7; ++i) {
            setStanding(
                career.findTeamByName(
                    "Segunda Relegation Sync " +
                    to_string(i + 1)),
                30 - i * 3,
                max(2, 9 - i),
                3,
                35 - i * 2,
                18 + i * 3,
                12);

            setStanding(
                career.findTeamByName(
                    "Segunda Relegation Sync " +
                    to_string(i + 8)),
                29 - i * 3,
                max(2, 9 - i),
                2,
                34 - i * 2,
                19 + i * 3,
                12);
        }

        for (int i = 0; i < 16; ++i) {
            setStanding(
                career.findTeamByName(
                    "Tercera A Relegation Sync " +
                    to_string(i + 1)),
                76 - i * 3,
                max(3, 22 - i),
                4,
                54 - i,
                20 + i * 2,
                30);
        }
    };

    auto collectRelegated = [](Career& career) {
        vector<string> names;

        for (int i = 0; i < 14; ++i) {
            const string name =
                "Segunda Relegation Sync " +
                to_string(i + 1);

            Team* team =
                career.findTeamByName(name);

            if (team &&
                team->division ==
                    "tercera division a") {
                names.push_back(name);
            }
        }

        sort(names.begin(), names.end());
        return names;
    };

    auto populateDeterministically = [&](Career& career) {
        setRandomSeed(20261007);
        populateCareer(career);
        resetRandomSeed();
    };

    Career activeSegunda;
    populateDeterministically(activeSegunda);
    activeSegunda.setActiveDivision(
        "segunda division");
    activeSegunda.myTeam = nullptr;

    setRandomSeed(20261008);
    SeasonTransitionSummary summarySegunda =
        endSeason(activeSegunda);
    resetRandomSeed();

    vector<string> expectedRelegated =
        collectRelegated(activeSegunda);

    expect(
        expectedRelegated.size() == 2,
        "Segunda activa debe producir exactamente dos descendidos.");

    const bool onlyInitialBottomTwo =
        find(
            expectedRelegated.begin(),
            expectedRelegated.end(),
            "Segunda Relegation Sync 7") !=
            expectedRelegated.end() &&
        find(
            expectedRelegated.begin(),
            expectedRelegated.end(),
            "Segunda Relegation Sync 14") !=
            expectedRelegated.end();

    // FOOTBALLITO_SEGUNDA_RELEGATION_TEST_1448
    expect(
        onlyInitialBottomTwo,
        "La liga unica de Segunda debe descender a los dos ultimos de la tabla.");

    expect(
        summarySegunda.relegatedTeams.size() == 2,
        "El resumen de Segunda activa debe registrar sus dos descensos.");

    Career activeTerceraA;
    populateDeterministically(activeTerceraA);
    activeTerceraA.setActiveDivision(
        "tercera division a");
    activeTerceraA.myTeam = nullptr;

    setRandomSeed(20261008);
    SeasonTransitionSummary summaryTerceraA =
        endSeason(activeTerceraA);
    resetRandomSeed();

    vector<string> mirrorRelegated =
        collectRelegated(activeTerceraA);

    expect(
        mirrorRelegated == expectedRelegated,
        "Los descendidos de Segunda deben coincidir con Segunda o Tercera A activa.");

    for (int i = 0; i < 14; ++i) {
        const string name =
            "Segunda Relegation Sync " +
            to_string(i + 1);

        Team* team =
            activeTerceraA.findTeamByName(name);

        if (!team ||
            team->division !=
                "tercera division a") {
            continue;
        }

        const long long initialBudget =
            400000LL -
            static_cast<long long>(i) * 5000LL;

        expect(
            team->budget ==
                initialBudget - 20000,
            "El descenso desde Segunda debe aplicar la misma penalizacion de $20000 con Tercera A activa.");
    }

    expect(
        !summaryTerceraA.lines.empty(),
        "La transicion espejo de Tercera A debe seguir generando resumen.");
}
void testPrimeraBPromotionAppearsInPrimeraNextSeason() {
    Career career;
    career.currentSeason = 5;
    career.currentWeek = 34;
    career.managerName = "Promotion Sync Manager";

    career.allTeams.push_back(makeTeam("Primera Lider Sync", "primera division", 74, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("Primera Medio Sync", "primera division", 71, 3, 3, "Balanced", "Equilibrado", 800000));
    career.allTeams.push_back(makeTeam("Primera Riesgo Sync", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 520000));
    career.allTeams.push_back(makeTeam("Primera Descenso Sync", "primera division", 65, 2, 2, "Defensive", "Pausar juego", 480000));

    career.allTeams.push_back(makeTeam("Primera B Campeon Sync", "primera b", 70, 3, 3, "Balanced", "Equilibrado", 430000));
    career.allTeams.push_back(makeTeam("Primera B Liguilla Sync", "primera b", 68, 3, 3, "Balanced", "Equilibrado", 400000));
    career.allTeams.push_back(makeTeam("Primera B Medio Sync", "primera b", 64, 2, 2, "Balanced", "Equilibrado", 350000));
    career.allTeams.push_back(makeTeam("Primera B Fondo Sync", "primera b", 61, 2, 2, "Defensive", "Bloque bajo", 300000));

    auto setStanding = [](Team* team, int points, int wins, int draws, int goalsFor, int goalsAgainst) {
        expect(team != nullptr, "La prueba de sincronizacion de ascenso necesita equipos existentes.");
        if (!team) return;
        team->points = points;
        team->wins = wins;
        team->draws = draws;
        team->losses = max(0, 30 - wins - draws);
        team->goalsFor = goalsFor;
        team->goalsAgainst = goalsAgainst;
    };

    setStanding(career.findTeamByName("Primera Lider Sync"), 70, 22, 4, 56, 22);
    setStanding(career.findTeamByName("Primera Medio Sync"), 54, 16, 6, 43, 30);
    setStanding(career.findTeamByName("Primera Riesgo Sync"), 29, 7, 8, 27, 45);
    setStanding(career.findTeamByName("Primera Descenso Sync"), 20, 5, 5, 20, 51);

    setStanding(career.findTeamByName("Primera B Campeon Sync"), 68, 21, 5, 53, 23);
    setStanding(career.findTeamByName("Primera B Liguilla Sync"), 57, 17, 6, 44, 30);
    setStanding(career.findTeamByName("Primera B Medio Sync"), 39, 10, 9, 32, 37);
    setStanding(career.findTeamByName("Primera B Fondo Sync"), 19, 4, 7, 19, 49);

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Primera Lider Sync");
    expect(career.myTeam != nullptr, "El club usuario de la prueba debe existir.");
    career.leagueTable.sortTable();

    SeasonTransitionSummary summary = endSeason(career);
    expect(!summary.lines.empty(), "El cierre de temporada debe producir un resumen.");

    Team* promoted = career.findTeamByName("Primera B Campeon Sync");
    Team* relegated = career.findTeamByName("Primera Descenso Sync");

    expect(promoted != nullptr && promoted->division == "primera division",
           "El campeon de Primera B debe quedar asignado a Primera Division.");
    expect(relegated != nullptr && relegated->division == "primera b",
           "El equipo descendido de Primera debe quedar asignado a Primera B.");

    auto containsTeam = [](const vector<Team*>& teams, const string& name) {
        return any_of(teams.begin(), teams.end(), [&](const Team* team) {
            return team && team->name == name;
        });
    };

    const vector<Team*> primeraTeams = career.getDivisionTeams("primera division");
    expect(containsTeam(primeraTeams, "Primera B Campeon Sync"),
           "El ascendido de Primera B debe aparecer entre los equipos de Primera Division.");
    expect(!containsTeam(primeraTeams, "Primera Descenso Sync"),
           "El descendido no debe seguir apareciendo entre los equipos de Primera Division.");

    expect(career.activeDivision == "primera division",
           "La carrera debe seguir mostrando Primera Division si el club usuario permanece en ella.");
    expect(containsTeam(career.leagueTable.teams, "Primera B Campeon Sync"),
           "La tabla activa usada por la interfaz debe incluir al equipo ascendido.");
    expect(!containsTeam(career.leagueTable.teams, "Primera Descenso Sync"),
           "La tabla activa usada por la interfaz no debe incluir al equipo descendido.");
}
void testPrimeraBActiveCareerPromotesChampionAndLiguillaWinner() {
    Career career;
    career.currentSeason = 6;
    career.currentWeek = 34;
    career.managerName = "Primera B Active Promotion Manager";

    career.allTeams.push_back(makeTeam("Primera Lider Active", "primera division", 74, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("Primera Medio Active", "primera division", 71, 3, 3, "Balanced", "Equilibrado", 800000));
    career.allTeams.push_back(makeTeam("Primera Riesgo Active", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 520000));
    career.allTeams.push_back(makeTeam("Primera Fondo Active", "primera division", 65, 2, 2, "Defensive", "Pausar juego", 480000));

    const vector<pair<string, long long>> primeraBTeams = {
        {"PB Campeon Active", 430000},
        {"PB Segundo Active", 420000},
        {"PB Tercero Active", 410000},
        {"PB Cuarto Active", 400000},
        {"PB Quinto Active", 390000},
        {"PB Sexto Active", 380000},
        {"PB Septimo Active", 370000},
        {"PB Octavo Active", 360000},
        {"PB Noveno Active", 350000},
        {"PB Fondo Active", 340000},
    };

    for (size_t i = 0; i < primeraBTeams.size(); ++i) {
        career.allTeams.push_back(
            makeTeam(primeraBTeams[i].first,
                     "primera b",
                     70 - static_cast<int>(i),
                     3,
                     3,
                     "Balanced",
                     "Equilibrado",
                     primeraBTeams[i].second));
    }

    career.allTeams.push_back(makeTeam("Segunda Lider Active", "segunda division", 65, 3, 3, "Balanced", "Equilibrado", 300000));
    career.allTeams.push_back(makeTeam("Segunda Medio A Active", "segunda division", 63, 2, 2, "Balanced", "Equilibrado", 280000));
    career.allTeams.push_back(makeTeam("Segunda Medio B Active", "segunda division", 61, 2, 2, "Balanced", "Equilibrado", 260000));
    career.allTeams.push_back(makeTeam("Segunda Fondo Active", "segunda division", 59, 2, 2, "Defensive", "Bloque bajo", 240000));

    auto setStanding = [](Team* team,
                          int points,
                          int wins,
                          int draws,
                          int goalsFor,
                          int goalsAgainst) {
        expect(team != nullptr,
               "La prueba completa de Primera B necesita equipos existentes.");
        if (!team) return;

        team->points = points;
        team->wins = wins;
        team->draws = draws;
        team->losses = max(0, 30 - wins - draws);
        team->goalsFor = goalsFor;
        team->goalsAgainst = goalsAgainst;
    };

    setStanding(career.findTeamByName("Primera Lider Active"), 70, 22, 4, 56, 22);
    setStanding(career.findTeamByName("Primera Medio Active"), 54, 16, 6, 43, 30);
    setStanding(career.findTeamByName("Primera Riesgo Active"), 29, 7, 8, 27, 45);
    setStanding(career.findTeamByName("Primera Fondo Active"), 20, 5, 5, 20, 51);

    const vector<int> pbPoints = {72, 63, 58, 54, 49, 44, 39, 34, 25, 16};
    for (size_t i = 0; i < primeraBTeams.size(); ++i) {
        setStanding(career.findTeamByName(primeraBTeams[i].first),
                    pbPoints[i],
                    max(3, pbPoints[i] / 3),
                    4,
                    52 - static_cast<int>(i) * 2,
                    22 + static_cast<int>(i) * 3);
    }

    setStanding(career.findTeamByName("Segunda Lider Active"), 66, 20, 6, 50, 24);
    setStanding(career.findTeamByName("Segunda Medio A Active"), 48, 14, 6, 39, 31);
    setStanding(career.findTeamByName("Segunda Medio B Active"), 36, 10, 6, 31, 38);
    setStanding(career.findTeamByName("Segunda Fondo Active"), 19, 4, 7, 20, 49);

    career.setActiveDivision("primera b");
    career.myTeam = career.findTeamByName("PB Campeon Active");
    expect(career.myTeam != nullptr,
           "El club usuario campeon de Primera B debe existir.");

    career.leagueTable.sortTable();

    const int startingSeason = career.currentSeason;

    SeasonTransitionSummary summary = endSeason(career);

    expect(summary.champion == "PB Campeon Active",
           "El lider de Primera B debe ser reconocido como campeon.");

    expect(summary.promotedTeams.size() == 2,
           "Primera B debe enviar exactamente dos clubes a Primera Division.");

    expect(find(summary.promotedTeams.begin(),
                summary.promotedTeams.end(),
                "PB Campeon Active") != summary.promotedTeams.end(),
           "El campeon de Primera B debe figurar entre los ascendidos.");

    string liguillaWinnerName;
    for (const string& name : summary.promotedTeams) {
        if (name != "PB Campeon Active") {
            liguillaWinnerName = name;
            break;
        }
    }

    expect(!liguillaWinnerName.empty(),
           "La liguilla debe producir un segundo ascendido distinto del campeon.");

    Team* champion = career.findTeamByName("PB Campeon Active");
    Team* liguillaWinner = career.findTeamByName(liguillaWinnerName);

    expect(champion && champion->division == "primera division",
           "El campeon de Primera B debe quedar en Primera Division.");

    expect(liguillaWinner && liguillaWinner->division == "primera division",
           "El ganador de la liguilla debe quedar en Primera Division.");

    long long liguillaInitialBudget = -1;
    for (const auto& entry : primeraBTeams) {
        if (entry.first == liguillaWinnerName) {
            liguillaInitialBudget = entry.second;
            break;
        }
    }

    expect(liguillaInitialBudget >= 0,
           "Debe poder recuperarse el presupuesto inicial del ganador de la liguilla.");

    expect(liguillaWinner &&
               liguillaWinner->budget == liguillaInitialBudget + 50000,
           "El ganador de la liguilla debe recibir el bonus de ascenso a Primera.");

    Team* primeraRiesgo = career.findTeamByName("Primera Riesgo Active");
    Team* primeraFondo = career.findTeamByName("Primera Fondo Active");

    expect(primeraRiesgo && primeraRiesgo->division == "primera b",
           "El penultimo de Primera debe bajar a Primera B para reemplazar un ascendido.");

    expect(primeraFondo && primeraFondo->division == "primera b",
           "El ultimo de Primera debe bajar a Primera B para reemplazar un ascendido.");

    Team* pbBottom = career.findTeamByName("PB Fondo Active");

    expect(pbBottom && pbBottom->division == "segunda division",
           "El ultimo de Primera B debe descender a Segunda.");

    // FOOTBALLITO_SEGUNDA_TESTS_1443
    const vector<string> segundaCandidates = {
        "Segunda Lider Active",
        "Segunda Medio A Active",
        "Segunda Medio B Active",
        "Segunda Fondo Active"
    };

    int promotedFromSegunda = 0;

    for (const string& name : segundaCandidates) {
        Team* team = career.findTeamByName(name);

        if (team && team->division == "primera b") {
            promotedFromSegunda++;
        }
    }

    Team* segundaChampion =
        career.findTeamByName("Segunda Lider Active");

    expect(promotedFromSegunda == 1,
           "Primera B debe recibir exactamente un ascendido de Segunda.");

    expect(segundaChampion &&
               segundaChampion->division == "primera b",
           "El lider de Segunda debe ocupar la plaza en Primera B.");

    expect(segundaChampion &&
               segundaChampion->budget == 300000 + 50000,
           "El campeon de Segunda debe recibir su bonus economico.");
    expect(career.myTeam == champion,
           "El club usuario debe seguir enlazado al mismo equipo despues del ascenso.");

    expect(career.myTeam && career.myTeam->division == "primera division",
           "El club usuario debe pertenecer a Primera Division despues del ascenso.");

    expect(career.activeDivision == "primera division",
           "La carrera debe cambiar automaticamente a Primera Division al ascender el club usuario.");

    expect(career.currentSeason == startingSeason + 1,
           "El ascenso debe avanzar correctamente a la temporada siguiente.");

    expect(career.currentWeek == 1,
           "La nueva temporada debe comenzar en la semana 1.");

    auto containsTeam = [](const vector<Team*>& teams, const string& name) {
        return any_of(teams.begin(), teams.end(), [&](const Team* team) {
            return team && team->name == name;
        });
    };

    expect(containsTeam(career.leagueTable.teams, "PB Campeon Active"),
           "La tabla activa de Primera debe incluir al club usuario ascendido.");

    expect(containsTeam(career.leagueTable.teams, liguillaWinnerName),
           "La tabla activa de Primera debe incluir al ganador de la liguilla.");

    expect(!containsTeam(career.leagueTable.teams, "Primera Fondo Active"),
           "La tabla activa de Primera no debe conservar al ultimo descendido.");

    expect(career.getDivisionTeams("primera division").size() == 4,
           "Primera Division debe conservar cuatro clubes tras dos ascensos y dos descensos.");

    expect(career.getDivisionTeams("primera b").size() == 10,
           "Primera B debe conservar diez clubes tras todos los intercambios.");

    expect(career.getDivisionTeams("segunda division").size() == 4,
           "Segunda debe conservar cuatro clubes tras el intercambio con Primera B.");
}
void testPrimeraAndPrimeraBFullPromotionRelegationSync() {
    Career career;
    career.currentSeason = 8;
    career.currentWeek = 34;
    career.managerName = "Full Promotion Sync Manager";

    career.allTeams.push_back(makeTeam("Primera Lider Full", "primera division", 74, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("Primera Medio Full", "primera division", 71, 3, 3, "Balanced", "Equilibrado", 800000));
    career.allTeams.push_back(makeTeam("Primera Riesgo Full", "primera division", 66, 2, 2, "Defensive", "Bloque bajo", 500000));
    career.allTeams.push_back(makeTeam("Primera Fondo Full", "primera division", 64, 2, 2, "Defensive", "Pausar juego", 470000));

    const vector<string> primeraBNames = {
        "PB Campeon Full",
        "PB Segundo Full",
        "PB Tercero Full",
        "PB Cuarto Full",
        "PB Quinto Full",
        "PB Sexto Full",
        "PB Septimo Full",
        "PB Octavo Full",
        "PB Noveno Full",
        "PB Fondo Full"
    };

    for (size_t i = 0; i < primeraBNames.size(); ++i) {
        career.allTeams.push_back(
            makeTeam(primeraBNames[i],
                     "primera b",
                     70 - static_cast<int>(i),
                     3,
                     3,
                     "Balanced",
                     "Equilibrado",
                     430000 - static_cast<long long>(i) * 10000));
    }

    career.allTeams.push_back(makeTeam("Segunda Lider Full", "segunda division", 68, 3, 3, "Balanced", "Equilibrado", 300000));
    career.allTeams.push_back(makeTeam("Segunda Medio A Full", "segunda division", 64, 2, 2, "Balanced", "Equilibrado", 270000));
    career.allTeams.push_back(makeTeam("Segunda Medio B Full", "segunda division", 62, 2, 2, "Balanced", "Equilibrado", 250000));
    career.allTeams.push_back(makeTeam("Segunda Fondo Full", "segunda division", 59, 2, 2, "Defensive", "Bloque bajo", 220000));

    auto setStanding = [](Team* team,
                          int points,
                          int wins,
                          int draws,
                          int goalsFor,
                          int goalsAgainst) {
        expect(team != nullptr,
               "La prueba completa de ascensos y descensos necesita equipos existentes.");
        if (!team) return;
        team->points = points;
        team->wins = wins;
        team->draws = draws;
        team->losses = max(0, 30 - wins - draws);
        team->goalsFor = goalsFor;
        team->goalsAgainst = goalsAgainst;
    };

    setStanding(career.findTeamByName("Primera Lider Full"), 70, 22, 4, 56, 21);
    setStanding(career.findTeamByName("Primera Medio Full"), 70, 21, 7, 43, 31);
    setStanding(career.findTeamByName("Primera Riesgo Full"), 27, 7, 6, 25, 46);
    setStanding(career.findTeamByName("Primera Fondo Full"), 18, 4, 6, 19, 53);

    const vector<int> pbPoints = {72, 63, 58, 54, 49, 44, 39, 34, 25, 16};
    for (size_t i = 0; i < primeraBNames.size(); ++i) {
        setStanding(career.findTeamByName(primeraBNames[i]),
                    pbPoints[i],
                    max(3, pbPoints[i] / 3),
                    4,
                    52 - static_cast<int>(i) * 2,
                    22 + static_cast<int>(i) * 3);
    }

    setStanding(career.findTeamByName("Segunda Lider Full"), 66, 20, 6, 50, 24);
    setStanding(career.findTeamByName("Segunda Medio A Full"), 48, 14, 6, 39, 31);
    setStanding(career.findTeamByName("Segunda Medio B Full"), 36, 10, 6, 31, 38);
    setStanding(career.findTeamByName("Segunda Fondo Full"), 19, 4, 7, 20, 49);

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Primera Lider Full");
    expect(career.myTeam != nullptr,
           "El club usuario de la prueba completa debe existir.");
    career.leagueTable.sortTable();

    SeasonTransitionSummary summary = endSeason(career);
    expect(!summary.lines.empty(),
           "El cierre completo debe producir un resumen de temporada.");

    bool sawPrimeraTitleFinal = false;
    for (const string& line : summary.lines) {
        if (line.find("Final por el titulo") != string::npos) {
            sawPrimeraTitleFinal = true;
            break;
        }
    }

    expect(sawPrimeraTitleFinal,
           "Primera Division debe disputar una final por el titulo si los dos primeros empatan en puntos.");
    expect(summary.champion == "Primera Lider Full" ||
               summary.champion == "Primera Medio Full",
           "El campeon de Primera debe ser uno de los dos clubes que disputaron la final.");

    Team* primeraRiesgo = career.findTeamByName("Primera Riesgo Full");
    Team* primeraFondo = career.findTeamByName("Primera Fondo Full");
    expect(primeraRiesgo && primeraRiesgo->division == "primera b",
           "El penultimo de Primera debe descender a Primera B.");
    expect(primeraFondo && primeraFondo->division == "primera b",
           "El ultimo de Primera debe descender a Primera B.");

    Team* pbChampion = career.findTeamByName("PB Campeon Full");
    expect(pbChampion && pbChampion->division == "primera division",
           "El campeon de Primera B debe ascender a Primera Division.");

    int promotedFromPrimeraB = 0;
    for (size_t i = 0; i < primeraBNames.size(); ++i) {
        Team* team = career.findTeamByName(primeraBNames[i]);
        if (team && team->division == "primera division") {
            promotedFromPrimeraB++;

            const long long initialBudget =
                430000 - static_cast<long long>(i) * 10000;
            expect(team->budget == initialBudget + 50000,
                   "Todo ascendido desde Primera B debe recibir el bonus economico aunque la division activa sea Primera.");
        }
    }
    expect(promotedFromPrimeraB == 2,
           "Primera Division debe recibir exactamente dos equipos desde Primera B.");

    Team* pbBottom = career.findTeamByName("PB Fondo Full");
    expect(pbBottom && pbBottom->division == "segunda division",
           "El ultimo de Primera B debe descender a Segunda aunque la division activa sea Primera.");
    // FOOTBALLITO_SEGUNDA_TESTS_1443
    const vector<pair<string, long long>> segundaCandidates = {
        {"Segunda Lider Full", 300000},
        {"Segunda Medio A Full", 270000},
        {"Segunda Medio B Full", 250000},
        {"Segunda Fondo Full", 220000}
    };

    int promotedFromSegunda = 0;

    for (const auto& candidate : segundaCandidates) {
        Team* team = career.findTeamByName(candidate.first);

        expect(team != nullptr,
               "La prueba debe conservar los clubes de Segunda.");

        if (team && team->division == "primera b") {
            promotedFromSegunda++;

            expect(
                team->budget == candidate.second + 50000,
                "El ascendido de Segunda debe recibir su bonus."
            );
        }
    }

    Team* segundaChampion =
        career.findTeamByName("Segunda Lider Full");

    expect(promotedFromSegunda == 1,
           "Primera B debe recibir un ascendido desde Segunda.");

    expect(segundaChampion &&
               segundaChampion->division == "primera b",
           "Debe ascender el lider de la tabla general de Segunda.");
expect(career.getDivisionTeams("primera division").size() == 4,
           "Primera Division debe conservar su cantidad de clubes tras dos ascensos y dos descensos.");
    expect(career.getDivisionTeams("primera b").size() == 10,
           "Primera B debe conservar su cantidad de clubes tras todos los intercambios.");
    expect(career.getDivisionTeams("segunda division").size() == 4,
           "Segunda debe conservar su cantidad de clubes tras el intercambio con Primera B.");
}
void testSeasonServiceReturnsStructuredWeekResult() {
    Career career;
    career.currentSeason = 3;
    career.currentWeek = 1;

    career.allTeams.push_back(makeTeam("Servicio Local", "primera division", 72, 4, 4, "Pressing", "Contra-presion", 650000));
    career.allTeams.push_back(makeTeam("Servicio Visita", "primera division", 69, 2, 2, "Defensive", "Bloque bajo", 520000));
    career.allTeams.push_back(makeTeam("Servicio Centro", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 500000));
    career.allTeams.push_back(makeTeam("Servicio Sur", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 470000));

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Servicio Local");
    expect(career.myTeam != nullptr, "El fixture del SeasonService debe tener club de usuario.");
    expect(!career.schedule.empty(), "El fixture del SeasonService debe crear calendario.");

    SeasonService service;
    SeasonStepResult result = service.simulateWeek(career);

    expect(result.ok, "SeasonService debe completar la simulacion semanal.");
    expect(result.week.ok, "WeekSimulationResult debe marcarse como exitoso.");
    expect(result.week.weekBefore == 1 && result.week.weekAfter == 2,
           "SeasonService debe avanzar exactamente una semana regular.");
    expect(result.week.seasonBefore == 3 && result.week.seasonAfter == 3,
           "Una fecha normal no debe cerrar la temporada.");
    expect(!result.week.messages.empty(), "SeasonService debe devolver mensajes estructurados.");
    expect(!result.week.lastMatchAnalysis.empty(), "SeasonService debe propagar el ultimo analisis de partido.");
}

void testOpponentReportExplainsNextFixture() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 1;

    career.allTeams.push_back(makeTeam("Reporte Azul", "primera division", 71, 4, 3, "Pressing", "Contra-presion", 600000));
    career.allTeams.push_back(makeTeam("Reporte Rival", "primera division", 69, 2, 4, "Counter", "Juego directo", 520000));
    career.allTeams.push_back(makeTeam("Reporte Centro", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 500000));
    career.allTeams.push_back(makeTeam("Reporte Sur", "primera division", 66, 2, 2, "Defensive", "Bloque bajo", 470000));

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Reporte Azul");
    expect(career.myTeam != nullptr, "El reporte rival necesita club usuario.");

    const string report = buildOpponentReport(career);
    expect(report.find("Sin informe rival disponible") == string::npos,
           "El informe rival no debe quedar vacio cuando existe una fecha activa.");
    expect(report.find("lineas") != string::npos, "El informe rival debe incluir lectura por lineas.");
    expect(report.find("alerta") != string::npos, "El informe rival debe incluir una vulnerabilidad o alerta.");
}

void testMatchAnalysisStoreProducesStructuredCareerData() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 4;
    career.allTeams.push_back(makeTeam("Analisis Local", "primera division", 72, 4, 4, "Pressing", "Contra-presion", 700000));
    career.allTeams.push_back(makeTeam("Analisis Rival", "primera division", 68, 2, 3, "Counter", "Juego directo", 620000));
    career.myTeam = &career.allTeams[0];

    const MatchResult result = match_engine::simulate(career.allTeams[0], career.allTeams[1], true, false).result;
    career_match_analysis::storeMatchAnalysis(career, career.allTeams[0], career.allTeams[1], result, false);

    expect(!career.lastMatchAnalysis.empty(), "El servicio de analisis debe guardar un resumen del ultimo partido.");
    expect(!career.lastMatchReportLines.empty(), "El servicio de analisis debe guardar lineas estructuradas del reporte.");
    expect(!career.lastMatchEvents.empty(), "El servicio de analisis debe guardar eventos del partido.");
    expect(!career.lastMatchPlayerOfTheMatch.empty(), "El servicio de analisis debe conservar la figura del partido.");

    const string detail = career_match_analysis::buildLastMatchInsightText(career, 3, 4);
    expect(detail.find("MatchReport") != string::npos, "La vista detallada debe incluir el bloque MatchReport.");
    expect(detail.find("MatchTimeline") != string::npos, "La vista detallada debe incluir el bloque MatchTimeline.");
}

void testMatchCenterServiceBuildsStructuredView() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 7;
    career.allTeams.push_back(makeTeam("Centro Local", "primera division", 73, 4, 4, "Pressing", "Contra-presion", 760000));
    career.allTeams.push_back(makeTeam("Centro Rival", "primera division", 69, 2, 3, "Counter", "Juego directo", 630000));
    career.myTeam = &career.allTeams[0];

    const MatchResult result = match_engine::simulate(career.allTeams[0], career.allTeams[1], true, false).result;
    career_match_analysis::storeMatchAnalysis(career, career.allTeams[0], career.allTeams[1], result, false);

    const MatchCenterView center = match_center_service::buildLastMatchCenter(career, 3, 4);
    expect(center.available, "El match center debe marcarse disponible tras almacenar un partido.");
    expect(!center.scoreboard.empty(), "El match center debe construir un marcador legible.");
    expect(center.metrics.size() >= 4, "El match center debe exponer metricas comparables.");
    expect(!center.phaseLines.empty(), "El match center debe conservar lectura por fases.");
    expect(!center.eventLines.empty(), "El match center debe conservar una timeline resumida.");
    expect(!career.lastMatchCenter.opponentName.empty(), "El snapshot persistente del ultimo partido debe llenarse.");
    expect(any_of(center.myHeatMap.begin(), center.myHeatMap.end(), [](int value) { return value > 0; }) ||
               any_of(center.oppHeatMap.begin(), center.oppHeatMap.end(), [](int value) { return value > 0; }),
           "El analisis postpartido debe conservar el mapa de calor final.");
    expect(!center.playerStatLines.empty(),
           "El analisis postpartido debe conservar estadisticas avanzadas por jugador.");
    expect(!center.timelineLines.empty(),
           "El analisis postpartido debe conservar la linea temporal estructurada.");

    const string formattedCenter = match_center_service::formatLastMatchCenter(career, 3, 4);
    expect(formattedCenter.find("Valoraciones:") != string::npos,
           "El match center postpartido debe mostrar las valoraciones finales de los jugadores.");
    expect(formattedCenter.find("Estadisticas avanzadas:") != string::npos,
           "El match center postpartido debe mostrar estadisticas avanzadas.");
    expect(formattedCenter.find("Mapa de calor por zonas") != string::npos,
           "El match center postpartido debe mostrar el mapa de calor.");
    expect(formattedCenter.find("Linea temporal del partido") != string::npos,
           "El match center postpartido debe mostrar la linea temporal estructurada.");
}

void testDressingRoomServiceFlagsPromiseAndFatigueRisk() {
    Career career;
    career.currentSeason = 4;
    career.currentWeek = 8;
    career.allTeams.push_back(makeTeam("Vestuario Unido", "primera division", 70, 4, 4, "Pressing", "Contra-presion", 720000));
    career.myTeam = &career.allTeams[0];

    Player& starter = career.myTeam->players[1];
    starter.promisedRole = "Titular";
    starter.startsThisSeason = 1;
    starter.happiness = 44;
    starter.fitness = 53;
    starter.contractWeeks = 10;

    Player& rotation = career.myTeam->players[2];
    rotation.promisedRole = "Rotacion";
    rotation.startsThisSeason = 0;
    rotation.happiness = 42;
    rotation.fitness = 56;

    const DressingRoomSnapshot snapshotBefore =
        dressing_room_service::buildSnapshot(*career.myTeam, career.currentWeek);
    expect(snapshotBefore.promiseRiskCount >= 2, "El snapshot debe detectar promesas en riesgo.");
    expect(snapshotBefore.fatigueRiskCount >= 2, "El snapshot debe detectar jugadores fundidos.");

    const DressingRoomSnapshot snapshotAfter = dressing_room_service::applyWeeklyUpdate(career, 0);
    expect(snapshotAfter.lowMoraleCount >= 2, "La actualizacion semanal debe reflejar mal clima.");
    expect(!snapshotAfter.summary.empty(), "La actualizacion semanal debe devolver un resumen de vestuario.");
    expect(career.newsFeed.size() > 0, "Una semana conflictiva debe dejar noticia de vestuario.");
}

void testDressingRoomSnapshotTracksSocialTension() {
    Career career;
    career.currentSeason = 5;
    career.currentWeek = 9;
    career.allTeams.push_back(makeTeam("Grupo Quebrado", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 710000));
    career.myTeam = &career.allTeams[0];

    for (int idx : {1, 2, 3}) {
        Player& player = career.myTeam->players[static_cast<size_t>(idx)];
        player.happiness = 39;
        player.startsThisSeason = 0;
        player.unhappinessWeeks = 4;
        player.wantsToLeave = true;
    }
    career.myTeam->players[0].leadership = 80;
    career.myTeam->players[0].happiness = 67;

    const DressingRoomSnapshot snapshot = dressing_room_service::buildSnapshot(*career.myTeam, career.currentWeek);
    expect(snapshot.socialTension >= 4, "El snapshot debe medir tension social cuando se acumulan focos de conflicto.");
    expect(snapshot.coreGroupSize >= 2, "El vestuario debe identificar un grupo dominante.");
    expect(find(snapshot.groups.begin(), snapshot.groups.end(), string("Frustrados: 3")) != snapshot.groups.end(),
           "Los jugadores conflictivos deben agruparse como foco social visible.");
}

void testScoutingConfidenceReflectsStaffQuality() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 3;
    career.allTeams.push_back(makeTeam("Club Scout", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 1500000));
    career.allTeams.push_back(makeTeam("Club Fuente", "primera division", 72, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("Club Apoyo", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 850000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Club Scout");
    expect(career.myTeam != nullptr, "La prueba de scouting necesita club usuario.");

    career.myTeam->scoutingChief = 45;
    career.myTeam->budget = 1500000;
    const ScoutingSessionResult low = runScoutingSessionService(career, "Todas", "MED");
    expect(low.service.ok && !low.candidates.empty(), "El scouting debe devolver candidatos en el escenario base.");
    const int lowConfidence = low.candidates.front().confidence;
    expect(low.candidates.front().salaryExpectation > 0,
           "El informe debe exponer una expectativa salarial utilizable.");
    expect(!low.candidates.front().riskLabel.empty(), "El informe debe etiquetar el riesgo del objetivo.");

    career.myTeam->scoutingChief = 88;
    career.myTeam->budget = 1500000;
    const ScoutingSessionResult high = runScoutingSessionService(career, "Todas", "MED");
    expect(high.service.ok && !high.candidates.empty(), "El scouting de alto nivel debe devolver candidatos.");
    expect(high.candidates.front().confidence > lowConfidence,
           "Un mejor jefe de scouting debe elevar la confianza del informe.");
}

void testSeasonTransitionResolvesCarryoverPromises() {
    Career career;
    career.currentSeason = 6;
    career.currentWeek = 34;
    career.managerName = "Manager Promesas";
    career.managerReputation = 66;

    career.allTeams.push_back(makeTeam("Promesa Capital", "primera division", 75, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("Promesa Norte", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 760000));
    career.allTeams.push_back(makeTeam("Promesa Sur", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 580000));
    career.allTeams.push_back(makeTeam("Promesa Costa", "primera division", 66, 2, 2, "Defensive", "Pausar juego", 560000));
    career.allTeams.push_back(makeTeam("Ascenso A", "primera b", 69, 3, 3, "Balanced", "Equilibrado", 420000));
    career.allTeams.push_back(makeTeam("Ascenso B", "primera b", 68, 3, 3, "Balanced", "Equilibrado", 400000));
    career.allTeams.push_back(makeTeam("Ascenso C", "primera b", 64, 2, 2, "Balanced", "Equilibrado", 330000));
    career.allTeams.push_back(makeTeam("Ascenso D", "primera b", 63, 2, 2, "Balanced", "Equilibrado", 320000));

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Promesa Capital");
    expect(career.myTeam != nullptr, "La prueba de transicion necesita club usuario.");

    career.myTeam->players[1].name = "Promesa Tardia";
    career.myTeam->players[1].promisedRole = "Titular";
    career.myTeam->players[1].startsThisSeason = 1;
    career.activePromises.push_back({"Promesa Tardia", "Minutos", "Titular", 30, 40, 1, false, false});

    const vector<int> points = {70, 61, 29, 24};
    for (int i = 0; i < career.getActiveTeamCount(); ++i) {
        Team* activeTeam = career.getActiveTeamAt(i);
        expect(activeTeam != nullptr, "La prueba necesita equipos activos validos.");
        if (!activeTeam) continue;
        activeTeam->points = points[static_cast<size_t>(i)];
        activeTeam->goalsFor = 31 - i * 3;
        activeTeam->goalsAgainst = 12 + i * 4;
        activeTeam->wins = points[static_cast<size_t>(i)] / 3;
    }
    career.leagueTable.sortTable();

    SeasonTransitionSummary summary = endSeason(career);
    const string lines = joinLines(summary.lines);
    expect(lines.find("Promesas cerradas al final del curso") != string::npos,
           "La transicion debe cerrar promesas pendientes antes de resetear la temporada.");
    expect(lines.find("Promesa rota:") != string::npos || lines.find("Promesa cerrada:") != string::npos,
           "La transicion debe explicar como se resolvio la promesa arrastrada.");
}

void testWorldLegacyReportStatistics1454N8() {
    // FOOTBALLITO_WORLD_LEGACY_TEST_1454N8
    const std::vector<std::string> report = {
        "Clima: Despejado | xG 4.34 - 5.36",
        "Estadisticas: Tiros 12-14, Tiros al arco 6-7, Posesion 48%-52%, Corners 12-15"
    };

    const auto parsed =
        footballito_world_legacy_report_1454n8::parse(
            report, 12, 14
        );

    expect(
        parsed.hasShotsOnTarget &&
        parsed.homeShotsOnTarget == 6 &&
        parsed.awayShotsOnTarget == 7,
        "Debe recuperar correctamente los tiros al arco historicos."
    );

    expect(
        parsed.hasXg &&
        parsed.homeXgLabel == "4.34" &&
        parsed.awayXgLabel == "5.36" &&
        parsed.homeXgTenths == 43 &&
        parsed.awayXgTenths == 54,
        "Debe recuperar el xG sin perder los decimales originales."
    );

    const auto invalid =
        footballito_world_legacy_report_1454n8::parse(
            {
                "Estadisticas: Tiros 12-14, Tiros al arco 30-7",
                "Clima: Despejado | xG 4.34 - 5.36"
            },
            12, 14
        );

    expect(
        !invalid.hasShotsOnTarget && invalid.hasXg,
        "Debe rechazar tiros imposibles sin perder otros datos validos."
    );

    const auto missing =
        footballito_world_legacy_report_1454n8::parse(
            {"Informe sin estadisticas"}, 12, 14
        );

    expect(
        !missing.hasShotsOnTarget && !missing.hasXg,
        "No debe inventar estadisticas ausentes."
    );

    const auto ambiguous =
        footballito_world_legacy_report_1454n8::parse(
            {
                "Clima: Despejado | xG 4.34 - 5.36",
                "Clima: Despejado | xG 3.10 - 2.40"
            },
            12, 14
        );

    expect(
        !ambiguous.hasXg,
        "No debe elegir arbitrariamente entre valores contradictorios."
    );
}

void testSaveLoadRoundTripPreservesCareerState() {
    const string savePath = processScopedTestPath("saves/test_roundtrip_save.txt");

    Career original;
    original.currentSeason = 8;
    original.currentWeek = 5;
    original.currentDay = 4;
    original.managerName = "Arquitecto|Senior";
    original.managerReputation = 77;
    original.boardConfidence = 66;
    original.boardExpectedFinish = 3;
    original.boardBudgetTarget = 250000;
    original.boardYouthTarget = 2;
    original.boardWarningWeeks = 1;
    original.boardMonthlyObjective = "Sumar; al menos ^6 puntos | en 4 semanas";
    original.boardMonthlyTarget = 6;
    original.boardMonthlyProgress = 4;
    original.boardMonthlyDeadlineWeek = 8;
    original.lastMatchAnalysis = "Control total | del mediocampo; con ajuste^final";
    original.lastMatchReportLines = {"Claves| se domino el mediocampo", "Fatiga; el rival llego roto", "Disciplina^ sin expulsiones"};
    original.lastMatchEvents = {"12' Gol | de prueba", "64' Ajuste; tactico", "88' Atajada ^ clave"};
    original.lastMatchPlayerOfTheMatch = "Jugador|Persistente";
    original.lastMatchCenter.competitionLabel = "Liga";
    original.lastMatchCenter.opponentName = "Club Destino";
    original.lastMatchCenter.venueLabel = "Local";
    original.lastMatchCenter.myGoals = 2;
    original.lastMatchCenter.oppGoals = 1;
    original.lastMatchCenter.myShots = 11;
    original.lastMatchCenter.oppShots = 8;
    original.lastMatchCenter.myShotsOnTarget = 5;
    original.lastMatchCenter.oppShotsOnTarget = 3;
    original.lastMatchCenter.myPossession = 56;
    original.lastMatchCenter.oppPossession = 44;
    original.lastMatchCenter.myCorners = 6;
    original.lastMatchCenter.oppCorners = 2;
    original.lastMatchCenter.mySubstitutions = 4;
    original.lastMatchCenter.oppSubstitutions = 5;
    original.lastMatchCenter.myExpectedGoalsTenths = 17;
    original.lastMatchCenter.oppExpectedGoalsTenths = 9;
    original.lastMatchCenter.weather = "Despejado; viento";
    original.lastMatchCenter.dominanceSummary = "El local controlo | la zona media.";
    original.lastMatchCenter.tacticalSummary = "La presion alta sostuvo recuperaciones ^altas.";
    original.lastMatchCenter.fatigueSummary = "El rival llego; fundido al cierre.";
    original.lastMatchCenter.postMatchImpact = "Moral +3 | / -2";
    original.lastMatchCenter.phaseSummaries = {"1-15: domina | Club Persistencia", "16-30: domina ^ Club Persistencia"};
    original.lastMatchCenter.playerRatingLines = {
        "Jugador Persistente | Club Persistencia | 8.4",
        "Jugador Rival | Club Destino | 7.8"
    };
    original.lastMatchCenter.myHeatMap = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    original.lastMatchCenter.oppHeatMap = {9, 8, 7, 6, 5, 4, 3, 2, 1};
    original.lastMatchCenter.playerStatLines = {
        "Jugador Persistente | Club Persistencia | Nota 8.4 | Tiros 4 | Al arco 3 | Goles 2 | xG 1.25 | Atajadas 0 | TA 1 | TR 0",
        "Arquero Rival | Club Destino | Nota 7.7 | Tiros 0 | Al arco 0 | Goles 0 | xG 0.00 | Atajadas 5 | TA 0 | TR 0"
    };
    original.lastMatchCenter.timelineLines = {
        "12' Club Persistencia: remate peligroso",
        "45' Club Destino: tarjeta amarilla",
        "78' Club Persistencia: gol decisivo"
    };
    original.newsFeed.push_back("T8-F5: Noticia| de prueba;");
    original.managerInbox.push_back("[Resumen] T8-F5: Bandeja| de manager");
    original.scoutingAssignments.push_back({"Sur", "DEF", "Urgente", 2, 61});
    original.scoutInbox.push_back("Informe^ de ojeo");
    original.scoutingShortlist.push_back("Promesa| del norte; central");
    original.history.push_back({7, "primera division", "Club Persistencia", 2, "Club Persistencia", "Ascenso| Norte", "Descenso; Sur", "Nota ^ historica"});
    original.activePromises.push_back({"Proyecto Norte", "Minutos", "Proyecto", 5, 10, 2, false, false});
    original.historicalRecords.push_back({"Primera Division - Mas puntos", "Club Persistencia", "Club Persistencia", 7, 71, "Puntos en una temporada"});
    original.pendingTransfers.push_back({"Jugador| Pendiente", "Club Persistencia", "Club Destino", 9, 0, 120000, 9000, 104, false, false, "Titular^"});

    original.managerStress = initializeManagerStress();
    original.managerStress.stressLevel = 82;
    original.managerStress.energy = 64;
    original.managerStress.mentalFortitude = 73;
    original.infrastructure.levels.trainingGround = 4;
    original.infrastructure.levels.youthAcademy = 3;
    original.infrastructure.levels.medical = 4;
    original.infrastructure.levels.stadium = 3;
    original.infrastructure.levels.facilities = 2;
    original.debtStatus.totalDebt = 420000;
    original.debtStatus.debtSeverity = 38;
    original.debtStatus.weeksUntilSeizure = 5;
    SocialGroup clique;
    clique.id = "lideres";
    clique.name = "Lideres";
    clique.memberNames = {"Jugador Persistente", "Jugador Recluta"};
    clique.cohesion = 68;
    clique.moralBoost = 6;
    clique.personality = "leadership";
    original.dressingRoomDynamics.cliques.push_back(clique);
    RivalAI rival;
    rival.personality.teamName = "Club Destino";
    rival.personality.playstyle = "aggressive";
    rival.personality.adaptability = 80;
    rival.personality.tactical_awareness = 72;
    rival.personality.unpredictability = 28;
    RivalMemory rivalMemory;
    rivalMemory.opponentName = "Club Persistencia";
    rivalMemory.matchesPlayed = 2;
    rivalMemory.wins = 1;
    rivalMemory.draws = 0;
    rivalMemory.losses = 1;
    rivalMemory.favoredFormations = {"4-3-3"};
    rivalMemory.favoredTactics = {"aggressive"};
    rivalMemory.commonPlayPattern = "pressing_high";
    rivalMemory.identifiedWeaknesses = {"weak_defense"};
    rivalMemory.identifiedStrengths = {"fast_attack"};
    rivalMemory.lastMatchOutcome = -1;
    rivalMemory.consecutiveVsThisTeam = 1;
    rival.memoryBank.push_back(rivalMemory);
    original.rivalAIMap["Club Destino"] = rival;

    original.allTeams.push_back(makeTeam("Club Persistencia", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    original.allTeams.push_back(makeTeam("Club Destino", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 650000));
    original.setActiveDivision("primera division");
    original.myTeam = original.findTeamByName("Club Persistencia");
    expect(original.myTeam != nullptr, "El fixture de persistencia debe tener club de usuario.");
    original.myTeam->players[0].moraleMomentum = 7;
    original.myTeam->players[0].fatigueLoad = 31;
    original.myTeam->players[0].unhappinessWeeks = 2;
    original.myTeam->players[0].promisedPosition = "DEF";
    original.myTeam->players[0].socialGroup = "Lideres";
    original.myTeam->players[0].roleDuty = "Ataque";
    original.myTeam->players[0].individualInstruction = "Marcar fuerte";
    original.myTeam->players[0].personality = "Adaptable";
    original.myTeam->players[0].discipline = 81;
    original.myTeam->players[0].injuryProneness = 22;
    original.myTeam->players[0].adaptation = 77;
    original.myTeam->players[0].lastRenewedSeason =
        original.currentSeason;
    original.myTeam->headCoachName = "DT Persistente";
    original.myTeam->headCoachStyle = "Presion";
    original.myTeam->headCoachTenureWeeks = 28;
    original.myTeam->jobSecurity = 47;
    original.myTeam->transferPolicy = "Cantera y valor futuro";
    original.myTeam->scoutingRegions = {"Metropolitana", "Sur", "Internacional"};
    original.myTeam->assistantCoachName = "Ayudante Persistente";
    original.myTeam->fitnessCoachName = "PF Persistente";
    original.myTeam->scoutingChiefName = "Scout Persistente";
    original.myTeam->youthCoachName = "Juveniles Persistente";
    original.myTeam->medicalChiefName = "Medico Persistente";
    original.myTeam->goalkeepingCoachName = "Arqueros Persistente";
    original.myTeam->performanceAnalystName = "Analista Persistente";
    expect(original.myTeam->headCoachTenureWeeks == 28 &&
               original.myTeam->assistantCoachName == "Ayudante Persistente",
           "El fixture debe sembrar tenure y staff nominal antes del guardado.");
    original.saveFile = savePath;

    // FOOTBALLITO_WORLD_PERSISTENCE_TEST_1454N5
    // Tres formatos de historial: nuevo, detallado antiguo y basico.
    WorldMatchRecord worldAdvanced1454N5{};
    worldAdvanced1454N5.season = 2026;
    worldAdvanced1454N5.week = 8;
    worldAdvanced1454N5.round = 8;
    worldAdvanced1454N5.playedDate = "23/10/2026";
    worldAdvanced1454N5.divisionId = "primera division";
    worldAdvanced1454N5.competition = "Liga";
    worldAdvanced1454N5.homeTeam = "Local Prueba 1454N5";
    worldAdvanced1454N5.awayTeam = "Visitante Prueba 1454N5";
    worldAdvanced1454N5.homeGoals = 2;
    worldAdvanced1454N5.awayGoals = 1;
    worldAdvanced1454N5.hasDetailedReport = true;
    worldAdvanced1454N5.homeShots = 13;
    worldAdvanced1454N5.awayShots = 8;
    worldAdvanced1454N5.homePossession = 56;
    worldAdvanced1454N5.awayPossession = 44;
    worldAdvanced1454N5.homeCorners = 5;
    worldAdvanced1454N5.awayCorners = 2;
    worldAdvanced1454N5.homeSubstitutions = 3;
    worldAdvanced1454N5.awaySubstitutions = 4;
    worldAdvanced1454N5.playerOfMatch = "Figura Prueba";
    worldAdvanced1454N5.weather = "Soleado";
    worldAdvanced1454N5.events = {
        "12' Remate del local",
        "76' Gol del visitante"
    };
    worldAdvanced1454N5.reportLines = {
        "Informe de persistencia",
        "Detalle | con separador ^ de prueba"
    };
    worldAdvanced1454N5.hasAdvancedStatistics = true;
    worldAdvanced1454N5.homeShotsOnTarget = 7;
    worldAdvanced1454N5.awayShotsOnTarget = 3;
    worldAdvanced1454N5.homeExpectedGoalsTenths = 23;
    worldAdvanced1454N5.awayExpectedGoalsTenths = 9;

    original.worldMatchHistory.push_back(worldAdvanced1454N5);

    WorldMatchRecord worldLegacy1454N5 = worldAdvanced1454N5;
    worldLegacy1454N5.homeTeam = "Detallado Antiguo 1454N5";
    worldLegacy1454N5.hasAdvancedStatistics = false;
    original.worldMatchHistory.push_back(worldLegacy1454N5);

    WorldMatchRecord worldBasic1454N5{};
    worldBasic1454N5.season = 2026;
    worldBasic1454N5.week = 7;
    worldBasic1454N5.round = 7;
    worldBasic1454N5.homeTeam = "Basico Antiguo 1454N5";
    worldBasic1454N5.awayTeam = "Rival Basico 1454N5";
    worldBasic1454N5.homeGoals = 1;
    worldBasic1454N5.awayGoals = 0;
    worldBasic1454N5.hasDetailedReport = false;
    original.worldMatchHistory.push_back(worldBasic1454N5);

    expect(original.saveCareer(), "El guardado roundtrip debe completarse.");

    Career loaded;
    loaded.saveFile = savePath;
    expect(loaded.loadCareer(), "La carga roundtrip debe completarse.");
    // FOOTBALLITO_WORLD_VERIFY_1454N5
    expect(
        loaded.worldMatchHistory.size() ==
            original.worldMatchHistory.size(),
        "El historial global debe conservar su cantidad de partidos."
    );

    expect(
        loaded.worldMatchHistory.size() >= 3,
        "La prueba debe recuperar los tres registros historicos."
    );

    const size_t worldCount1454N5 =
        loaded.worldMatchHistory.size();

    const WorldMatchRecord& advancedLoaded1454N5 =
        loaded.worldMatchHistory[worldCount1454N5 - 3];

    expect(
        advancedLoaded1454N5.homeTeam ==
            "Local Prueba 1454N5" &&
        advancedLoaded1454N5.homeGoals == 2 &&
        advancedLoaded1454N5.awayGoals == 1,
        "El resultado avanzado debe conservarse."
    );

    expect(
        advancedLoaded1454N5.hasDetailedReport &&
        advancedLoaded1454N5.hasAdvancedStatistics &&
        advancedLoaded1454N5.homeShotsOnTarget == 7 &&
        advancedLoaded1454N5.awayShotsOnTarget == 3 &&
        advancedLoaded1454N5.homeExpectedGoalsTenths == 23 &&
        advancedLoaded1454N5.awayExpectedGoalsTenths == 9,
        "Los tiros al arco y xG deben sobrevivir al guardado y carga."
    );

    expect(
        advancedLoaded1454N5.events.size() == 2 &&
        advancedLoaded1454N5.reportLines.size() == 2 &&
        advancedLoaded1454N5.reportLines[1] ==
            "Detalle | con separador ^ de prueba",
        "El informe avanzado no debe perder sus textos."
    );

    const WorldMatchRecord& legacyLoaded1454N5 =
        loaded.worldMatchHistory[worldCount1454N5 - 2];

    expect(
        legacyLoaded1454N5.homeTeam ==
            "Detallado Antiguo 1454N5" &&
        legacyLoaded1454N5.hasDetailedReport &&
        !legacyLoaded1454N5.hasAdvancedStatistics &&
        legacyLoaded1454N5.homeShots == 13 &&
        legacyLoaded1454N5.homeShotsOnTarget == 0 &&
        legacyLoaded1454N5.homeExpectedGoalsTenths == 0,
        "El historial detallado antiguo debe continuar siendo compatible."
    );

    const WorldMatchRecord& basicLoaded1454N5 =
        loaded.worldMatchHistory[worldCount1454N5 - 1];

    expect(
        basicLoaded1454N5.homeTeam == "Basico Antiguo 1454N5" &&
        basicLoaded1454N5.homeGoals == 1 &&
        !basicLoaded1454N5.hasDetailedReport &&
        !basicLoaded1454N5.hasAdvancedStatistics,
        "El historial basico antiguo debe continuar siendo compatible."
    );

    expect(loaded.currentDay == original.currentDay,
           "La carga debe conservar el dia de la semana.");
    expect(loaded.managerName == original.managerName, "La carga debe preservar el nombre del manager.");
    expect(loaded.managerReputation == original.managerReputation, "La carga debe preservar la reputacion del manager.");
    expect(loaded.boardConfidence == original.boardConfidence, "La carga debe preservar confianza de directiva.");
    expect(loaded.lastMatchAnalysis == original.lastMatchAnalysis, "La carga debe preservar el ultimo analisis de partido.");
    expect(loaded.lastMatchReportLines.size() == original.lastMatchReportLines.size(),
           "La carga debe preservar el reporte estructurado del ultimo partido.");
    expect(loaded.lastMatchEvents.size() == original.lastMatchEvents.size(),
           "La carga debe preservar la timeline del ultimo partido.");
    expect(loaded.lastMatchPlayerOfTheMatch == original.lastMatchPlayerOfTheMatch,
           "La carga debe preservar la figura del ultimo partido.");
    expect(loaded.lastMatchCenter.opponentName == original.lastMatchCenter.opponentName,
           "La carga debe preservar el snapshot del match center.");
    expect(loaded.lastMatchCenter.phaseSummaries.size() == original.lastMatchCenter.phaseSummaries.size(),
           "La carga debe preservar las fases resumidas del match center.");
    expect(loaded.lastMatchCenter.playerRatingLines == original.lastMatchCenter.playerRatingLines,
           "La carga debe preservar las valoraciones finales del match center.");
    expect(loaded.lastMatchCenter.myHeatMap == original.lastMatchCenter.myHeatMap,
           "La carga debe preservar el mapa de calor del equipo.");
    expect(loaded.lastMatchCenter.oppHeatMap == original.lastMatchCenter.oppHeatMap,
           "La carga debe preservar el mapa de calor del rival.");
    expect(loaded.lastMatchCenter.playerStatLines == original.lastMatchCenter.playerStatLines,
           "La carga debe preservar las estadisticas avanzadas del match center.");
    expect(loaded.lastMatchCenter.timelineLines == original.lastMatchCenter.timelineLines,
           "La carga debe preservar la linea temporal estructurada del match center.");
    expect(loaded.history.size() == 1 && loaded.history.front().champion == "Club Persistencia",
           "La carga debe preservar historial de temporada.");
    expect(!loaded.managerInbox.empty() && loaded.managerInbox.front().find("Bandeja") != string::npos,
           "La carga debe preservar la bandeja del manager.");
    expect(!loaded.activePromises.empty() && loaded.activePromises.front().category == "Minutos",
           "La carga debe preservar promesas activas.");
    expect(!loaded.historicalRecords.empty() && loaded.historicalRecords.front().value == 71,
           "La carga debe preservar records historicos.");
    expect(loaded.myTeam != nullptr && loaded.myTeam->name == "Club Persistencia",
           "La carga debe restaurar el club controlado.");
    expect(loaded.myTeam->players[0].moraleMomentum == 7 &&
               loaded.myTeam->players[0].fatigueLoad == 31 &&
               loaded.myTeam->players[0].promisedPosition == "DEF" &&
               loaded.myTeam->players[0].roleDuty == "Ataque" &&
               loaded.myTeam->players[0].individualInstruction == "Marcar fuerte",
           "La carga debe preservar momento, carga, duty, instruccion y promesa de posicion del jugador.");
    expect(loaded.myTeam->players[0].personality == "Adaptable" &&
               loaded.myTeam->players[0].discipline == 81 &&
               loaded.myTeam->players[0].injuryProneness == 22 &&
               loaded.myTeam->players[0].adaptation == 77,
           "La carga debe preservar atributos avanzados del jugador.");
    expect(
        loaded.myTeam->players[0].lastRenewedSeason ==
            original.currentSeason,
        "Guardar y cargar debe conservar la temporada de renovacion."
    );

    const std::string renewedPlayerName =
        loaded.myTeam->players[0].name;

    const long long budgetBeforeRetry =
        loaded.myTeam->budget;

    const long long wageBeforeRetry =
        loaded.myTeam->players[0].wage;

    const int weeksBeforeRetry =
        loaded.myTeam->players[0].contractWeeks;

    const long long clauseBeforeRetry =
        loaded.myTeam->players[0].releaseClause;

    const size_t promisesBeforeRetry =
        loaded.activePromises.size();

    const ServiceResult retry =
        renewPlayerContractService(
            loaded,
            renewedPlayerName,
            NegotiationProfile::Balanced,
            NegotiationPromise::Starter
        );

    expect(
        !retry.ok &&
            joinLines(retry.messages).find("ya ha renovado") !=
                std::string::npos,
        "La renovacion repetida debe rechazarse tras cargar."
    );

    expect(
        loaded.myTeam->budget == budgetBeforeRetry &&
        loaded.myTeam->players[0].wage == wageBeforeRetry &&
        loaded.myTeam->players[0].contractWeeks == weeksBeforeRetry &&
        loaded.myTeam->players[0].releaseClause == clauseBeforeRetry &&
        loaded.activePromises.size() == promisesBeforeRetry,
        "Un intento de renovacion bloqueado no debe alterar "
        "contratos, presupuesto ni promesas."
    );

    expect(
        loaded.myTeam->players[0].lastRenewedSeason !=
            loaded.currentSeason + 1,
        "El registro de renovacion no debe bloquear "
        "automaticamente la temporada siguiente."
    );

    expect(loaded.myTeam->headCoachName == "DT Persistente" &&
               loaded.myTeam->transferPolicy == "Cantera y valor futuro" &&
               loaded.myTeam->scoutingRegions.size() == 3 &&
               loaded.myTeam->headCoachTenureWeeks == 28,
           "La carga debe preservar metadata de entrenador, politica, red de scouting y antiguedad del club.");
    expect(loaded.myTeam->assistantCoachName == "Ayudante Persistente" &&
               loaded.myTeam->performanceAnalystName == "Analista Persistente",
           "La carga debe preservar el staff con nombre propio.");
    expect(!loaded.pendingTransfers.empty() && loaded.pendingTransfers.front().toTeam == "Club Destino",
           "La carga debe preservar fichajes pendientes.");
    expect(!loaded.scoutingAssignments.empty() && loaded.scoutingAssignments.front().region == "Sur",
           "La carga debe preservar asignaciones activas de scouting.");
    expect(loaded.managerStress.stressLevel == original.managerStress.stressLevel &&
               loaded.managerStress.energy == original.managerStress.energy &&
               loaded.managerStress.mentalFortitude == original.managerStress.mentalFortitude,
           "La carga debe preservar el estado de estres del manager.");
    expect(loaded.infrastructure.levels.trainingGround == original.infrastructure.levels.trainingGround &&
               loaded.infrastructure.levels.youthAcademy == original.infrastructure.levels.youthAcademy &&
               loaded.infrastructure.levels.medical == original.infrastructure.levels.medical &&
               loaded.infrastructure.levels.stadium == original.infrastructure.levels.stadium &&
               loaded.infrastructure.levels.facilities == original.infrastructure.levels.facilities,
           "La carga debe preservar el estado de infraestructura.");
    expect(loaded.debtStatus.totalDebt == original.debtStatus.totalDebt &&
               loaded.debtStatus.debtSeverity == original.debtStatus.debtSeverity &&
               loaded.debtStatus.weeksUntilSeizure == original.debtStatus.weeksUntilSeizure,
           "La carga debe preservar el estado de la deuda.");
    expect(loaded.dressingRoomDynamics.cliques.size() == original.dressingRoomDynamics.cliques.size() &&
               !loaded.dressingRoomDynamics.cliques.empty() &&
               loaded.dressingRoomDynamics.cliques.front().name == original.dressingRoomDynamics.cliques.front().name &&
               loaded.dressingRoomDynamics.cliques.front().cohesion == original.dressingRoomDynamics.cliques.front().cohesion,
           "La carga debe preservar el dinamismo del vestuario.");
    expect(loaded.rivalAIMap.size() == original.rivalAIMap.size() &&
               loaded.rivalAIMap.begin()->second.personality.teamName == original.rivalAIMap.begin()->second.personality.teamName &&
               loaded.rivalAIMap.begin()->second.memoryBank.size() == original.rivalAIMap.begin()->second.memoryBank.size() &&
               loaded.rivalAIMap.begin()->second.memoryBank.front().commonPlayPattern == original.rivalAIMap.begin()->second.memoryBank.front().commonPlayPattern,
           "La carga debe preservar la memoria y configuracion de la IA rival.");

    expect(loaded.boardMonthlyObjective == original.boardMonthlyObjective &&
               loaded.boardMonthlyTarget == original.boardMonthlyTarget &&
               loaded.boardMonthlyProgress == original.boardMonthlyProgress &&
               loaded.boardMonthlyDeadlineWeek == original.boardMonthlyDeadlineWeek,
           "Los objetivos normales deben conservarse al guardar y cargar.");

    // El identificador estable prevalece sobre la descripcion.
    const string customObjective = "Plan especial de descanso del plantel";

    expect(boardObjectiveTypeFromText(customObjective) ==
               BoardObjectiveType::Unknown,
           "El texto personalizado no debe revelar el tipo del objetivo.");

    expect(string(boardObjectiveStableId(BoardObjectiveType::Recovery)) ==
               "recovery" &&
               boardObjectiveTypeFromStableId("recovery") ==
                   BoardObjectiveType::Recovery,
           "El identificador de recuperacion debe convertirse en ambos sentidos.");

    const string stableSavePath = processScopedTestPath(
        "saves/test_stable_board_objective.txt");

    original.boardMonthlyObjective = customObjective;
    original.boardMonthlyObjectiveType = BoardObjectiveType::Recovery;
    original.boardMonthlyTarget = 1;
    original.boardMonthlyProgress = 0;
    original.boardMonthlyDeadlineWeek = original.currentWeek + 3;
    original.saveFile = stableSavePath;

    expect(original.saveCareer(),
           "Debe guardarse el objetivo con identificador estable.");

    Career stableLoaded;
    stableLoaded.saveFile = stableSavePath;

    expect(stableLoaded.loadCareer(),
           "Debe cargarse el objetivo con identificador estable.");

    expect(stableLoaded.boardMonthlyObjective == customObjective &&
               stableLoaded.boardMonthlyObjectiveType ==
                   BoardObjectiveType::Recovery &&
               stableLoaded.effectiveBoardMonthlyObjectiveType() ==
                   BoardObjectiveType::Recovery,
           "La carga debe preservar el tipo aunque cambie la descripcion.");

    expect(stableLoaded.boardMonthlyTarget == 1 &&
               stableLoaded.boardMonthlyProgress == 0 &&
               stableLoaded.boardMonthlyDeadlineWeek ==
                   original.boardMonthlyDeadlineWeek,
           "La carga debe preservar meta, progreso y plazo.");

    std::remove(stableSavePath.c_str());

    // Los escenarios siguientes usan textos antiguos de forma directa.
    original.boardMonthlyObjectiveType = BoardObjectiveType::Unknown;

    // Compatibilidad real con DYNOBJ de cuatro campos.
    const string legacyFourFieldPath = processScopedTestPath(
        "saves/test_four_field_board_objective.txt");

    original.boardMonthlyObjective = "Dar 2 titularidades a sub-20";
    original.boardMonthlyObjectiveType = BoardObjectiveType::Unknown;
    original.boardMonthlyTarget = 2;
    original.boardMonthlyProgress = 1;
    original.boardMonthlyDeadlineWeek = original.currentWeek + 4;
    original.saveFile = legacyFourFieldPath;

    expect(original.saveCareer(),
           "Debe generarse la partida de prueba para el formato antiguo.");

    {
        std::ifstream input(legacyFourFieldPath, std::ios::binary);
        expect(input.good(),
               "Debe poder leerse la partida de prueba.");

        std::ostringstream buffer;
        buffer << input.rdbuf();
        std::string contents = buffer.str();
        input.close();

        const size_t begin = contents.find("DYNOBJ ");
        expect(begin != string::npos,
               "El archivo debe contener el objetivo mensual.");

        const size_t lineEnd = contents.find('\n', begin);
        expect(lineEnd != string::npos,
               "La linea DYNOBJ debe estar completa.");

        const size_t contentEnd =
            lineEnd > begin && contents[lineEnd - 1] == '\r'
                ? lineEnd - 1 : lineEnd;

        const size_t separator = contents.rfind('|', contentEnd);
        expect(separator != string::npos && separator > begin,
               "El objetivo debe contener el identificador nuevo.");

        expect(contents.substr(
                   separator + 1, contentEnd - separator - 1) ==
                   "youth_starts",
               "El guardado moderno debe incluir el identificador juvenil.");

        contents.erase(separator, contentEnd - separator);

        std::ofstream output(
            legacyFourFieldPath,
            std::ios::binary | std::ios::trunc);

        expect(output.good(),
               "Debe poder escribirse la partida de cuatro campos.");

        output << contents;
        output.close();

        expect(output.good(),
               "Debe completarse la escritura del formato antiguo.");
    }

    Career legacyFourFieldLoaded;
    legacyFourFieldLoaded.saveFile = legacyFourFieldPath;

    expect(legacyFourFieldLoaded.loadCareer(),
           "Debe cargarse una partida DYNOBJ de cuatro campos.");

    expect(legacyFourFieldLoaded.boardMonthlyObjective ==
               "Dar 2 titularidades a sub-20" &&
               legacyFourFieldLoaded.effectiveBoardMonthlyObjectiveType() ==
                   BoardObjectiveType::YouthStarts,
           "El formato antiguo debe recuperar el tipo desde el texto.");

    expect(legacyFourFieldLoaded.boardMonthlyTarget == 2 &&
               legacyFourFieldLoaded.boardMonthlyProgress == 1 &&
               legacyFourFieldLoaded.boardMonthlyDeadlineWeek ==
                   original.boardMonthlyDeadlineWeek,
           "El formato antiguo debe conservar meta, progreso y plazo.");

    std::remove(legacyFourFieldPath.c_str());

    const vector<string> relegationObjectiveTexts = {
        "No descender en las proximas 4 semanas",
        "Salir de la zona de riesgo de descenso en 4 semanas"
    };

    for (size_t i = 0; i < relegationObjectiveTexts.size(); ++i) {
        const string objectiveSavePath = processScopedTestPath(
            i == 0 ? "saves/test_legacy_relegation_objective.txt"
                   : "saves/test_current_relegation_objective.txt");

        original.boardMonthlyObjective = relegationObjectiveTexts[i];
        original.boardMonthlyTarget = 99;
        original.boardMonthlyProgress = 17;
        original.boardMonthlyDeadlineWeek = original.currentWeek + 3;
        original.saveFile = objectiveSavePath;

        expect(original.saveCareer(),
               "Debe guardarse la carrera con objetivo de descenso.");

        Career relegationLoaded;
        relegationLoaded.saveFile = objectiveSavePath;

        expect(relegationLoaded.loadCareer(),
               "Debe cargarse la carrera con objetivo de descenso.");

        const int expectedTarget =
            max(1, relegationLoaded.currentCompetitiveFieldSize() * 3 / 4);

        expect(relegationLoaded.boardMonthlyObjective ==
                   relegationObjectiveTexts[i],
               "La carga debe conservar el texto del objetivo.");

        expect(relegationLoaded.boardMonthlyTarget == expectedTarget,
               "La carga debe actualizar la meta de riesgo de descenso.");

        expect(relegationLoaded.boardMonthlyProgress ==
                   relegationLoaded.currentCompetitiveRank(),
               "La carga debe sincronizar la posicion competitiva.");

        expect(relegationLoaded.boardMonthlyDeadlineWeek ==
                   original.boardMonthlyDeadlineWeek,
               "La carga debe conservar la fecha limite del objetivo.");

        expect(relegationLoaded.boardConfidence == original.boardConfidence,
               "Cargar un objetivo no debe alterar la confianza.");

        std::remove(objectiveSavePath.c_str());
    }
    std::remove(savePath.c_str());
}

void testLegacyRenewalSeasonFieldCompatibility() {
    Career original;
    original.currentSeason = 11;
    original.currentWeek = 3;

    original.allTeams.push_back(
        makeTeam(
            "Legacy Renewal FC",
            "primera division",
            70, 3, 3,
            "Balanced",
            "Equilibrado",
            700000
        )
    );

    original.allTeams.push_back(
        makeTeam(
            "Legacy Rival FC",
            "primera division",
            68, 3, 3,
            "Balanced",
            "Equilibrado",
            650000
        )
    );

    original.setActiveDivision("primera division");

    original.myTeam =
        original.findTeamByName("Legacy Renewal FC");

    expect(
        original.myTeam != nullptr &&
            !original.myTeam->players.empty(),
        "La prueba legacy necesita un jugador."
    );

    Player& originalPlayer =
        original.myTeam->players.front();

    originalPlayer.wage = 14250;
    originalPlayer.contractWeeks = 121;
    originalPlayer.socialGroup = "Lideres";
    originalPlayer.lastRenewedSeason =
        original.currentSeason;

    const std::string expectedName =
        originalPlayer.name;

    std::ostringstream serialized;

    expect(
        save_serialization::serializeCareer(
            serialized,
            original
        ),
        "Debe generarse una partida moderna de prueba."
    );

    // Quitar la extensión opcional antes de reconstruir el formato sin renovación.
    std::istringstream modernInput(serialized.str());
    std::ostringstream legacyOutput;

    std::string line;
    int strippedPlayers = 0;

    while (std::getline(modernInput, line)) {
        if (line.rfind("PLAYER ", 0) == 0) {
            const bool hadCarriageReturn =
                !line.empty() && line.back() == '\r';

            if (hadCarriageReturn) {
                line.pop_back();
            }

            const auto profile = line.find("|PROFILE1|");
            if (profile!=std::string::npos) line.erase(profile);
            const size_t lastSeparator =
                line.rfind('|');

            expect(
                lastSeparator != std::string::npos,
                "El registro PLAYER debe tener "
                "el campo de renovacion."
            );

            const std::string removedField =
                line.substr(lastSeparator + 1);

            expect(
                removedField == "-1" ||
                    removedField ==
                        std::to_string(original.currentSeason),
                "Solo se debe eliminar el campo "
                "lastRenewedSeason."
            );

            line.erase(lastSeparator);
            ++strippedPlayers;

            if (hadCarriageReturn) {
                line.push_back('\r');
            }
        }

        legacyOutput << line << '\n';
    }

    expect(
        strippedPlayers >= 2,
        "La prueba debe transformar registros "
        "de jugadores de ambos clubes."
    );

    // La integridad sigue siendo valida: no se
    // agregan ni eliminan equipos o jugadores.
    std::istringstream legacyInput(
        legacyOutput.str()
    );

    Career loaded;

    expect(
        save_serialization::deserializeCareer(
            legacyInput,
            loaded
        ),
        "Una partida anterior sin "
        "lastRenewedSeason debe cargar correctamente."
    );

    Team* loadedTeam =
        loaded.findTeamByName("Legacy Renewal FC");

    expect(
        loadedTeam != nullptr &&
            !loadedTeam->players.empty(),
        "La partida antigua debe conservar "
        "el equipo y sus jugadores."
    );

    const Player& loadedPlayer =
        loadedTeam->players.front();

    expect(
        loadedPlayer.name == expectedName &&
            loadedPlayer.wage == 14250 &&
            loadedPlayer.contractWeeks == 121 &&
            loadedPlayer.socialGroup == "Lideres",
        "La compatibilidad debe conservar "
        "los datos anteriores del jugador."
    );

    expect(
        loadedPlayer.lastRenewedSeason == -1,
        "Un guardado antiguo debe inicializar "
        "lastRenewedSeason en -1."
    );

    expect(
        loadedPlayer.lastRenewedSeason !=
            loaded.currentSeason,
        "Un jugador de una partida antigua "
        "no debe quedar bloqueado por error."
    );

    expect(
        loaded.currentSeason == original.currentSeason,
        "La compatibilidad debe conservar "
        "la temporada de la carrera."
    );
}

void testLineupPresetRoundTrip() {
    Career career;
    career.currentSeason = 3;
    career.allTeams.push_back(makeTeam("Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado"));
    career.allTeams.push_back(makeTeam("Visita", "primera division", 70, 3, 3, "Balanced", "Equilibrado"));
    career.setActiveDivision("primera division");
    career.myTeam = &career.allTeams.front();
    auto& team = *career.myTeam;
    team.players[1].name = "Ñúñez | Díaz; O'Hara";
    auto load = [&](Career& target) {
        ostringstream saved;
        expect(save_serialization::serializeCareer(saved,career), "Se debe guardar la carrera");
        istringstream input(saved.str());
        expect(save_serialization::deserializeCareer(input,target) && target.myTeam,
               "Las partidas con y sin alineaciones deben poder abrirse");
    };
    Career old;
    load(old);
    expect(!old.myTeam->lineupPresets[0].valid() && !old.myTeam->lineupPresets[1].valid(),
           "Las partidas antiguas comienzan sin alineaciones");
    LineupPreset rotation;
    rotation.formation = "4-3-3";
    for (size_t i=0; i<team.players.size(); ++i)
        (i<11 ? rotation.starters : rotation.bench).push_back(team.players[i].name);
    team.lineupPresets[1] = rotation;
    Career onlyRotation;
    load(onlyRotation);
    expect(!onlyRotation.myTeam->lineupPresets[0].valid() &&
           onlyRotation.myTeam->lineupPresets[1].starters == rotation.starters &&
           onlyRotation.myTeam->lineupPresets[1].bench == rotation.bench,
           "Se conserva el segundo espacio aunque el primero esté vacío, incluidos los delimitadores");
    auto& main = team.lineupPresets[0];
    main = rotation;
    main.formation = "4-4-2";
    swap(main.starters[3], main.bench[1]);
    Career both;
    load(both);
    expect(both.myTeam->lineupPresets[0].formation=="4-4-2" &&
           both.myTeam->lineupPresets[0].starters==main.starters &&
           both.myTeam->lineupPresets[0].bench==main.bench &&
           both.myTeam->lineupPresets[1].formation=="4-3-3" &&
           both.myTeam->lineupPresets[1].starters==rotation.starters &&
           !both.allTeams[1].lineupPresets[0].valid(), "Cada club conserva sus dos alineaciones por separado");
    main.starters[0] = main.bench[0];
    Career partial;
    load(partial);
    expect(!partial.myTeam->lineupPresets[0].valid() && partial.myTeam->lineupPresets[1].valid(),
           "Un jugador duplicado invalida solo su alineación");
}

void testLineupPresetReplacements() {
    auto team = makeTeam("Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado");
    auto& saved = team.lineupPresets[0];
    saved.formation = team.formation;
    for (size_t i=0; i<team.players.size(); ++i)
        (i<11 ? saved.starters : saved.bench).push_back(team.players[i].name);
    expect(team.prepareLineupPreset(0).starters == saved.starters, "Mantener los once puestos disponibles");
    team.players[0].injured = true;
    expect(!team.prepareLineupPreset(0).valid(), "No cargar si faltan jugadores disponibles");
    auto extra = team.players[5];
    extra.name = "Nuevo medio";
    extra.skill = 99;
    extra.fitness = 99;
    team.players[11].skill = 30;
    team.addPlayer(extra);
    auto revised = team.prepareLineupPreset(0);
    expect(revised.valid() && revised.starters[0]==saved.bench[0] && revised.bench[0]==extra.name &&
           saved.starters[0]==team.players[0].name, "Promover al arquero suplente y completar el banco sin alterar el original");
    team.players[0].injured = false;
    team.players[2].matchesSuspended = 1;
    team.players[15].name = "Recién fichado";
    revised = team.prepareLineupPreset(0);
    expect(revised.valid() && revised.starters[2]!=saved.starters[2] && revised.bench[4]!=saved.bench[4] &&
           revised.starters[0]==saved.starters[0] && revised.starters[1]==saved.starters[1],
           "Cubrir suspendidos y salidas sin mover a los demás titulares");
    expect(!team.prepareLineupPreset(1).valid() && !team.prepareLineupPreset(2).valid(),
           "Rechazar espacios vacíos o inexistentes");
}

void testPlayerIdentityImports() {
    Team team("Prueba");
    for (int i=0;i<5;++i) {
        Player player;
        player.position="DEL";
        player.name="Jugador "+to_string(i);
        team.addPlayer(player,1);
    }
    player_identity::reserveNumbers(team,{0,1,1,101,30});
    expect(team.players[0].shirtNumber==2 && team.players[1].shirtNumber==1 &&
           team.players[2].shirtNumber==3 && team.players[3].shirtNumber==4 &&
           team.players[4].shirtNumber==30 && team.players[2].automaticShirt &&
           !team.players[1].automaticShirt,"Reservar primero los dorsales válidos sin duplicados.");
    auto& p=team.players[4];
    player_identity::readProfile(p,"Medina Right Winger","#30","CHI");
    expect(p.shirtNumber==30 && p.nationality=="Chile" && p.specificPosition=="ED",
           "Interpretar la posición específica al final del texto.");
    expect(!player_identity::edit(team,p,1,"ED",{}) && !player_identity::edit(team,p,0,"ED",{}) &&
           !player_identity::edit(team,p,100,"ED",{}) && !player_identity::edit(team,p,10,"LD",{}) &&
           !player_identity::edit(team,p,10,"ED",{"ED"}) && p.shirtNumber==30,
           "Rechazar conflictos sin cambiar el dorsal.");
    expect(player_identity::edit(team,p,99,"EI",{"MCO","ED"}) && p.shirtNumber==99 &&
           positionFitScore(p,"MED")>=78 && positionFitScore(p,"EI")>positionFitScore(p,"DC"),
           "Permitir ocupar otra línea como puesto secundario.");
    player_identity::readProfile(p,"Centre-Forward","12a","N/A");
    expect(!p.shirtNumber && p.nationality.empty() && p.specificPosition=="DC","No inventar el país ni aceptar números parciales.");
}

void testPlayerClubTrail() {
    Career career;
    career.allTeams.push_back(makeTeam("Casa","primera division",70,3,3,"Balanced","Equilibrado"));
    career.allTeams.push_back(makeTeam("Fuera","primera division",65,3,3,"Balanced","Equilibrado"));
    career.setActiveDivision("primera division");
    career.myTeam=&career.allTeams.front();
    auto& team=*career.myTeam;
    auto& p=team.players.back();
    p.clubHistory={{"Primer club",1,false},{"Club | Azul",2,true},{"Casa",3,false}};
    p.nationality="Uruguay";
    expect(player_identity::edit(team,p,96,p.position,{}),"Reservar un dorsal libre.");
    team.captain=p.name;
    team.penaltyTaker=team.players[2].name;
    team.cornerTaker=team.players[3].name;
    team.freeKickTaker=team.players[4].name;
    ostringstream data;
    expect(save_serialization::serializeCareer(data,career),"Guardar los encargados.");
    istringstream input(data.str());
    Career loaded;
    expect(save_serialization::deserializeCareer(input,loaded) && loaded.myTeam,"Recargar la ficha.");
    const auto& club=*loaded.myTeam;
    const auto& saved=club.players.back();
    expect(saved.shirtNumber==96 && !saved.automaticShirt && saved.nationality=="Uruguay" &&
           saved.secondaryPositions.empty() && saved.positionsEdited && saved.clubHistory.size()==3 &&
           saved.clubHistory[1].club=="Club | Azul" && saved.clubHistory[1].loan &&
           saved.clubHistory[2].season==3 && club.captain==team.captain &&
           club.penaltyTaker==team.penaltyTaker && club.cornerTaker==team.cornerTaker &&
           club.freeKickTaker==team.freeKickTaker,"Conservar dorsal, país, trayectoria, puestos y encargados.");
    Team destination("Nuevo");
    auto loan=saved;
    loan.name="Otro";
    destination.addPlayer(loan,3);
    loan=saved;
    loan.onLoan=true;
    loan.parentClub="Casa";
    destination.addPlayer(loan,4);
    const auto& arrived=destination.players.back();
    expect(arrived.shirtNumber!=96 && arrived.clubHistory.size()==4 && arrived.clubHistory.back().loan &&
           arrived.clubHistory.back().season==4,"Al prestar, resolver colisiones sin tocar al jugador local.");
    Player returned=arrived;
    returned.onLoan=false;
    player_identity::registerClub(returned,"Casa",5);
    expect(returned.clubHistory.size()==5 && returned.clubHistory.back().club=="Casa" &&
           !returned.clubHistory.back().loan,"Conservar el regreso al club de origen.");
    string legacy=data.str();
    for (size_t marker=legacy.find("|PROFILE1|");marker!=string::npos;marker=legacy.find("|PROFILE1|")) {
        auto end=legacy.find('\n',marker);
        legacy.erase(marker,end-marker);
    }
    istringstream oldData(legacy);
    Career oldCareer;
    expect(save_serialization::deserializeCareer(oldData,oldCareer) && oldCareer.myTeam &&
           oldCareer.myTeam->players.back().automaticShirt &&
           oldCareer.myTeam->players.back().clubHistory.size()==1,"Una partida sin PROFILE1 debe seguir abriendo.");
}

void testNaturalFlanksAndManualLineup() {
    Team team=makeTeam("Bandas","primera division",70,3,3,"Balanced","Equilibrado");
    for (auto& p:team.players) {
        if (p.position=="ARQ") continue;
        p.secondaryPositions.clear();
        p.versatility=20;
        p.skill=75;
    }
    team.players.resize(11);
    team.players[1].specificPosition="LD";
    team.players[4].specificPosition="LI";
    team.players[8].specificPosition="ED";
    team.players[10].specificPosition="EI";
    const auto xi=team.getStartingXIIndices();
    expect(xi.size()==11 && xi[1]==4 && xi[4]==1 && xi[8]==10 && xi[10]==8,
           "El asistente debe respetar las dos bandas al ordenar el equipo.");
    for (const auto& p:team.players) team.preferredXI.push_back(p.name);
    const auto manual=team.getStartingXIIndices();
    expect(manual[1]==1 && manual[4]==4 && manual[8]==8 && manual[10]==10,
           "Conservar la formación elegida a mano.");
}

void testMatchSpecialists() {
    Team team=makeTeam("Prueba","primera division",70,3,3,"Balanced","Equilibrado");
    Team opponent=makeTeam("Visita","primera division",65,3,3,"Balanced","Equilibrado");
    const vector<int> lineup{0,1,2,3,4,5,6,7,8,9,10};
    team.penaltyTaker=team.players[2].name;
    team.freeKickTaker=team.players[3].name;
    team.cornerTaker=team.players[4].name;
    ChanceResolutionInput chance;
    using Restart=ChanceResolutionInput::Restart;
    auto resolve=[&](Restart type) {
        chance.restart=type;
        return match_event_resolver::resolveChance(team,opponent,lineup,lineup,chance);
    };
    auto penalty=resolve(Restart::Penalty);
    auto freeKick=resolve(Restart::FreeKick);
    auto corner=resolve(Restart::Corner);
    expect(penalty.shooterIndex==2 && penalty.assisterIndex==-1 &&
           freeKick.shooterIndex==3 && freeKick.assisterIndex==-1 &&
           corner.assisterIndex==4 && corner.shooterIndex!=4,"Respetar los tres lanzadores en cancha.");
    team.freeKickTaker=team.players[11].name;
    team.players[6].setPieceSkill=110;
    expect(resolve(Restart::FreeKick).shooterIndex==6,"Reemplazar al lanzador ausente por un jugador del once.");
}

void testPlayerHistoryRoundTrip() {
    Career career;
    career.currentSeason = 5;
    career.allTeams.push_back(makeTeam("Casa", "primera division", 70, 3, 3, "Balanced", "Equilibrado"));
    career.allTeams.push_back(makeTeam("Fuera", "primera division", 65, 3, 3, "Balanced", "Equilibrado"));
    career.setActiveDivision("primera division");
    career.myTeam = &career.allTeams.front();
    auto& player = career.myTeam->players.front();
    player.seasonHistory = {{3, 6, 2, 1, 0, 1, 0, 62}, {4, 14, 7, 3, 5, 4, 1, 66}};
    for (int week=1; week<=15; ++week) {
        career.currentWeek = week;
        player.currentForm = 30 + week;
        player_dev::recordWeek(career);
        player_dev::recordWeek(career);
    }
    career.currentWeek = 16;
    player.onLoan = true;
    player.parentClub = "Fuera";
    player.loanWeeksRemaining = 4;
    player.wageBeforeLoan = 4300000000LL;
    auto& oldLoan = career.myTeam->players[1];
    oldLoan.onLoan = true;
    oldLoan.parentClub = "Fuera";
    oldLoan.loanWeeksRemaining = 5;
    oldLoan.wageBeforeLoan = -1;
    ostringstream data;
    expect(save_serialization::serializeCareer(data,career), "Debe guardarse la trayectoria.");
    istringstream input(data.str());
    Career loaded;
    expect(save_serialization::deserializeCareer(input,loaded) && loaded.myTeam &&
           loaded.myTeam->players.size()>=3,"Debe cargar la trayectoria de los jugadores.");
    const auto& team = *loaded.myTeam;
    const auto& first = team.players.front();
    expect(first.wageBeforeLoan == 4300000000LL && first.seasonHistory.size()==2 &&
           first.seasonHistory[0].season==3 && first.seasonHistory[1].assists==5 &&
           first.seasonHistory[1].skill==66 && team.players[1].wageBeforeLoan == -1,
           "Conservar la cesion y las cifras de cada temporada.");
    for (int i=0; i<3; ++i) {
        const auto& samples = team.players[i].weeklyProgress;
        expect(samples.size()==player_dev::progressWeeks && samples.front().week==4 && samples.back().week==15,
               "Conservar doce semanas sin duplicados para cedidos y jugadores propios.");
    }
    expect(first.weeklyProgress.front().form==34 && first.weeklyProgress.back().form==45,
           "La forma debe corresponder a la semana registrada.");
    string broken = data.str();
    const auto marker = broken.find("|STATS1|2|");
    expect(marker != string::npos, "Falta la seccion de estadisticas.");
    broken.replace(marker,10,"|STATS1|999999|");
    istringstream malformed(broken);
    Career rejected;
    expect(!save_serialization::deserializeCareer(malformed,rejected), "Rechazar un historial truncado.");
}

void testDailyAutosavePreservesPlayerAndMatchRecords() {
    Career career;
    career.allTeams.push_back(makeTeam("Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado"));
    career.allTeams.push_back(makeTeam("Visita", "primera division", 67, 3, 3, "Balanced", "Equilibrado"));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Local");
    expect(career.myTeam && career.myTeam->players.size() >= 2, "Se necesita un equipo con dos jugadores.");
    career.currentDate = footballito_calendar::Date{2026, 1, 30};
    career.currentDay = 5;
    career.saveFile = processScopedTestPath("saves/test_daily_records.footballito");
    ScopedFileRestore primary(career.saveFile);
    ScopedFileRestore backup(career.saveFile + ".bak");

    Player& loan = career.myTeam->players.front();
    loan.name = "Jugador |;^~=\\ de prueba";
    loan.onLoan = true;
    loan.parentClub = "Visita";
    loan.loanWeeksRemaining = 8;
    loan.wageBeforeLoan = 4300000000LL;
    loan.lastRenewedSeason = -1;
    loan.traits = {"Lider", "Pase; corto | largo"};
    const string nextPlayer = career.myTeam->players[1].name;
    WorldMatchRecord report;
    report.season = report.week = report.round = 1;
    report.homeTeam = "Local";
    report.awayTeam = "Visita";
    report.divisionId = "primera division";
    report.hasDetailedReport = report.hasAdvancedStatistics = true;
    report.homeExpectedGoalsTenths = 17;
    report.events = {"Pase; tiro | gol", "Linea 1\r\nLinea 2", ""};
    report.reportLines = {"Texto con \\ y =, ^ y ~", string(1024, 'x')};
    career.worldMatchHistory.push_back(report);

    expect(saveCareerService(career).ok, "El guardado previo al avance debe completarse.");
    expect(simulateCareerDayService(career).ok, "La carrera debe avanzar al sabado.");
    expect(saveCareerService(career).ok, "El guardado posterior al avance debe completarse.");

    for (bool previous : {false, true}) {
        Career loaded;
        loaded.saveFile = career.saveFile + (previous ? ".bak" : "");
        expect(loaded.loadCareer() && loaded.myTeam && loaded.myTeam->players.size() >= 2,
               "Tanto el guardado principal como el respaldo deben cargar la plantilla.");
        expect(loaded.currentDate.day == (previous ? 30 : 31) && loaded.currentDay == (previous ? 5 : 6),
               "El respaldo debe conservar el dia previo y la partida principal el dia siguiente.");
        const Player& first = loaded.myTeam->players.front();
        const Player& second = loaded.myTeam->players[1];
        expect(first.name == loan.name && first.traits == loan.traits && first.lastRenewedSeason == -1 &&
                   first.onLoan && first.wageBeforeLoan == loan.wageBeforeLoan &&
                   second.name == nextPlayer && !second.onLoan && second.wageBeforeLoan == -1,
               "Cada registro debe conservar sus caracteres especiales y sus propios datos de cesion.");
        expect(loaded.worldMatchHistory.size() == 1 && loaded.worldMatchHistory[0].events == report.events &&
                   loaded.worldMatchHistory[0].reportLines == report.reportLines &&
                   loaded.worldMatchHistory[0].homeExpectedGoalsTenths == report.homeExpectedGoalsTenths,
               "El informe del partido debe conservar textos, eventos vacios y estadisticas avanzadas.");
    }
}

void testSaveSchemaAndIntegrityRejectCorruptPayload() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 4;
    career.allTeams.push_back(makeTeam("Schema FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Schema Rival", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 620000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Schema FC");
    expect(career.myTeam != nullptr, "La prueba de integridad necesita club usuario.");

    ostringstream encoded;
    expect(save_serialization::serializeCareer(encoded, career),
           "La carrera debe serializarse para validar versionado e integridad.");
    const string saveText = encoded.str();
    expect(saveText.find("save_version = 1") != string::npos,
           "El save debe declarar save_version = 1 para compatibilidad futura.");
    expect(saveText.find("INTEGRITY ") != string::npos,
           "El save debe incluir una linea de integridad.");

    string corrupt = saveText;
    const size_t marker = corrupt.find("INTEGRITY 1|2|");
    expect(marker != string::npos, "El fixture debe contener un snapshot de integridad esperado.");
    corrupt.replace(marker, string("INTEGRITY 1|2|").size(), "INTEGRITY 1|3|");

    istringstream input(corrupt);
    Career loaded;
    expect(!save_serialization::deserializeCareer(input, loaded),
           "La carga debe rechazar un save cuya integridad declarada no coincide con el contenido.");
}

void testExternalJsonLoaderAddsModLeagueAndAdvancedPlayers() {
    ScopedNamedTestLock modsLock("FootballManagerTests.ExternalJsonMods");
    expect(ensureDirectory("mods"), "La prueba de mods necesita crear la carpeta mods.");
    const string leaguesPath = "mods/leagues.json";
    const string teamsPath = "mods/teams.json";
    const string playersPath = "mods/players.json";
    ScopedFileRestore restoreLeagues(leaguesPath);
    ScopedFileRestore restoreTeams(teamsPath);
    ScopedFileRestore restorePlayers(playersPath);

    {
        ofstream leagues(leaguesPath);
        expect(leagues.is_open(), "No se pudo crear mods/leagues.json.");
        leagues << "[{\"id\":\"liga mod test\",\"display\":\"Liga Mod Test\",\"folder\":\"mods\"}]\n";
    }
    {
        ofstream teams(teamsPath);
        expect(teams.is_open(), "No se pudo crear mods/teams.json.");
        teams << "[{\"name\":\"Mod Probador\",\"division\":\"liga mod test\",\"budget\":310000,\"tactics\":\"Pressing\"}]\n";
    }
    {
        ofstream players(playersPath);
        expect(players.is_open(), "No se pudo crear mods/players.json.");
        players << "[{\"team\":\"Mod Probador\",\"name\":\"Canterano JSON\",\"position\":\"MED\",\"age\":18,"
                   "\"market_value\":150000,\"potential\":82,\"personality\":\"Adaptable\","
                   "\"discipline\":74,\"injury_proneness\":16,\"adaptation\":86,\"current_form\":63}]\n";
    }

    deque<Team> teams;
    ExternalJsonLoadResult result = loadExternalJsonData(teams);
    Team* modTeam = nullptr;
    for (auto& team : teams) {
        if (team.name == "Mod Probador") modTeam = &team;
    }
    expect(modTeam != nullptr, "El loader JSON debe agregar equipos desde mods/teams.json.");
    expect(any_of(result.divisions.begin(), result.divisions.end(), [](const DivisionInfo& division) {
               return division.id == "liga mod test";
           }),
           "El loader JSON debe exponer ligas nuevas desde mods/leagues.json.");
    const Player* prospect = nullptr;
    for (const auto& player : modTeam->players) {
        if (player.name == "Canterano JSON") prospect = &player;
    }
    expect(prospect != nullptr, "El loader JSON debe agregar jugadores desde mods/players.json.");
    expect(prospect->potential >= 82 && prospect->personality == "Adaptable" &&
               prospect->discipline == 74 && prospect->injuryProneness == 16 && prospect->adaptation == 86,
           "El loader JSON debe respetar atributos avanzados y tolerar campos faltantes.");
}

void testLoadTeamFromDirectoryFallsBackAndResolvesRawPositions() {
    const string folderPath = processScopedTestPath("saves/test_loader_team");
    const string playersPath = joinPath(folderPath, "players.txt");

    expect(ensureDirectory(folderPath), "No se pudo crear la carpeta temporal del loader.");
    ofstream file(playersPath);
    expect(file.is_open(), "No se pudo crear el players.txt temporal.");
    file
        << "- Uno | DEF (Uno Goalkeeper) | Edad: 25 | Valor: 120k\n"
        << "- Dos | N/A (Dos Goalkeeper) | Edad: 22 | Valor: 90k\n"
        << "- Tres | DEL (Tres Central Midfield) | Edad: 24 | Valor: 180k\n"
        << "- Cuatro | DEF (Cuatro Central Midfield) | Edad: 21 | Valor: 150k\n"
        << "- Cinco | MED (Cinco Attacking Midfield) | Edad: 20 | Valor: 140k\n"
        << "- Seis | DEL (Seis Centre-Forward) | Edad: 26 | Valor: 200k\n";
    file.close();

    Team loaded("Temporal FC");
    loaded.division = "primera b";
    expect(loadTeamFromFile(folderPath, loaded), "El loader debe caer a players.txt cuando no existe CSV.");
    expect(static_cast<int>(loaded.players.size()) >= 18, "El loader debe completar un plantel jugable.");

    Team* teamPtr = &loaded;
    int goalkeepers = 0;
    int midfielders = 0;
    for (const auto& player : teamPtr->players) {
        if (normalizePosition(player.position) == "ARQ") goalkeepers++;
        if (normalizePosition(player.position) == "MED") midfielders++;
    }
    expect(goalkeepers >= 2, "El loader debe garantizar cobertura minima de arqueros.");
    expect(midfielders >= 3, "El loader debe garantizar cobertura minima de mediocampo.");

    auto findPlayer = [&](const string& name) -> const Player* {
        for (const auto& player : teamPtr->players) {
            if (player.name == name) return &player;
        }
        return nullptr;
    };

    const Player* one = findPlayer("Uno");
    const Player* three = findPlayer("Tres");
    expect(one && one->position == "ARQ", "El loader debe resolver Goalkeeper desde la posicion cruda.");
    expect(three && three->position == "MED", "El loader debe priorizar la posicion cruda cuando la principal es inconsistente.");

    std::remove(playersPath.c_str());
}

void testSimulateMatchAppliesPostProcessState() {
    Team home = makeTeam("Aplicacion Local", "primera division", 71, 4, 4, "Pressing", "Contra-presion", 700000);
    Team away = makeTeam("Aplicacion Visita", "primera division", 68, 2, 3, "Balanced", "Equilibrado", 620000);

    const MatchResult result = simulateMatch(home, away, true, false);

    expect(home.goalsFor == result.homeGoals && home.goalsAgainst == result.awayGoals,
           "La aplicacion postpartido debe actualizar goles del local.");
    expect(away.goalsFor == result.awayGoals && away.goalsAgainst == result.homeGoals,
           "La aplicacion postpartido debe actualizar goles del visitante.");
    expect(away.awayGoals == result.awayGoals,
           "La aplicacion postpartido debe contabilizar goles de visita.");
    expect(home.points + away.points >= 2 && home.points + away.points <= 3,
           "La aplicacion postpartido debe repartir puntos validos.");

    int homePlayed = 0;
    for (const Player& player : home.players) {
        if (player.matchesPlayed > 0) homePlayed++;
    }
    int awayPlayed = 0;
    for (const Player& player : away.players) {
        if (player.matchesPlayed > 0) awayPlayed++;
    }
    expect(homePlayed >= 11 && awayPlayed >= 11,
           "La aplicacion postpartido debe registrar minutos para los participantes.");
}

void testWorldStateSeedsPromisesAndRecords() {
    Career career;
    career.currentSeason = 3;
    career.currentWeek = 2;
    career.boardExpectedFinish = 2;

    career.allTeams.push_back(makeTeam("Pulso Club", "primera division", 72, 4, 4, "Pressing", "Contra-presion", 700000));
    career.allTeams.push_back(makeTeam("Pulso Rival", "primera division", 68, 2, 3, "Balanced", "Equilibrado", 620000));
    career.allTeams.push_back(makeTeam("Pulso Norte", "primera division", 66, 2, 2, "Defensive", "Bloque bajo", 560000));
    career.allTeams.push_back(makeTeam("Pulso Sur", "primera division", 65, 2, 2, "Defensive", "Pausar juego", 550000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Pulso Club");
    expect(career.myTeam != nullptr, "La prueba de mundo necesita club usuario.");

    world_state_service::seedSeasonPromises(career);
    expect(career.activePromises.size() >= 2,
           "El estado del mundo debe sembrar promesas activas de competicion y gestion de plantilla.");

    career.leagueTable.sortTable();
    career.myTeam->points = 73;
    career.myTeam->goalsFor = 44;
    career.myTeam->goalsAgainst = 16;
    career.myTeam->players[8].goals = 17;
    career.leagueTable.sortTable();

    const int updates = world_state_service::updateSeasonRecords(career, career.leagueTable);
    expect(updates >= 1, "El estado del mundo debe registrar al menos un record historico cuando se supera una marca.");
    expect(!career.historicalRecords.empty(), "Los records historicos deben persistirse en la carrera.");
}

void testWeeklyWorldStateResolvesMinutesPromise() {
    Career career;
    career.currentSeason = 4;
    career.currentWeek = 8;

    career.allTeams.push_back(makeTeam("Promesa Activa", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Rival Uno", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 620000));
    career.allTeams.push_back(makeTeam("Rival Dos", "primera division", 66, 3, 3, "Balanced", "Equilibrado", 610000));
    career.allTeams.push_back(makeTeam("Rival Tres", "primera division", 65, 2, 2, "Defensive", "Pausar juego", 600000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Promesa Activa");
    expect(career.myTeam != nullptr, "La prueba de promesas necesita club usuario.");

    Player& youngster = career.myTeam->players[0];
    youngster.promisedRole = "Proyecto";
    youngster.startsThisSeason = 2;
    career.activePromises.push_back({youngster.name, "Minutos", "Proyecto", 4, 8, 2, false, false});

    const WorldPulseSummary summary = world_state_service::processWeeklyWorldState(career);
    expect(summary.resolvedPromises >= 1, "Una promesa de minutos cumplida debe resolverse en el pulso semanal.");
    expect(career.activePromises.empty(), "Las promesas resueltas deben salir del backlog activo.");
    expect(youngster.happiness >= 64, "Cumplir una promesa debe mejorar el estado del jugador.");
}


void testIndividualTrainingOptionsAndAdvice() {
    using namespace development;
    Player p = makeTeam("Plan", "primera division", 70, 3, 3, "Balanced", "Equilibrado").players.front();
    p.injured = false;
    p.stamina = 76;
    p.skill = 65;
    p.potential = 84;
    for (const string pos : {"ARQ", "DEF", "MED", "DEL"}) {
        p.position = pos;
        const auto advice = individualTrainingAdvice(p);
        expect(advice.plan == defaultDevelopmentPlanForPosition(pos) && !advice.reason.empty() &&
               individualPlan(p, advice.plan) && individualGrowthBonus(p,advice.plan) > 0,
               "El consejo del cuerpo tecnico debe concordar con el puesto y con el motor.");
        expect((individualPlan(p,"Reflejos") != nullptr) == (pos == "ARQ"),
               "Solo los arqueros deben tener un plan de reflejos.");
        expect(individualGrowthBonus(p, "Creatividad") == (pos == "MED" ? 4 : 0),
               "La especializacion de mediocampista debe respetar la posicion.");
    }
    p.stamina = 48;
    p.developmentPlan = "Finalizacion";
    expect(individualTrainingAdvice(p).plan == "Fisico", "La baja resistencia requiere trabajo fisico.");
    p.injured = true;
    expect(individualTrainingAdvice(p).plan == p.developmentPlan,
           "El tecnico debe respetar el plan durante la recuperacion.");
    p.injured = false;
    p.potential = p.skill;
    expect(individualTrainingAdvice(p).plan == p.developmentPlan,
           "No se deben prometer subidas por encima del potencial actual.");
}

void testIndividualTrainingSelectionAndReload() {
    Career career;
    career.allTeams.push_back(makeTeam("Enero", "primera division", 70, 3, 3, "Balanced", "Equilibrado"));
    career.allTeams.push_back(makeTeam("Rival", "primera division", 71, 3, 3, "Balanced", "Equilibrado"));
    career.setActiveDivision("primera division");
    career.myTeam = career.getActiveTeamAt(0);
    career.syncActiveHumanManager();
    auto& keeper = career.myTeam->players[0];
    auto& field = career.myTeam->players[1];
    keeper.developmentPlan = "Equilibrado";
    const auto instruction = keeper.individualInstruction;
    const auto teamPlan = career.myTeam->trainingFocus;
    const auto fieldPlan = field.developmentPlan;
    const auto previous = career.newsFeed.size();
    const int skill = keeper.skill;
    expect(!setPlayerDevelopmentPlanService(career, field.name, "Reflejos").ok &&
           !setPlayerDevelopmentPlanService(career, keeper.name, "Invalido").ok &&
           !setPlayerDevelopmentPlanService(career, "Jugador ausente", "Fisico").ok &&
           career.newsFeed.size() == previous, "Rechazar selecciones invalidas sin registrar cambios.");
    expect(setPlayerDevelopmentPlanService(career,keeper.name,"Reflejos").ok &&
           setPlayerDevelopmentPlanService(career,keeper.name,"Reflejos").ok &&
           career.newsFeed.size() == previous + 1 && keeper.developmentPlan == "Reflejos",
           "El cambio de plan debe registrar una sola noticia.");
    expect(keeper.skill == skill && keeper.individualInstruction == instruction &&
           career.myTeam->trainingFocus == teamPlan && field.developmentPlan == fieldPlan,
           "No alterar el nivel, la tactica ni el plan de otro jugador.");
    ostringstream output;
    expect(save_serialization::serializeCareer(output,career),"Debe poder guardarse el nuevo plan.");
    Career loaded;
    istringstream input(output.str());
    expect(save_serialization::deserializeCareer(input,loaded) && loaded.myTeam &&
           loaded.myTeam->players.front().developmentPlan == "Reflejos",
           "La recarga debe conservar el entrenamiento individual.");
}

void testIndividualTrainingWeeklyImpact() {
    auto player = makeTeam("Puesto", "primera division", 69, 3, 3, "Balanced", "Equilibrado").players[0];
    player.position = "ARQ";
    expect(development::individualGrowthBonus(player,"Reflejos") == 5 &&
           development::individualGrowthBonus(player,"Defensa") == 4 &&
           development::individualGrowthBonus(player,"Equilibrado") == 0 &&
           development::individualGrowthBonus(player,"Fisico") == 3 &&
           development::individualGrowthBonus(player,"Liderazgo") == 2,
           "El arquero debe aprovechar Reflejos en el calculo semanal y mensual.");
    Career unemployed;
    expect(!setPlayerDevelopmentPlanService(unemployed,player.name,"Reflejos").ok,
           "Un entrenador sin club no puede asignar planes.");
}

void testWeeklyTrainingScheduleAdaptsToCongestion() {
    Team team = makeTeam("Microciclo FC", "primera division", 70, 4, 4, "Pressing", "Juego directo", 700000);
    team.trainingFocus = "Ataque";

    const auto regular = development::buildWeeklyTrainingSchedule(team, false);
    const auto congested = development::buildWeeklyTrainingSchedule(team, true);
    expect(regular.size() == 6 && congested.size() == 6,
           "El microciclo semanal debe construir seis sesiones visibles.");

    int regularLoad = 0;
    for (const auto& session : regular) regularLoad += session.load;
    int congestedLoad = 0;
    for (const auto& session : congested) congestedLoad += session.load;
    expect(congestedLoad < regularLoad,
           "La semana congestionada debe bajar la carga total del entrenamiento.");
    expect(congested.front().focus == "Recuperacion",
           "La semana congestionada debe abrir con recuperacion.");
}

void testTeamMeetingImprovesMorale() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 6;
    career.allTeams.push_back(makeTeam("Union Manager", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Rival Uno", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 620000));
    career.allTeams.push_back(makeTeam("Rival Dos", "primera division", 66, 2, 2, "Defensive", "Bloque bajo", 610000));
    career.allTeams.push_back(makeTeam("Rival Tres", "primera division", 65, 2, 2, "Defensive", "Pausar juego", 600000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Union Manager");
    expect(career.myTeam != nullptr, "La prueba de reunion necesita club usuario.");

    career.myTeam->morale = 44;
    career.myTeam->players[0].happiness = 32;
    career.myTeam->players[0].wantsToLeave = true;
    const int previousMorale = career.myTeam->morale;
    const int previousHappiness = career.myTeam->players[0].happiness;

    const ServiceResult result = holdTeamMeetingService(career);
    expect(result.ok, "La reunion de plantel debe completar correctamente.");
    expect(career.myTeam->morale > previousMorale,
           "La reunion debe mejorar la moral colectiva.");
    expect(career.myTeam->players[0].happiness > previousHappiness,
           "La reunion debe mejorar el estado del jugador mas afectado.");
}

void testPlayerInstructionServiceCyclesInstruction() {
    Career career;
    career.currentSeason = 1;
    career.currentWeek = 2;
    career.allTeams.push_back(makeTeam("Instruccion FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Rival A", "primera division", 66, 2, 2, "Defensive", "Bloque bajo", 620000));
    career.allTeams.push_back(makeTeam("Rival B", "primera division", 66, 2, 2, "Defensive", "Pausar juego", 610000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Instruccion FC");
    expect(career.myTeam != nullptr, "La prueba de instrucciones necesita club usuario.");

    Player& player = career.myTeam->players[8];
    const string before = player.individualInstruction;
    const ServiceResult result = cyclePlayerInstructionService(career, player.name);
    expect(result.ok, "La instruccion individual debe poder ciclarse desde servicio.");
    expect(player.individualInstruction != before, "La instruccion individual debe cambiar al menos un paso.");
}

void testInboxDecisionPrioritizesRecovery() {
    Career career;
    career.currentSeason = 1;
    career.currentWeek = 4;
    career.allTeams.push_back(makeTeam("Inbox Medico", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Rival A", "primera division", 66, 2, 2, "Defensive", "Bloque bajo", 620000));
    career.allTeams.push_back(makeTeam("Rival B", "primera division", 66, 2, 2, "Defensive", "Pausar juego", 610000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Inbox Medico");
    expect(career.myTeam != nullptr, "La prueba de inbox medico necesita club usuario.");

    Player& player = career.myTeam->players[0];
    player.fitness = 48;
    player.fatigueLoad = 78;
    career.addInboxItem("Lesion y fatiga acumulada en el lateral titular.", "Medical");

    const auto actionable = inbox_service::buildActionableInbox(career, 5);
    expect(!actionable.empty() && actionable.front().command == "Revisar medico",
           "El inbox accionable debe traducir una alerta medica a comando concreto.");

    const ServiceResult result = resolveInboxDecisionService(career);
    expect(result.ok, "El inbox debe poder disparar una decision medica automatizada.");
    expect(career.myTeam->trainingFocus == "Recuperacion", "La decision medica debe orientar la semana a recuperacion.");
    expect(player.individualInstruction == "Descanso medico", "El jugador en riesgo debe recibir proteccion individual.");
}

void testInboxDecisionConsumesWeeklyDigest() {
    Career career;
    career.currentSeason = 1;
    career.currentWeek = 4;
    career.allTeams.push_back(makeTeam("Inbox Semanal", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Rival Semanal", "primera division", 66, 2, 2, "Defensive", "Bloque bajo", 620000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Inbox Semanal");
    expect(career.myTeam != nullptr, "La prueba de cierre semanal necesita club usuario.");

    career.lastMatchCenter.opponentName = "Rival Semanal";
    career.lastMatchCenter.myGoals = 0;
    career.lastMatchCenter.oppGoals = 1;
    career.lastMatchCenter.myShots = 5;
    career.lastMatchCenter.oppShots = 9;
    career.lastMatchCenter.myShotsOnTarget = 1;
    career.lastMatchCenter.oppShotsOnTarget = 3;
    career.lastMatchCenter.myExpectedGoalsTenths = 7;
    career.lastMatchCenter.oppExpectedGoalsTenths = 11;
    career.addInboxItem("Urgente | Cockpit semanal: ataque plano | Decision: Entrenar fuerte", "Centro semanal");

    const ServiceResult result = resolveInboxDecisionService(career);
    expect(result.ok, "El inbox debe poder resolver un cierre semanal pendiente.");
    expect(!result.messages.empty() &&
               result.messages.front().find("cierre semanal") != string::npos,
           "El cierre semanal debe resolverse como recomendacion semanal, no como alerta generica.");
    expect(career.myTeam->trainingFocus == "Ataque",
           "La decision del cierre semanal debe reutilizar el contexto del ultimo partido.");
    expect(joinLines(career.managerInbox).find("[Centro semanal]") == string::npos,
           "El cierre semanal resuelto desde inbox debe desaparecer como pendiente.");
}

void testStaffReviewImprovesWeakestArea() {
    Career career;
    career.currentSeason = 1;
    career.currentWeek = 3;
    career.allTeams.push_back(makeTeam("Staff Review", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 1200000));
    career.allTeams.push_back(makeTeam("Rival A", "primera division", 66, 2, 2, "Defensive", "Bloque bajo", 620000));
    career.allTeams.push_back(makeTeam("Rival B", "primera division", 66, 2, 2, "Defensive", "Pausar juego", 610000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Staff Review");
    expect(career.myTeam != nullptr, "La prueba de staff necesita club usuario.");

    career.myTeam->medicalTeam = 42;
    career.myTeam->medicalChiefName.clear();
    const ServiceResult result = reviewStaffStructureService(career);
    expect(result.ok, "La revision de staff debe poder reforzar el area mas debil.");
    expect(career.myTeam->medicalTeam > 42, "La revision de staff debe subir el nivel del area mas debil.");
}

void testScoutingAssignmentShowsInReport() {
    Career career;
    career.currentSeason = 1;
    career.currentWeek = 2;
    career.allTeams.push_back(makeTeam("Asignacion Scout", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Rival A", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 620000));
    career.allTeams.push_back(makeTeam("Rival B", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 610000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Asignacion Scout");
    expect(career.myTeam != nullptr, "La prueba de asignacion necesita club usuario.");

    const ServiceResult result = createScoutingAssignmentService(career, "Sur", "DEF", 3);
    expect(result.ok, "La asignacion de scouting debe crearse correctamente.");
    expect(career.scoutingAssignments.size() == 1, "La carrera debe conservar la asignacion activa.");
    const CareerReport report = buildScoutingReport(career);
    const string dump = formatCareerReport(report);
    expect(dump.find("Sur") != string::npos && dump.find("DEF") != string::npos,
           "El informe de scouting debe mostrar las asignaciones activas.");
}

void testInteractiveRenewalNegotiationOutcomes() {
    Team team = makeTeam(
        "Club Negociacion",
        "primera division",
        70, 3, 3,
        "Balanced",
        "Equilibrado",
        9000000
    );

    expect(!team.players.empty(),
           "Se necesita un jugador para probar las renovaciones.");

    Player& player = team.players.front();
    player.name = "Jugador Negociacion";
    player.age = 26;
    player.wage = 25000;
    player.value = 500000;
    player.contractWeeks = 52;
    player.happiness = 80;
    player.wantsToLeave = false;
    player.promisedRole.clear();

    const NegotiationPromise promise =
        NegotiationPromise::Starter;

    const int currentWeek = 1;

    const RenewalNegotiationSession session =
        beginRenewalNegotiation(
            team, player, promise, currentWeek
        );

    expect(session.playerName == player.name &&
               session.clubName == team.name,
           "La sesion debe identificar al jugador y su club.");

    expect(session.round == 0 && session.maxRounds == 4,
           "La negociacion debe comenzar con cuatro rondas.");

    expect(session.requestedTerms.wage >= player.wage &&
               session.requestedTerms.contractWeeks >= 52,
           "El representante debe generar exigencias contractuales validas.");

    const long long originalWage = player.wage;
    const int originalWeeks = player.contractWeeks;
    const long long originalBudget = team.budget;

    const ContractOffer requested = session.requestedTerms;

    const RenewalNegotiationResponse accepted =
        evaluateRenewalNegotiationOffer(
            team, player, session, requested,
            promise, currentWeek
        );

    expect(accepted.decision ==
               RenewalNegotiationDecision::Accepted,
           "Una oferta que cumple todas las exigencias debe aceptarse.");

    expect(accepted.agreementScore >= 91,
           "Una oferta completa debe alcanzar el umbral de acuerdo.");

    ContractOffer negotiable = requested;
    negotiable.wage =
        max(1LL, requested.wage * 75 / 100);

    const RenewalNegotiationResponse counter =
        evaluateRenewalNegotiationOffer(
            team, player, session, negotiable,
            promise, currentWeek
        );

    expect(counter.decision ==
               RenewalNegotiationDecision::CounterOffer,
           "Una oferta salarial inferior pero razonable debe recibir contraoferta.");

    expect(counter.counterOffer.wage > negotiable.wage &&
               counter.counterOffer.wage <= requested.wage,
           "La contraoferta debe acercar el salario a lo solicitado.");

    ContractOffer inadequate = requested;
    inadequate.wage = max(1LL, requested.wage / 10);
    inadequate.contractWeeks = 26;
    inadequate.signingBonus = 0;
    inadequate.agentFee = 0;
    inadequate.loyaltyBonus = 0;
    inadequate.appearanceBonus = 0;
    inadequate.releaseClause = requested.releaseClause * 4;

    const RenewalNegotiationResponse rejected =
        evaluateRenewalNegotiationOffer(
            team, player, session, inadequate,
            promise, currentWeek
        );

    expect(rejected.decision ==
               RenewalNegotiationDecision::Rejected,
           "Una oferta muy inferior debe ser rechazada.");

    RenewalNegotiationSession finalRound = session;
    finalRound.round = finalRound.maxRounds - 1;

    const RenewalNegotiationResponse expired =
        evaluateRenewalNegotiationOffer(
            team, player, finalRound, negotiable,
            promise, currentWeek
        );

    expect(expired.decision ==
               RenewalNegotiationDecision::Rejected,
           "La ultima ronda insuficiente debe cerrar la negociacion.");

    ContractOffer invalid = requested;
    invalid.wage = 0;

    const RenewalNegotiationResponse invalidResponse =
        evaluateRenewalNegotiationOffer(
            team, player, session, invalid,
            promise, currentWeek
        );

    expect(invalidResponse.decision ==
               RenewalNegotiationDecision::Rejected,
           "Una oferta con salario invalido no debe aceptarse.");

    RenewalNegotiationSession closed = session;
    closed.completed = true;

    const RenewalNegotiationResponse closedResponse =
        evaluateRenewalNegotiationOffer(
            team, player, closed, requested,
            promise, currentWeek
        );

    expect(closedResponse.decision ==
               RenewalNegotiationDecision::Rejected,
           "Una sesion finalizada no debe admitir nuevas ofertas.");

    RenewalNegotiationSession withdrawn = session;
    withdrawn.withdrawn = true;

    const RenewalNegotiationResponse withdrawnResponse =
        evaluateRenewalNegotiationOffer(
            team, player, withdrawn, requested,
            promise, currentWeek
        );

    expect(withdrawnResponse.decision ==
               RenewalNegotiationDecision::Rejected,
           "Una negociacion abandonada no debe continuar.");

    expect(player.wage == originalWage &&
               player.contractWeeks == originalWeeks &&
               team.budget == originalBudget,
           "Evaluar ofertas no debe modificar contratos ni presupuesto.");
}

void testCareerRealCalendarDates() {
    using namespace footballito_calendar;

    Date date;

    expect(
        date.year == 2026 &&
        date.month == 1 &&
        date.day == 30,
        "La temporada chilena 2026 debe comenzar el 30 de enero."
    );

    expect(
        dayOfWeek(date) == 5,
        "El 30 de enero de 2026 debe ser viernes."
    );

    expect(
        advanceOneDay(date) &&
        date.year == 2026 &&
        date.month == 1 &&
        date.day == 31 &&
        dayOfWeek(date) == 6,
        "El dia siguiente debe ser sabado 31 de enero."
    );

    expect(
        advanceOneDay(date) &&
        date.year == 2026 &&
        date.month == 2 &&
        date.day == 1 &&
        dayOfWeek(date) == 7,
        "Despues del 31 de enero debe venir el domingo 1 de febrero."
    );

    Date february2026{2026, 2, 28};

    expect(
        advanceOneDay(february2026) &&
        february2026.month == 3 &&
        february2026.day == 1,
        "Febrero de 2026 debe terminar el dia 28."
    );

    Date leapFebruary{2028, 2, 28};

    expect(
        advanceOneDay(leapFebruary) &&
        leapFebruary.month == 2 &&
        leapFebruary.day == 29,
        "El ano 2028 debe tener 29 de febrero."
    );

    expect(
        advanceOneDay(leapFebruary) &&
        leapFebruary.month == 3 &&
        leapFebruary.day == 1,
        "Despues del 29 de febrero debe venir marzo."
    );

    Date april{2026, 4, 30};

    expect(
        advanceOneDay(april) &&
        april.month == 5 &&
        april.day == 1,
        "Abril debe tener 30 dias."
    );

    Date december{2026, 12, 31};

    expect(
        advanceOneDay(december) &&
        december.year == 2027 &&
        december.month == 1 &&
        december.day == 1,
        "El calendario debe cambiar correctamente de ano."
    );

    expect(
        !isValidDate(Date{2026, 2, 29}) &&
        !isValidDate(Date{2026, 13, 1}) &&
        !isValidDate(Date{2026, 4, 31}),
        "El calendario debe rechazar fechas inexistentes."
    );

    expect(
        isLeapYear(2000) &&
        !isLeapYear(1900) &&
        isLeapYear(2028),
        "Los anos bisiestos deben respetar las reglas gregorianas."
    );
}

void testCareerDailyCalendarDefaults() {
    Career career;

    expect(
        !career.leagueMatchesPlayedThisWeek &&
        career.leaguePointsDeltaThisWeek == 0,
        "Una carrera nueva no debe tener partidos jugados."
    );

    expect(
        career.currentDate.year == 2026 &&
        career.currentDate.month == 1 &&
        career.currentDate.day == 1 && footballito_calendar::isPreseason(career),
        "La carrera debe comenzar el 1 de enero de 2026."
    );

    expect(
        footballito_calendar::dayOfWeek(career.currentDate) == 4,
        "La fecha inicial debe corresponder a jueves."
    );

    expect(
        career.currentSeason == 1,
        "La carrera debe comenzar en la temporada 1."
    );

    expect(
        career.currentWeek == 1,
        "La carrera debe comenzar en la semana 1."
    );

    expect(
        career.currentDay == 4,
        "El dia inicial debe coincidir con el calendario."
    );
}
void testCareerDailyCalendarSaveCompatibility() {
    Career original;

    original.currentSeason = 2;
    original.currentWeek = 4;
    original.currentDay = 4;
    original.currentDate = footballito_calendar::Date{2028, 2, 29};
    original.leagueMatchesPlayedThisWeek = true;
    original.leaguePointsDeltaThisWeek = 3;

    original.allTeams.push_back(
        makeTeam(
            "Calendario FC",
            "primera division",
            70, 3, 3,
            "Balanced",
            "Equilibrado",
            700000
        )
    );

    original.allTeams.push_back(
        makeTeam(
            "Calendario Rival",
            "primera division",
            67, 3, 3,
            "Balanced",
            "Equilibrado",
            620000
        )
    );

    original.setActiveDivision("primera division");

    original.myTeam =
        original.findTeamByName("Calendario FC");

    expect(
        original.myTeam != nullptr,
        "La prueba necesita un club controlado."
    );

    std::ostringstream encoded;

    expect(
        save_serialization::serializeCareer(
            encoded, original
        ),
        "La carrera con calendario diario debe guardarse."
    );

    const std::string saved = encoded.str();

    // Base para comprobar partidas de versiones anteriores.
    const std::string savedWithoutMatchState =
        replaceAllCopy(
            saved, " PLAYED 1 POINTS 3", ""
        );

    const std::string expectedDate =
        "SEASON 2 WEEK 4 DAY 4 DATE 2028 2 29";

    expect(
        saved.find("VERSION 19") != std::string::npos,
        "El guardado actual requiere la version 19."
    );

    expect(
        saved.find(expectedDate) != std::string::npos,
        "El guardado debe registrar el jueves."
    );

    Career loaded;
    std::istringstream input(saved);

    expect(
        save_serialization::deserializeCareer(
            input, loaded
        ),
        "La version 19 debe poder cargarse."
    );

    expect(
        loaded.currentSeason == 2 &&
        loaded.currentWeek == 4 &&
        loaded.currentDay == 4 &&
        loaded.currentDate.year == 2028 &&
        loaded.currentDate.month == 2 &&
        loaded.currentDate.day == 29 &&
        loaded.leagueMatchesPlayedThisWeek &&
        loaded.leaguePointsDeltaThisWeek == 3,
        "La carga debe conservar temporada, semana y jueves."
    );

    // VERSION 18 conservaba la fecha pero no el
    // estado de los encuentros disputados.
    const std::string version18Save = replaceAllCopy(
        savedWithoutMatchState,
        "VERSION 19", "VERSION 18"
    );

    Career version18Loaded;
    std::istringstream version18Input(version18Save);

    expect(
        save_serialization::deserializeCareer(
            version18Input, version18Loaded
        ),
        "La version 18 debe continuar siendo compatible."
    );

    expect(
        version18Loaded.currentDate.year == 2028 &&
        version18Loaded.currentDate.month == 2 &&
        version18Loaded.currentDate.day == 29 &&
        !version18Loaded.leagueMatchesPlayedThisWeek &&
        version18Loaded.leaguePointsDeltaThisWeek == 0,
        "La version 18 debe iniciar sin partidos marcados."
    );

    // La version 17 conserva el dia semanal, pero no
    // conocia una fecha absoluta.
    std::string version17Save = replaceAllCopy(
        savedWithoutMatchState,
        "VERSION 19", "VERSION 17"
    );
    version17Save = replaceAllCopy(
        version17Save,
        expectedDate,
        "SEASON 2 WEEK 4 DAY 4"
    );

    Career version17Loaded;
    std::istringstream version17Input(version17Save);

    expect(
        save_serialization::deserializeCareer(
            version17Input, version17Loaded
        ),
        "La version 17 debe continuar siendo compatible."
    );

    expect(
        version17Loaded.currentSeason == 2 &&
        version17Loaded.currentWeek == 4 &&
        version17Loaded.currentDay == 4 &&
        footballito_calendar::isValidDate(
            version17Loaded.currentDate
        ),
        "La migracion de version 17 debe preservar la semana."
    );

        // Simular una partida anterior al calendario diario.
    std::string legacySave = replaceAllCopy(
        savedWithoutMatchState,
        "VERSION 19",
        "VERSION 16"
    );

    legacySave = replaceAllCopy(
        legacySave,
        expectedDate,
        "SEASON 2 WEEK 4"
    );

    expect(
        legacySave.find("VERSION 16") !=
            std::string::npos &&
        legacySave.find("SEASON 2 WEEK 4\n") !=
            std::string::npos,
        "La prueba debe representar un guardado antiguo."
    );

    Career legacyLoaded;
    std::istringstream legacyInput(legacySave);

    expect(
        save_serialization::deserializeCareer(
            legacyInput, legacyLoaded
        ),
        "La version 16 debe continuar siendo compatible."
    );

    expect(
        legacyLoaded.currentSeason == 2 &&
        legacyLoaded.currentWeek == 4 &&
        legacyLoaded.currentDay == 1,
        "La partida antigua debe comenzar el lunes."
    );

    // Un dia invalido no debe aceptarse.
    const std::string invalidSave = replaceAllCopy(
        saved,
        expectedDate,
        "SEASON 2 WEEK 4 DAY 8 DATE 2028 2 29"
    );

    Career invalidLoaded;
    std::istringstream invalidInput(invalidSave);

    expect(
        !save_serialization::deserializeCareer(
            invalidInput, invalidLoaded
        ),
        "La carga debe rechazar un dia fuera de 1 a 7."
    );

    // VERSION 19 no permite omitir el estado
    // de partidos ni utilizar indicadores invalidos.
    Career missingMatchStateLoaded;
    std::istringstream missingMatchStateInput(
        replaceAllCopy(
            savedWithoutMatchState,
            "VERSION 19", "VERSION 19"
        )
    );

    expect(
        !save_serialization::deserializeCareer(
            missingMatchStateInput,
            missingMatchStateLoaded
        ),
        "La version 19 debe exigir el estado de partidos."
    );

    const std::string invalidPlayedSave = replaceAllCopy(
        saved,
        "PLAYED 1 POINTS 3",
        "PLAYED 2 POINTS 3"
    );

    Career invalidPlayedLoaded;
    std::istringstream invalidPlayedInput(
        invalidPlayedSave
    );

    expect(
        !save_serialization::deserializeCareer(
            invalidPlayedInput, invalidPlayedLoaded
        ),
        "No debe aceptarse un indicador de partido invalido."
    );

    const std::string invalidCalendarSave = replaceAllCopy(
        saved,
        "DATE 2028 2 29",
        "DATE 2026 2 29"
    );

    Career invalidCalendarLoaded;
    std::istringstream invalidCalendarInput(
        invalidCalendarSave
    );

    expect(
        !save_serialization::deserializeCareer(
            invalidCalendarInput, invalidCalendarLoaded
        ),
        "No debe aceptarse el 29 de febrero de 2026."
    );
}
void testCareerProjectedLeagueFixtureDates() {
    using footballito_calendar::Date;
    using footballito_calendar::projectedLeagueMatchDate;
    using footballito_calendar::projectedLeagueMatchDateLabel;

    Date matchDate;

    expect(
        projectedLeagueMatchDate(
            Date{2026, 1, 30}, 1, 1, matchDate
        ) &&
        matchDate.year == 2026 &&
        matchDate.month == 2 &&
        matchDate.day == 1,
        "La primera jornada debe corresponder al 1 de febrero."
    );

    expect(
        projectedLeagueMatchDate(
            Date{2026, 1, 30}, 1, 2, matchDate
        ) &&
        matchDate.year == 2026 &&
        matchDate.month == 2 &&
        matchDate.day == 8,
        "La segunda jornada debe corresponder al 8 de febrero."
    );

    expect(
        projectedLeagueMatchDateLabel(
            Date{2026, 1, 30}, 1, 1
        ) == "Dom 01/02/2026",
        "El calendario debe mostrar dia, mes y anio."
    );

    expect(
        projectedLeagueMatchDate(
            Date{2028, 2, 28}, 3, 3, matchDate
        ) &&
        matchDate.year == 2028 &&
        matchDate.month == 3 &&
        matchDate.day == 5,
        "Debe respetarse febrero en un anio bisiesto."
    );

    expect(
        !projectedLeagueMatchDate(
            Date{2026, 2, 8}, 3, 2, matchDate
        ),
        "No deben proyectarse jornadas anteriores como futuras."
    );
}

void testLeagueWeekdayDistribution() {
    using namespace footballito_calendar;
    for (size_t count = 1; count <= 12; ++count) {
        int visits[7] = {};
        for (int week = 2; week <= 8; ++week) {
            int matches[7] = {};
            for (size_t i = 0; i < count; ++i) {
                const int day = leagueWeekday(1, week, i, count);
                expect(day >= 1 && day <= 7, "El dia debe pertenecer a la semana.");
                ++matches[day - 1];
                ++visits[day - 1];
            }
            for (int number : matches) {
                expect(number >= static_cast<int>(count / 7) &&
                       number <= static_cast<int>((count + 6) / 7),
                       "Los partidos deben quedar repartidos de forma equilibrada.");
            }
        }
        for (int number : visits) {
            expect(number == static_cast<int>(count), "Los dias deben rotar entre jornadas.");
        }
    }
    for (size_t i = 0; i < 8; ++i) {
        const int day = leagueWeekday(1, 1, i, 8);
        expect(day >= 5 && day <= 7, "La carrera empieza un viernes.");
    }
    expect(projectedLeagueMatchDateLabel({2028, 2, 28}, 3, 3, 2) == "Mar 29/02/2028" &&
           projectedLeagueMatchDateLabel({2026, 1, 31}, 1, 2, 1) == "Lun 02/02/2026",
           "Las fechas entre semana deben respetar el calendario.");
}

void prepareDistributedLeagueWeek(Career& career) {
    for (const string division : {"primera division", "primera b"}) {
        career.divisions.push_back({division, "data/LigaChilena/" + division, division});
        for (int i = 0; i < 14; ++i) {
            Team team = makeTeam(division + " FC " + to_string(i), division, 70, 3, 3,
                                 "Balanced", "Equilibrado", 700000);
            team.tiebreakerSeed = i + 1;
            career.allTeams.push_back(team);
        }
    }
    career.currentSeason = 1;
    career.currentWeek = 2;
    career.currentDate = {2026, 2, 2};
    career.currentDay = 1;
    career.setActiveDivision("primera division");
    career.cupActive = false;
    career.myTeam = career.getActiveTeamAt(career.schedule.at(1).at(0).first);
    career.syncActiveHumanManager();
}

void testLeagueDailyResultsAndReload() {
    using namespace footballito_calendar;
    Career original, restored;
    prepareDistributedLeagueWeek(original);
    Career* current = &original;
    const auto fixture = nextManagedFixture(original);
    expect(fixture.week == 2 && fixture.weekday == 4, "El equipo debe jugar el jueves.");
    original.myTeam->players.front().matchesSuspended = 2;
    const int contract = original.myTeam->players.front().contractWeeks;
    int points = 0;
    for (int day = 1; day <= 7; ++day) {
        expect(canPlayManagedLeagueMatchToday(*current) == (day == 4),
               "Jugar partido solo se habilita el dia del club.");
        if (day == 4) {
            expect(playScheduledCareerMatchService(*current).ok &&
                   current->currentDate.day == 5 && !current->leagueMatchesPlayedThisWeek,
                   "El partido del jueves no debe cerrar la jornada ni avanzar la fecha.");
            points = current->myTeam->points;
            expect(current->myTeam->players.front().matchesSuspended == 1,
                   "La suspension se descuenta al jugar.");
            ostringstream output;
            expect(save_serialization::serializeCareer(output, *current),
                   "La jornada parcial debe poder guardarse.");
            istringstream input(output.str());
            expect(save_serialization::deserializeCareer(input, restored) && restored.myTeam,
                   "La jornada parcial debe poder recuperarse.");
            current = &restored;
            expect(!playScheduledCareerMatchService(*current).ok &&
                   nextManagedFixture(*current).week == 3,
                   "Al cargar debe aparecer el siguiente rival sin repetir el partido.");
        }
        expect(current->myTeam->players.front().contractWeeks == contract,
               "El contrato solo cambia al cerrar el domingo.");
        expect(simulateCareerDayService(*current).ok, "El calendario debe avanzar cada dia.");
        for (const string division : {"primera division", "primera b"}) {
            int results = 0;
            for (const auto& match : current->worldMatchHistory) {
                if (match.competition != "Liga" || match.divisionId != division) continue;
                ++results;
                expect(match.week == 2 && match.playedDate == to_string(results + 1) + "/2/2026",
                       "Cada division debe disputar un partido por dia en la fecha correcta.");
            }
            expect(results == day, "No debe faltar ni repetirse un encuentro al avanzar.");
        }
    }
    expect(current->currentWeek == 3 && current->currentDay == 1 &&
           current->myTeam->points == points && current->myTeam->players.front().matchesSuspended == 1 &&
           current->myTeam->players.front().contractWeeks == contract - 1,
           "El domingo debe cerrar la semana una sola vez y conservar puntos y sanciones.");
    for (const auto& team : current->allTeams) {
        expect(team.wins + team.draws + team.losses == 1, "Cada club debe jugar una sola vez.");
    }
}

void testLeagueDailyAndWeeklySimulationAgree() {
    Career daily, weekly;
    setRandomSeed(31);
    prepareDistributedLeagueWeek(daily);
    setRandomSeed(31);
    prepareDistributedLeagueWeek(weekly);
    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.presentation = WeekSimulationPresentation::Compact;
    ScopedCareerRuntimeContext scope(runtime);
    setRandomSeed(31);
    bool advanced = true;
    for (int day = 1; day <= 7; ++day) {
        if (footballito_calendar::canPlayManagedLeagueMatchToday(daily)) {
            advanced = playScheduledCareerMatchService(daily).ok && advanced;
        }
        advanced = simulateCareerDayService(daily).ok && advanced;
    }
    setRandomSeed(31);
    const auto result = simulateCareerWeekService(weekly);
    resetRandomSeed();
    expect(advanced && result.ok && daily.worldMatchHistory.size() == 14 &&
           weekly.worldMatchHistory.size() == 14,
           "Ambas formas de avanzar deben completar los catorce encuentros.");
    for (size_t i = 0; i < daily.worldMatchHistory.size(); ++i) {
        const auto& a = daily.worldMatchHistory[i];
        const auto& b = weekly.worldMatchHistory.at(i);
        expect(a.playedDate == b.playedDate && a.homeTeam == b.homeTeam &&
               a.awayTeam == b.awayTeam && a.homeGoals == b.homeGoals && a.awayGoals == b.awayGoals,
               "La simulacion diaria y semanal deben respetar el mismo orden, fechas y marcadores.");
    }
}

void testLeagueWeekFromMidweek() {
    Career career;
    prepareDistributedLeagueWeek(career);
    // Una partida anterior puede llegar al miércoles con toda la jornada pendiente.
    career.currentDate = {2026, 2, 4};
    career.currentDay = 3;
    expect(simulateCareerDayService(career).ok && career.worldMatchHistory.size() == 6,
           "Deben recuperarse los pendientes del lunes y martes en ambas divisiones.");
    expect(playScheduledCareerMatchService(career).ok, "Debe jugarse el jueves.");
    expect(simulateCareerWeekService(career).ok && career.currentDay == 1 &&
           career.currentDate.day == 9 && career.currentWeek == 3,
           "Simular la semana debe terminar el lunes siguiente.");
    int results[7] = {};
    for (const auto& record : career.worldMatchHistory) {
        if (record.competition != "Liga") continue;
        expect(record.week == 2 && record.playedDate.size() >= 1, "Cada partido debe tener fecha.");
        const int index = stoi(record.playedDate) - 2;
        expect(index >= 2 && index < 7, "La fecha debe estar entre el miercoles y el domingo.");
        ++results[index];
    }
    expect(results[2] == 6 && results[3] == 2 && results[4] == 2 &&
           results[5] == 2 && results[6] == 2,
           "El avance semanal debe respetar la fecha de cada encuentro sin repetir resultados.");
}

void preparePreseason(Career& career) {
    for (int i = 0; i < 8; ++i) {
        career.allTeams.push_back(makeTeam("Enero " + to_string(i), "primera division",
                                          72, 3, 3, "Balanced", "Equilibrado", 2000000));
    }
    career.setActiveDivision("primera division");
    career.myTeam = career.getActiveTeamAt(0);
    career.syncActiveHumanManager();
    career.initializeSeasonCup();
    career.myTeam->trainingFocus = "Fisico";
}

void testPreseasonFullJanuary() {
    using namespace footballito_calendar;
    Career career;
    preparePreseason(career);
    const auto cupRound = career.cupRound;
    const auto confidence = career.boardConfidence;
    const auto contract = career.myTeam->players.front().contractWeeks;
    const auto initialBudget = career.myTeam->budget;
    int friendlies = 0;
    for (int day = 1; day < 30; ++day) {
        const bool matchDay = day == 10 || day == 17 || day == 24;
        expect(career.currentDate.day == day && isPreseason(career) && career.currentWeek == 1 &&
               career.currentDay == dayOfWeek(career.currentDate) && transfer_market::isTransferWindowOpen(career),
               "La pretemporada debe conservar la fecha, jornada inicial y mercado abierto.");
        expect(!canPlayManagedLeagueMatchToday(career) && canPlayManagedMatchToday(career) == matchDay,
               "Solo deben habilitarse los amistosos de enero.");
        if (matchDay) {
            ++friendlies;
            expect(playScheduledCareerMatchService(career).ok &&
                   !playScheduledCareerMatchService(career).ok && career.currentDate.day == day &&
                   career.lastMatchCenter.competitionLabel == "Amistoso",
                   "Un amistoso se juega una vez y conserva el dia y la ficha.");
        }
        expect(simulateCareerDayService(career).ok, "Se debe poder avanzar cada dia de enero.");
        expect(career.worldMatchHistory.size() == static_cast<size_t>(friendlies * 4) &&
               !career.leagueMatchesPlayedThisWeek && career.cupRound == cupRound &&
               career.boardConfidence == confidence, "No debe haber partidos oficiales ni cambios de directiva.");
        if (day == 4) {
            expect(career.myTeam->players.front().contractWeeks == contract - 1 &&
                   career.myTeam->budget != initialBudget, "El domingo debe actualizar contratos y finanzas.");
        }
    }
    expect(!isPreseason(career) && career.currentWeek == 1 && career.currentDay == 5 &&
           career.currentDate.day == 30 && career.myTeam->players.front().contractWeeks == contract - 4,
           "El viernes 30 debe empezar la liga tras cuatro cierres.");
    for (const auto& match : career.worldMatchHistory) {
        expect(match.competition == "Amistoso" && match.round >= 1 && match.round <= 3 &&
               match.playedDate == to_string(3 + match.round * 7) + "/1/2026",
               "El historial debe distinguir fecha y numero de cada amistoso.");
    }
    for (const auto& team : career.allTeams) {
        expect(team.points == 0 && team.wins + team.draws + team.losses == 0 &&
               team.goalsFor == 0 && team.goalsAgainst == 0, "La tabla debe seguir en cero.");
        for (const auto& player : team.players) {
            expect(player.matchesPlayed == 0 && player.goals == 0 && player.assists == 0 &&
                   player.seasonYellowCards == 0 && player.seasonRedCards == 0,
                   "Los amistosos no deben alterar las estadisticas oficiales.");
        }
    }
    expect(simulateCareerDayService(career).ok && career.worldMatchHistory.size() > 12 &&
           career.worldMatchHistory[12].competition == "Liga" &&
           career.worldMatchHistory[12].playedDate == "30/1/2026",
           "Los primeros partidos oficiales deben disputarse el viernes 30.");
}

void testPreseasonTrainingAndMatchCenter() {
    Career career;
    preparePreseason(career);
    expect(setTrainingFocusService(career, "Resistencia").ok &&
           career.myTeam->trainingFocus == "Resistencia", "Debe poder elegirse el trabajo fisico.");
    expect(setTrainingFocusService(career, "Tactico").ok &&
           !setTrainingFocusService(career, "desconocido").ok &&
           career.myTeam->trainingFocus == "Tactico", "El plan tactico debe admitir solo opciones validas.");
    for (auto& p : career.myTeam->players) {
        p.tacticalDiscipline = 30;
        p.age = 21;
    }
    career.currentDate = {2026, 1, 4};
    career.currentDay = 7;
    expect(simulateCareerDayService(career).ok && career.myTeam->players.front().tacticalDiscipline > 30,
           "El plan elegido debe entrenar al plantel el domingo de pretemporada.");
    career.currentDate = {2026, 1, 10};
    career.currentDay = 6;
    const auto* rival = footballito_calendar::nextManagedFixture(career).opponent;
    static int updates;
    updates = 0;
    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.presentation = WeekSimulationPresentation::MatchCenter;
    runtime.liveMatchState = [](const string&, const string&, const match_engine::InteractiveMatchState&) {
        ++updates;
    };
    runtime.liveMatchDecision = [](const match_engine::InteractiveMatchState&) {
        return match_engine::ManagerDecision{};
    };
    ScopedCareerRuntimeContext scope(runtime);
    expect(rival && playScheduledCareerMatchService(career).ok && updates > 0 &&
           career.lastMatchCenter.opponentName == rival->name &&
           career.lastMatchCenter.competitionLabel == "Amistoso",
           "El Match Center debe dirigir y registrar el amistoso contra el rival anunciado.");
    expect(any_of(career.newsFeed.begin(), career.newsFeed.end(), [](const string& news) {
               return news.find("[Cantera] Juveniles que jugaron el amistoso") != string::npos;
           }), "La cantera debe informar de los jovenes que participaron.");
    for (const auto& player : career.myTeam->players) {
        expect(player.matchesPlayed == 0 && player.startsThisSeason == 0,
               "Los amistosos interactivos no deben contabilizar titularidades oficiales.");
    }
}

void testPreseasonReloadAndWeeklyAdvance() {
    using namespace footballito_calendar;
    Career original;
    preparePreseason(original);
    original.currentDate = {2026, 1, 10};
    original.currentDay = 6;
    expect(playScheduledCareerMatchService(original).ok, "Se necesita un amistoso disputado.");
    ostringstream output;
    expect(save_serialization::serializeCareer(output, original), "Debe poder guardarse el amistoso.");
    Career loaded;
    istringstream input(output.str());
    expect(save_serialization::deserializeCareer(input, loaded) && loaded.myTeam,
           "Debe poder cargarse la pretemporada.");
    expect(!playScheduledCareerMatchService(loaded).ok && nextManagedFixture(loaded).friendlyDay == 17,
           "La recarga no debe repetir un amistoso.");
    for (int date : {12, 19, 26, 30}) {
        expect(simulateCareerWeekService(loaded).ok && loaded.currentWeek == 1 &&
               loaded.currentDate.day == date, "El avance semanal debe detenerse al inicio de liga.");
    }
    expect(loaded.worldMatchHistory.size() == 12 && !isPreseason(loaded) &&
           nextManagedFixture(loaded).week == 1, "La recarga semanal debe conservar los tres amistosos.");
}

void enterLeagueOpeningDay(Career& career) {
    career.currentDate = footballito_calendar::leagueStart;
    career.currentDay = footballito_calendar::dayOfWeek(career.currentDate);
}

void testCareerDailyAdvanceService() {
    Career career;
    enterLeagueOpeningDay(career);

    career.allTeams.push_back(
        makeTeam(
            "Calendario Diario FC",
            "primera division",
            70, 3, 3,
            "Balanced", "Equilibrado", 700000
        )
    );

    career.allTeams.push_back(
        makeTeam(
            "Calendario Diario Rival",
            "primera division",
            68, 3, 3,
            "Balanced", "Equilibrado", 650000
        )
    );

    career.setActiveDivision("primera division");
    career.myTeam =
        career.findTeamByName("Calendario Diario FC");

    expect(
        career.myTeam != nullptr &&
        !career.myTeam->players.empty(),
        "La prueba necesita un equipo con jugadores."
    );

    career.myTeam->players.front().contractWeeks = 104;

    const int originalSeason = career.currentSeason;
    const int originalWeek = career.currentWeek;
    const int originalContract =
        career.myTeam->players.front().contractWeeks;
    const long long originalBudget =
        career.myTeam->budget;

    expect(
        career.currentDate.year == 2026 &&
        career.currentDate.month == 1 &&
        career.currentDate.day == 30 &&
        career.currentDay == 5,
        "La liga debe comenzar el viernes 30 de enero."
    );

    ServiceResult saturday =
        simulateCareerDayService(career);

    expect(
        saturday.ok &&
        career.currentDate.year == 2026 &&
        career.currentDate.month == 1 &&
        career.currentDate.day == 31 &&
        career.currentDay == 6,
        "El viernes debe avanzar al sabado 31 de enero."
    );

    ServiceResult sunday =
        simulateCareerDayService(career);

    expect(
        sunday.ok &&
        career.currentDate.year == 2026 &&
        career.currentDate.month == 2 &&
        career.currentDate.day == 1 &&
        career.currentDay == 7,
        "El sabado debe avanzar al domingo 1 de febrero."
    );

    expect(
        career.currentSeason == originalSeason &&
        career.currentWeek == originalWeek,
        "Dos avances diarios no deben cambiar la semana."
    );

    expect(
        career.myTeam->players.front().contractWeeks ==
            originalContract,
        "Los contratos no deben descontarse cada dia."
    );

    expect(
        career.myTeam->budget == originalBudget,
        "No deben cobrarse gastos semanales cada dia."
    );

    // Sin un calendario competitivo, el domingo
    // debe permanecer intacto.
    career.schedule.clear();

    ServiceResult noSchedule =
        simulateCareerDayService(career);

    expect(
        !noSchedule.ok &&
        career.currentDate.year == 2026 &&
        career.currentDate.month == 2 &&
        career.currentDate.day == 1 &&
        career.currentDay == 7 &&
        career.currentWeek == originalWeek,
        "No debe cerrarse el domingo sin jornada valida."
    );

    // Una fecha real inexistente debe rechazarse.
    career.currentDate =
        footballito_calendar::Date{2026, 2, 29};

    ServiceResult invalidDate =
        simulateCareerDayService(career);

    expect(
        !invalidDate.ok,
        "Debe rechazarse el 29 de febrero de 2026."
    );
}
void testCareerDailySundayWeeklyClose() {
    Career career;

    career.allTeams.push_back(
        makeTeam(
            "Domingo FC",
            "primera division",
            70, 3, 3,
            "Balanced", "Equilibrado", 700000
        )
    );

    career.allTeams.push_back(
        makeTeam(
            "Lunes Rival",
            "primera division",
            68, 3, 3,
            "Balanced", "Equilibrado", 650000
        )
    );

    career.setActiveDivision("primera division");
    career.myTeam =
        career.findTeamByName("Domingo FC");

    expect(
        career.myTeam != nullptr &&
        !career.myTeam->players.empty(),
        "La prueba necesita un equipo con jugadores."
    );

    // Preparar suficientes jornadas para evitar
    // el cierre anticipado de la temporada.
    career.schedule.assign(
        12,
        std::vector<std::pair<int, int>>{{0, 1}}
    );

    career.currentSeason = 1;
    career.currentWeek = 1;
    career.currentDate =
        footballito_calendar::Date{2026, 2, 1};
    career.currentDay = 7;

    career.myTeam->players.front().contractWeeks = 104;

    const int contractBefore =
        career.myTeam->players.front().contractWeeks;

    ServiceResult monday =
        simulateCareerDayService(career);

    expect(
        monday.ok,
        "El domingo debe poder cerrar la jornada."
    );

    expect(
        career.currentDate.year == 2026 &&
        career.currentDate.month == 2 &&
        career.currentDate.day == 2 &&
        career.currentDay == 1,
        "El domingo debe avanzar al lunes 2 de febrero."
    );

    expect(
        career.currentSeason == 1 &&
        career.currentWeek == 2,
        "El cierre dominical debe avanzar una jornada."
    );

    expect(
        career.myTeam->players.front().contractWeeks ==
            contractBefore - 1,
        "El contrato debe descontar una semana al cerrar el domingo."
    );

    const int contractAfter =
        career.myTeam->players.front().contractWeeks;

    const long long budgetAfter =
        career.myTeam->budget;

    ServiceResult tuesday =
        simulateCareerDayService(career);

    expect(
        tuesday.ok &&
        career.currentDate.year == 2026 &&
        career.currentDate.month == 2 &&
        career.currentDate.day == 3 &&
        career.currentDay == 2,
        "El lunes debe avanzar al martes 3 de febrero."
    );

    expect(
        career.currentWeek == 2,
        "El martes no debe avanzar otra jornada."
    );

    expect(
        career.myTeam->players.front().contractWeeks ==
            contractAfter,
        "El martes no debe descontar otra semana de contrato."
    );

    expect(
        career.myTeam->budget == budgetAfter,
        "El martes no debe volver a aplicar finanzas semanales."
    );
}

void testCareerScheduledMatchCanBePlayedSeparately() {
    Career career;

    career.allTeams.push_back(
        makeTeam(
            "Partido FC",
            "primera division",
            70, 3, 3,
            "Balanced", "Equilibrado", 700000
        )
    );

    career.allTeams.push_back(
        makeTeam(
            "Rival Partido",
            "primera division",
            68, 3, 3,
            "Balanced", "Equilibrado", 650000
        )
    );

    career.setActiveDivision("primera division");

    career.myTeam =
        career.findTeamByName("Partido FC");

    expect(
        career.myTeam != nullptr,
        "Se necesita un club controlado."
    );

    career.schedule.assign(
        12,
        std::vector<std::pair<int, int>>{{0, 1}}
    );

    career.currentSeason = 1;
    career.currentWeek = 1;
    career.currentDate =
        footballito_calendar::Date{2026, 1, 31};
    career.currentDay = 6;

    const int originalPoints =
        career.myTeam->points;

    expect(
        !footballito_calendar::canPlayManagedLeagueMatchToday(
            career
        ),
        "El boton Jugar partido no debe activarse el sabado."
    );

    ServiceResult early =
        playScheduledCareerMatchService(career);

    expect(career.myTeam->players.front().weeklyProgress.empty(),
           "Un intento de jugar antes de la fecha no debe crear historial.");
    expect(
        !early.ok &&
        career.myTeam->points == originalPoints &&
        !career.leagueMatchesPlayedThisWeek,
        "No debe jugarse un partido antes de su fecha."
    );

    career.currentDate =
        footballito_calendar::Date{2026, 2, 1};
    career.currentDay = 7;

    expect(
        footballito_calendar::canPlayManagedLeagueMatchToday(
            career
        ),
        "El boton Jugar partido debe activarse el domingo."
    );

    const int formBefore = career.myTeam->players.front().currentForm;
    ServiceResult played =
        playScheduledCareerMatchService(career);

    expect(career.myTeam->players.front().weeklyProgress.size() == 1 &&
               career.myTeam->players.front().weeklyProgress.front().form == formBefore,
           "El historial debe recoger la forma previa al partido jugado por separado.");
    expect(
        played.ok &&
        career.leagueMatchesPlayedThisWeek,
        "El domingo debe permitirse jugar la jornada."
    );

    expect(
        career.currentDate.year == 2026 &&
        career.currentDate.month == 2 &&
        career.currentDate.day == 1 &&
        career.currentWeek == 1,
        "Jugar un partido no debe avanzar el calendario."
    );

    const int pointsAfter =
        career.myTeam->points;

    expect(
        career.leaguePointsDeltaThisWeek ==
            pointsAfter - originalPoints,
        "Los puntos del encuentro deben quedar registrados."
    );

    expect(
        !footballito_calendar::canPlayManagedLeagueMatchToday(
            career
        ),
        "El boton Jugar partido debe desactivarse tras jugar."
    );

    ServiceResult duplicate =
        playScheduledCareerMatchService(career);

    expect(
        !duplicate.ok &&
        career.myTeam->points == pointsAfter,
        "No debe poder repetirse la misma jornada."
    );

    ServiceResult monday =
        simulateCareerDayService(career);

    expect(
        monday.ok &&
        career.currentWeek == 2 &&
        career.currentDate.year == 2026 &&
        career.currentDate.month == 2 &&
        career.currentDate.day == 2,
        "Despues del partido debe poder cerrarse la semana."
    );

    expect(
        career.myTeam->points == pointsAfter &&
        !career.leagueMatchesPlayedThisWeek,
        "El cierre no debe repetir partidos y debe reiniciar el estado."
    );
    expect(career.myTeam->players.front().weeklyProgress.size() == 1 &&
               career.myTeam->players.front().weeklyProgress.front().form == formBefore,
           "Cerrar el domingo debe conservar una sola medicion de esa semana.");
}

void testCareerAlreadyPlayedWeekNotRepeated() {
    Career career;

    career.allTeams.push_back(
        makeTeam(
            "Control FC",
            "primera division",
            70, 3, 3,
            "Balanced", "Equilibrado", 700000
        )
    );

    career.allTeams.push_back(
        makeTeam(
            "Rival Control",
            "primera division",
            68, 3, 3,
            "Balanced", "Equilibrado", 650000
        )
    );

    career.setActiveDivision("primera division");

    career.myTeam =
        career.findTeamByName("Control FC");

    expect(
        career.myTeam != nullptr,
        "La prueba necesita un club controlado."
    );

    career.schedule.assign(
        12,
        std::vector<std::pair<int, int>>{{0, 1}}
    );

    career.currentSeason = 1;
    career.currentWeek = 1;

    career.currentDate =
        footballito_calendar::Date{2026, 2, 1};

    career.currentDay = 7;

    // Simular el estado que dejara un encuentro
    // disputado previamente mediante Match Center.
    career.leagueMatchesPlayedThisWeek = true;
    career.leaguePointsDeltaThisWeek = 3;

    const int pointsBefore =
        career.myTeam->points;

    ServiceResult result =
        simulateCareerDayService(career);

    expect(
        result.ok,
        "El cierre semanal debe completarse."
    );

    expect(
        career.myTeam->points == pointsBefore,
        "No deben sumarse puntos por repetir el partido."
    );

    expect(
        career.currentWeek == 2 &&
        career.currentDate.year == 2026 &&
        career.currentDate.month == 2 &&
        career.currentDate.day == 2,
        "Debe comenzar la siguiente jornada el lunes."
    );

    expect(
        !career.leagueMatchesPlayedThisWeek &&
        career.leaguePointsDeltaThisWeek == 0,
        "La nueva jornada debe comenzar sin partidos jugados."
    );
}

void testInteractiveTransferFinalization() {
    Career career;

    career.currentSeason = 3;
    career.currentWeek = 1;
    career.managerReputation = 90;

    career.allTeams.push_back(makeTeam(
        "Comprador Firma",
        "primera division",
        85, 3, 3,
        "Balanced",
        "Equilibrado",
        100000000
    ));

    career.allTeams.push_back(makeTeam(
        "Vendedor Firma",
        "primera division",
        60, 3, 3,
        "Balanced",
        "Equilibrado",
        8000000
    ));

    career.setActiveDivision("primera division");

    career.schedule.assign(
        20,
        vector<pair<int, int>>{{0, 1}}
    );

    career.myTeam =
        career.findTeamByName("Comprador Firma");

    Team* seller =
        career.findTeamByName("Vendedor Firma");

    expect(
        career.myTeam != nullptr &&
            seller != nullptr,
        "La prueba necesita ambos clubes."
    );

    Team& buyer = *career.myTeam;

    buyer.budget = 100000000;

    // Preparar una plantilla vendedora suficientemente amplia.
    // La regla real impide vender con 18 jugadores o menos.
    expect(
        !seller->players.empty(),
        "La prueba necesita jugadores iniciales."
    );

    for (size_t i = seller->players.size(); i <= 18; ++i) {
        Player reserve = seller->players.front();
        reserve.name = "Reserva Firma " + std::to_string(i);
        seller->addPlayer(reserve);
    }

    expect(
        !seller->players.empty() &&
            seller->players.size() > 18,
        "El vendedor debe tener una plantilla "
        "que permita liberar jugadores."
    );

    expect(
        transfer_market::isTransferWindowOpen(career),
        "La prueba debe comenzar con el mercado abierto."
    );

    Player& player = seller->players.front();

    player.name = "Jugador Firma Interactiva";
    player.value = 500000;
    player.wage = 25000;
    player.contractWeeks = 52;
    player.happiness = 80;
    player.wantsToLeave = true;
    player.onLoan = false;
    player.ambition = 35;
    player.professionalism = 80;
    player.adaptation = 80;

    const string playerName = player.name;

    const NegotiationProfile profile =
        NegotiationProfile::Balanced;

    const NegotiationPromise promise =
        NegotiationPromise::Starter;

    ClubTransferNegotiationSession clubSession =
        beginClubTransferNegotiation(
            career, buyer, *seller, player
        );

    TransferOffer clubOffer;

    clubOffer.transferFee =
        clubSession.sellerDemand.transferFee;

    expect(
        clubOffer.transferFee > 0 &&
            clubOffer.transferFee < buyer.budget,
        "El precio solicitado debe ser positivo "
        "y estar dentro del presupuesto."
    );

    const ClubTransferNegotiationResponse clubResponse =
        submitClubTransferNegotiationOffer(
            career, buyer, *seller, player,
            clubSession, clubOffer
        );

    expect(
        clubResponse.decision ==
            ClubTransferNegotiationDecision::Accepted &&
            clubSession.completed &&
            clubSession.accepted,
        "El club vendedor debe aceptar el acuerdo."
    );

    PlayerTransferNegotiationSession playerSession =
        beginPlayerTransferNegotiation(
            career, buyer, *seller, player,
            clubSession, profile, promise
        );

    expect(
        !playerSession.completed &&
            playerSession.requestedTerms.wage > 0,
        "Debe comenzar la negociacion contractual."
    );

    const ContractOffer contract =
        playerSession.requestedTerms;

    const PlayerTransferNegotiationResponse playerResponse =
        submitPlayerTransferNegotiationOffer(
            career, buyer, *seller, player,
            playerSession, contract, promise
        );

    expect(
        playerResponse.decision ==
            PlayerTransferNegotiationDecision::Accepted &&
            playerSession.completed &&
            playerSession.accepted &&
            !playerSession.transferCompleted,
        "El representante debe aceptar el contrato "
        "sin completar todavia el fichaje."
    );

    const long long buyerBudget = buyer.budget;
    const long long sellerBudget = seller->budget;

    const size_t buyerPlayers = buyer.players.size();
    const size_t sellerPlayers = seller->players.size();
    const size_t promiseCount =
        career.activePromises.size();

    const long long fee =
        clubSession.agreedTerms.transferFee;

    const long long totalCost =
        fee +
        contract.signingBonus +
        contract.agentFee +
        contract.loyaltyBonus;

    // No formalizar sin acuerdo con el vendedor.
    ClubTransferNegotiationSession noClub = clubSession;

    noClub.accepted = false;

    ServiceResult missingClub =
        finalizeInteractiveTransferService(
            career, noClub, playerSession,
            profile, promise
        );

    expect(
        !missingClub.ok,
        "No debe firmarse sin acuerdo del vendedor."
    );

    // No formalizar sin acuerdo contractual.
    PlayerTransferNegotiationSession noPlayer =
        playerSession;

    noPlayer.accepted = false;

    ServiceResult missingPlayer =
        finalizeInteractiveTransferService(
            career, clubSession, noPlayer,
            profile, promise
        );

    expect(
        !missingPlayer.ok,
        "No debe firmarse sin contrato aceptado."
    );

    // El precio debe coincidir entre ambos acuerdos.
    PlayerTransferNegotiationSession wrongFee =
        playerSession;

    ++wrongFee.agreedTransferFee;

    ServiceResult mismatchedFee =
        finalizeInteractiveTransferService(
            career, clubSession, wrongFee,
            profile, promise
        );

    expect(
        !mismatchedFee.ok,
        "Debe rechazarse un precio distinto "
        "al acordado con el vendedor."
    );

    // No permitir alterar el contrato aceptado.
    PlayerTransferNegotiationSession changedContract =
        playerSession;

    ++changedContract.agreedTerms.wage;

    ServiceResult modifiedContract =
        finalizeInteractiveTransferService(
            career, clubSession, changedContract,
            profile, promise
        );

    expect(
        !modifiedContract.ok,
        "Debe rechazarse un contrato alterado."
    );

    // Bloquear fichajes sin presupuesto suficiente.
    buyer.budget = 0;

    ServiceResult insufficientBudget =
        finalizeInteractiveTransferService(
            career, clubSession, playerSession,
            profile, promise
        );

    expect(
        !insufficientBudget.ok &&
            buyer.budget == 0,
        "El servicio debe bloquear fichajes "
        "sin presupuesto."
    );

    buyer.budget = buyerBudget;

    // Comprobar que el mercado cerrado bloquea la firma.
    career.currentWeek = 8;

    expect(
        !transfer_market::isTransferWindowOpen(career),
        "La semana 8 debe tener el mercado cerrado."
    );

    ServiceResult closedWindow =
        finalizeInteractiveTransferService(
            career, clubSession, playerSession,
            profile, promise
        );

    expect(
        !closedWindow.ok,
        "No debe completarse un fichaje "
        "fuera de la ventana."
    );

    career.currentWeek = 1;

    // Ningun intento fallido debe alterar las plantillas.
    expect(
        buyer.budget == buyerBudget &&
            seller->budget == sellerBudget &&
            buyer.players.size() == buyerPlayers &&
            seller->players.size() == sellerPlayers &&
            career.activePromises.size() ==
                promiseCount &&
            !playerSession.transferCompleted,
        "Los intentos fallidos no deben modificar "
        "dinero, plantillas ni promesas."
    );

    // Formalizar finalmente ambos acuerdos.
    ServiceResult completed =
        finalizeInteractiveTransferService(
            career, clubSession, playerSession,
            profile, promise
        );

    expect(
        completed.ok && playerSession.transferCompleted,
        string("El fichaje interactivo debe completarse. ") +
            joinLines(completed.messages)
    );

    expect(
        buyer.budget == buyerBudget - totalCost &&
            seller->budget == sellerBudget + fee,
        "El comprador debe pagar el coste completo "
        "y el vendedor recibir el traspaso."
    );

    expect(
        buyer.players.size() == buyerPlayers + 1 &&
            seller->players.size() == sellerPlayers - 1,
        "El futbolista debe cambiar de plantilla "
        "exactamente una vez."
    );

    auto signedPlayer = find_if(
        buyer.players.begin(),
        buyer.players.end(),
        [&](const Player& candidate) {
            return candidate.name == playerName;
        }
    );

    expect(
        signedPlayer != buyer.players.end(),
        "El futbolista debe aparecer "
        "en la plantilla compradora."
    );

    expect(
        signedPlayer->wage == contract.wage &&
            signedPlayer->contractWeeks ==
                contract.contractWeeks &&
            signedPlayer->releaseClause ==
                contract.releaseClause &&
            !signedPlayer->onLoan &&
            !signedPlayer->wantsToLeave,
        "El jugador debe conservar "
        "el contrato aceptado."
    );

    const bool stillAtSeller = any_of(
        seller->players.begin(),
        seller->players.end(),
        [&](const Player& candidate) {
            return candidate.name == playerName;
        }
    );

    expect(
        !stillAtSeller,
        "El jugador debe desaparecer "
        "de la plantilla vendedora."
    );

    expect(
        career.activePromises.size() ==
            promiseCount + 1,
        "Debe registrarse la promesa "
        "contractual del fichaje."
    );

    // Impedir que la misma operacion se cobre dos veces.
    ServiceResult repeated =
        finalizeInteractiveTransferService(
            career, clubSession, playerSession,
            profile, promise
        );

    expect(
        !repeated.ok &&
            playerSession.transferCompleted &&
            buyer.budget == buyerBudget - totalCost &&
            seller->budget == sellerBudget + fee &&
            buyer.players.size() == buyerPlayers + 1 &&
            seller->players.size() == sellerPlayers - 1,
        "Una segunda formalizacion debe rechazarse "
        "sin repetir movimientos ni pagos."
    );
}

void testPlayerTransferNegotiationRoundLifecycle() {
    Career career;
    career.currentSeason = 3;
    career.currentWeek = 2;
    career.managerReputation = 90;

    Team buyer = makeTeam(
        "Comprador Contrato Rondas",
        "primera division",
        85, 3, 3,
        "Balanced",
        "Equilibrado",
        100000000
    );

    Team seller = makeTeam(
        "Vendedor Contrato Rondas",
        "primera division",
        60, 3, 3,
        "Balanced",
        "Equilibrado",
        8000000
    );

    buyer.budget = 100000000;

    expect(
        !seller.players.empty(),
        "La prueba requiere un jugador vendedor."
    );

    Player& player = seller.players.front();

    player.name = "Jugador Contrato Rondas";
    player.value = 500000;
    player.wage = 25000;
    player.contractWeeks = 52;
    player.happiness = 80;
    player.wantsToLeave = true;
    player.onLoan = false;

    const NegotiationPromise promise =
        NegotiationPromise::Starter;

    ClubTransferNegotiationSession clubSession =
        beginClubTransferNegotiation(
            career, buyer, seller, player
        );

    TransferOffer transferOffer;
    transferOffer.transferFee =
        clubSession.sellerDemand.transferFee;

    const ClubTransferNegotiationResponse clubResponse =
        submitClubTransferNegotiationOffer(
            career, buyer, seller, player,
            clubSession, transferOffer
        );

    expect(
        clubResponse.decision ==
            ClubTransferNegotiationDecision::Accepted &&
            clubSession.completed &&
            clubSession.accepted,
        "El vendedor debe aceptar primero el traspaso."
    );

    PlayerTransferNegotiationSession session =
        beginPlayerTransferNegotiation(
            career, buyer, seller, player,
            clubSession,
            NegotiationProfile::Balanced,
            promise
        );

    expect(
        !session.completed &&
            session.round == 0,
        "La negociacion contractual debe estar abierta."
    );

    const ContractOffer requested =
        session.requestedTerms;

    ContractOffer reduced = requested;
    reduced.wage = std::max(
        1LL, requested.wage * 80 / 100
    );

    const long long buyerBudget = buyer.budget;
    const long long sellerBudget = seller.budget;

    const size_t buyerPlayers = buyer.players.size();
    const size_t sellerPlayers = seller.players.size();

    // Una oferta invalida no consume rondas.
    ContractOffer invalid = requested;
    invalid.wage = 0;

    const PlayerTransferNegotiationResponse bad =
        submitPlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            session, invalid, promise
        );

    expect(
        bad.decision ==
            PlayerTransferNegotiationDecision::Rejected &&
            session.round == 0 &&
            !session.completed,
        "Una oferta invalida no debe consumir rondas."
    );

    // Una promesa distinta invalida la solicitud.
    const PlayerTransferNegotiationResponse wrongPromise =
        submitPlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            session, requested,
            NegotiationPromise::Rotation
        );

    expect(
        wrongPromise.decision ==
            PlayerTransferNegotiationDecision::Rejected &&
            session.round == 0,
        "Una promesa incompatible no debe avanzar "
        "la negociacion."
    );

    // Primera ronda: contraoferta.
    const PlayerTransferNegotiationResponse first =
        submitPlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            session, reduced, promise
        );

    expect(
        first.decision ==
            PlayerTransferNegotiationDecision::CounterOffer &&
            session.round == 1 &&
            !session.completed &&
            session.lastOffer.wage == reduced.wage,
        "La oferta reducida debe generar una "
        "contraoferta y consumir una ronda."
    );

    expect(
        first.counterOffer.wage > reduced.wage,
        "El representante debe exigir "
        "una mejora salarial."
    );

    // Un acuerdo aceptado conserva sus condiciones.
    PlayerTransferNegotiationSession acceptedSession =
        beginPlayerTransferNegotiation(
            career, buyer, seller, player,
            clubSession,
            NegotiationProfile::Balanced,
            promise
        );

    const PlayerTransferNegotiationResponse accepted =
        submitPlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            acceptedSession, requested, promise
        );

    expect(
        accepted.decision ==
            PlayerTransferNegotiationDecision::Accepted &&
            acceptedSession.completed &&
            acceptedSession.accepted &&
            acceptedSession.round == 1 &&
            acceptedSession.agreedTerms.wage ==
                requested.wage &&
            acceptedSession.agreedTerms.signingBonus ==
                requested.signingBonus &&
            !acceptedSession.transferCompleted,
        "Aceptar un contrato debe registrar "
        "el acuerdo sin completar el fichaje."
    );

    // No reutilizar una sesion ya aceptada.
    const PlayerTransferNegotiationResponse repeated =
        submitPlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            acceptedSession, requested, promise
        );

    expect(
        repeated.decision ==
            PlayerTransferNegotiationDecision::Rejected &&
            acceptedSession.round == 1 &&
            acceptedSession.accepted,
        "Un acuerdo cerrado no puede "
        "consumir mas rondas."
    );

    // Cuatro ofertas insuficientes terminan sin acuerdo.
    PlayerTransferNegotiationSession exhausted =
        beginPlayerTransferNegotiation(
            career, buyer, seller, player,
            clubSession,
            NegotiationProfile::Balanced,
            promise
        );

    for (int i = 0; i < 3; ++i) {
        const PlayerTransferNegotiationResponse response =
            submitPlayerTransferNegotiationOffer(
                career, buyer, seller, player,
                exhausted, reduced, promise
            );

        expect(
            response.decision ==
                PlayerTransferNegotiationDecision::CounterOffer &&
                exhausted.round == i + 1 &&
                !exhausted.completed,
            "Las primeras tres ofertas negociables "
            "deben mantener abierta la sesion."
        );
    }

    const PlayerTransferNegotiationResponse last =
        submitPlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            exhausted, reduced, promise
        );

    expect(
        last.decision ==
            PlayerTransferNegotiationDecision::Rejected &&
            exhausted.round == 4 &&
            exhausted.completed &&
            !exhausted.accepted &&
            !exhausted.rejectionReason.empty(),
        "La cuarta oferta insuficiente debe "
        "cerrar la negociacion sin acuerdo."
    );

    const PlayerTransferNegotiationResponse afterExhaustion =
        submitPlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            exhausted, requested, promise
        );

    expect(
        afterExhaustion.decision ==
            PlayerTransferNegotiationDecision::Rejected &&
            exhausted.round == 4,
        "Una negociacion agotada no puede reabrirse."
    );

    // Retirada voluntaria.
    PlayerTransferNegotiationSession withdrawn =
        beginPlayerTransferNegotiation(
            career, buyer, seller, player,
            clubSession,
            NegotiationProfile::Balanced,
            promise
        );

    withdrawPlayerTransferNegotiation(withdrawn);

    expect(
        withdrawn.withdrawn &&
            withdrawn.completed &&
            !withdrawn.accepted &&
            withdrawn.round == 0 &&
            !withdrawn.rejectionReason.empty(),
        "Retirarse debe cerrar la negociacion "
        "sin consumir rondas."
    );

    const PlayerTransferNegotiationResponse afterWithdrawal =
        submitPlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            withdrawn, requested, promise
        );

    expect(
        afterWithdrawal.decision ==
            PlayerTransferNegotiationDecision::Rejected &&
            withdrawn.round == 0,
        "Una negociacion abandonada "
        "no puede continuar."
    );

    // Una sesion de otra semana no es reutilizable.
    PlayerTransferNegotiationSession outdated =
        beginPlayerTransferNegotiation(
            career, buyer, seller, player,
            clubSession,
            NegotiationProfile::Balanced,
            promise
        );

    Career nextWeek = career;
    ++nextWeek.currentWeek;

    const PlayerTransferNegotiationResponse stale =
        submitPlayerTransferNegotiationOffer(
            nextWeek, buyer, seller, player,
            outdated, requested, promise
        );

    expect(
        stale.decision ==
            PlayerTransferNegotiationDecision::Rejected &&
            outdated.round == 0,
        "Una sesion caducada no debe avanzar."
    );

    expect(
        buyer.budget == buyerBudget &&
            seller.budget == sellerBudget &&
            buyer.players.size() == buyerPlayers &&
            seller.players.size() == sellerPlayers,
        "Negociar el contrato no debe mover "
        "dinero ni jugadores."
    );
}

void testPlayerTransferNegotiationOfferEvaluation() {
    Career career;
    career.currentSeason = 3;
    career.currentWeek = 2;
    career.managerReputation = 90;

    Team buyer = makeTeam(
        "Comprador Evaluacion",
        "primera division",
        85, 3, 3,
        "Balanced",
        "Equilibrado",
        100000000
    );

    Team seller = makeTeam(
        "Vendedor Evaluacion",
        "primera division",
        60, 3, 3,
        "Balanced",
        "Equilibrado",
        8000000
    );

    buyer.budget = 100000000;

    expect(
        !seller.players.empty(),
        "La prueba requiere un jugador vendedor."
    );

    Player& player = seller.players.front();

    player.name = "Jugador Evaluacion";
    player.value = 500000;
    player.wage = 25000;
    player.contractWeeks = 52;
    player.happiness = 80;
    player.wantsToLeave = true;
    player.onLoan = false;

    const NegotiationPromise promise =
        NegotiationPromise::Starter;

    ClubTransferNegotiationSession clubSession =
        beginClubTransferNegotiation(
            career, buyer, seller, player
        );

    TransferOffer transferOffer;
    transferOffer.transferFee =
        clubSession.sellerDemand.transferFee;

    const ClubTransferNegotiationResponse clubResponse =
        submitClubTransferNegotiationOffer(
            career, buyer, seller, player,
            clubSession, transferOffer
        );

    expect(
        clubResponse.decision ==
            ClubTransferNegotiationDecision::Accepted,
        "Debe existir un acuerdo con el vendedor."
    );

    PlayerTransferNegotiationSession session =
        beginPlayerTransferNegotiation(
            career, buyer, seller, player,
            clubSession,
            NegotiationProfile::Balanced,
            promise
        );

    expect(
        !session.completed &&
            session.requestedTerms.wage > 0,
        "La negociacion contractual debe "
        "comenzar correctamente."
    );

    const long long buyerBudget = buyer.budget;
    const long long sellerBudget = seller.budget;
    const size_t buyerPlayers = buyer.players.size();
    const size_t sellerPlayers = seller.players.size();

    const ContractOffer requested =
        session.requestedTerms;

    // Oferta que satisface todas las exigencias.
    const PlayerTransferNegotiationResponse accepted =
        evaluatePlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            session, requested, promise
        );

    expect(
        accepted.decision ==
            PlayerTransferNegotiationDecision::Accepted &&
            accepted.agreementScore >= 91,
        "El representante debe aceptar "
        "sus condiciones solicitadas."
    );

    // Oferta salarial inferior: contraoferta.
    ContractOffer reduced = requested;

    reduced.wage = std::max(
        1LL,
        requested.wage * 80 / 100
    );

    const PlayerTransferNegotiationResponse counter =
        evaluatePlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            session, reduced, promise
        );

    expect(
        counter.decision ==
            PlayerTransferNegotiationDecision::CounterOffer &&
            counter.counterOffer.wage > reduced.wage,
        "Una oferta negociable debe generar "
        "una contraoferta salarial."
    );

    // Las condiciones invalidas deben rechazarse.
    ContractOffer invalid = requested;
    invalid.wage = 0;

    const PlayerTransferNegotiationResponse bad =
        evaluatePlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            session, invalid, promise
        );

    expect(
        bad.decision ==
            PlayerTransferNegotiationDecision::Rejected,
        "Un salario invalido debe rechazarse."
    );

    // No aceptar un rol distinto del prometido.
    ContractOffer wrongRole = requested;
    wrongRole.promisedRole = "Rotacion";

    const PlayerTransferNegotiationResponse role =
        evaluatePlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            session, wrongRole, promise
        );

    expect(
        role.decision !=
            PlayerTransferNegotiationDecision::Accepted,
        "Un rol incorrecto no debe aceptarse."
    );

    // La ultima oferta insuficiente se rechaza.
    PlayerTransferNegotiationSession finalRound =
        session;

    finalRound.round =
        finalRound.maxRounds - 1;

    const PlayerTransferNegotiationResponse rejected =
        evaluatePlayerTransferNegotiationOffer(
            career, buyer, seller, player,
            finalRound, reduced, promise
        );

    expect(
        rejected.decision ==
            PlayerTransferNegotiationDecision::Rejected,
        "La ultima ronda insuficiente "
        "debe terminar sin acuerdo."
    );

    // La negociacion caduca al cambiar de semana.
    Career nextWeek = career;
    ++nextWeek.currentWeek;

    const PlayerTransferNegotiationResponse stale =
        evaluatePlayerTransferNegotiationOffer(
            nextWeek, buyer, seller, player,
            session, requested, promise
        );

    expect(
        stale.decision ==
            PlayerTransferNegotiationDecision::Rejected,
        "Una negociacion antigua no debe "
        "aceptar nuevas ofertas."
    );

    expect(
        session.round == 0 &&
            !session.completed &&
            !session.accepted &&
            buyer.budget == buyerBudget &&
            seller.budget == sellerBudget &&
            buyer.players.size() == buyerPlayers &&
            seller.players.size() == sellerPlayers,
        "Evaluar el contrato no debe modificar "
        "rondas, presupuestos ni plantillas."
    );
}

void testPlayerTransferNegotiationInitialization() {
    Career career;
    career.currentSeason = 3;
    career.currentWeek = 2;
    career.managerReputation = 90;

    Team buyer = makeTeam(
        "Comprador Contratos",
        "primera division",
        85, 3, 3,
        "Balanced",
        "Equilibrado",
        100000000
    );

    Team seller = makeTeam(
        "Vendedor Contratos",
        "primera division",
        60, 3, 3,
        "Balanced",
        "Equilibrado",
        8000000
    );

    buyer.budget = 100000000;

    expect(
        !seller.players.empty(),
        "La prueba necesita un jugador vendedor."
    );

    Player& player = seller.players.front();

    player.name = "Jugador Contratos";
    player.wage = 25000;
    player.value = 500000;
    player.contractWeeks = 52;
    player.happiness = 80;
    player.wantsToLeave = true;
    player.onLoan = false;

    const long long buyerBudget = buyer.budget;
    const long long sellerBudget = seller.budget;
    const size_t buyerPlayers = buyer.players.size();
    const size_t sellerPlayers = seller.players.size();

    ClubTransferNegotiationSession clubSession =
        beginClubTransferNegotiation(
            career, buyer, seller, player
        );

    TransferOffer clubOffer;
    clubOffer.transferFee =
        clubSession.sellerDemand.transferFee;

    const ClubTransferNegotiationResponse clubResponse =
        submitClubTransferNegotiationOffer(
            career,
            buyer,
            seller,
            player,
            clubSession,
            clubOffer
        );

    expect(
        clubResponse.decision ==
            ClubTransferNegotiationDecision::Accepted &&
            clubSession.completed &&
            clubSession.accepted,
        "Primero debe aceptarse el acuerdo "
        "con el club vendedor."
    );

    PlayerTransferNegotiationSession session =
        beginPlayerTransferNegotiation(
            career,
            buyer,
            seller,
            player,
            clubSession,
            NegotiationProfile::Balanced,
            NegotiationPromise::Starter
        );

    expect(
        !session.completed &&
            !session.accepted &&
            !session.withdrawn &&
            session.round == 0 &&
            session.maxRounds == 4,
        "La negociacion contractual debe comenzar "
        "abierta y con cuatro rondas disponibles."
    );

    expect(
        session.buyerClubName == buyer.name &&
            session.sellerClubName == seller.name &&
            session.playerName == player.name &&
            session.agreedTransferFee ==
                clubOffer.transferFee,
        "La sesion debe conservar la identidad "
        "y el precio acordado del traspaso."
    );

    expect(
        session.requestedTerms.wage > 0 &&
            session.requestedTerms.signingBonus > 0 &&
            session.requestedTerms.agentFee > 0 &&
            session.requestedTerms.loyaltyBonus > 0 &&
            session.requestedTerms.appearanceBonus > 0 &&
            session.requestedTerms.releaseClause > 0 &&
            session.requestedTerms.contractWeeks >= 26 &&
            session.requestedTerms.contractWeeks <= 260 &&
            !session.requestedTerms.promisedRole.empty(),
        "El representante debe presentar "
        "condiciones contractuales completas."
    );

    expect(
        session.lastOffer.wage == 0 &&
            session.agreedTerms.wage == 0 &&
            !session.transferCompleted,
        "Iniciar la sesion no debe presentar "
        "ofertas ni completar el fichaje."
    );

    ClubTransferNegotiationSession notAccepted =
        beginClubTransferNegotiation(
            career, buyer, seller, player
        );

    PlayerTransferNegotiationSession invalid =
        beginPlayerTransferNegotiation(
            career,
            buyer,
            seller,
            player,
            notAccepted,
            NegotiationProfile::Balanced,
            NegotiationPromise::Starter
        );

    expect(
        invalid.completed &&
            !invalid.accepted &&
            !invalid.rejectionReason.empty(),
        "No debe negociarse el contrato "
        "sin acuerdo previo con el vendedor."
    );

    expect(
        buyer.budget == buyerBudget &&
            seller.budget == sellerBudget &&
            buyer.players.size() == buyerPlayers &&
            seller.players.size() == sellerPlayers,
        "Preparar un contrato no debe mover "
        "dinero ni jugadores."
    );
}

void testClubTransferNegotiationRoundLifecycle() {
    Career career;
    career.currentSeason = 3;
    career.currentWeek = 2;

    Team buyer = makeTeam(
        "Comprador Rondas",
        "primera division",
        70, 3, 3,
        "Balanced",
        "Equilibrado",
        100000000
    );

    Team seller = makeTeam(
        "Vendedor Rondas",
        "primera division",
        68, 3, 3,
        "Balanced",
        "Equilibrado",
        8000000
    );

    buyer.budget = 100000000;

    expect(
        !seller.players.empty(),
        "La prueba necesita un jugador vendedor."
    );

    const Player& player = seller.players.front();

    ClubTransferNegotiationSession session =
        beginClubTransferNegotiation(
            career, buyer, seller, player
        );

    TransferOffer lowOffer;
    lowOffer.transferFee = max(
        1LL,
        session.sellerDemand.transferFee / 2
    );

    TransferOffer acceptableOffer;
    acceptableOffer.transferFee =
        session.sellerDemand.transferFee;

    expect(
        acceptableOffer.transferFee > 0 &&
            acceptableOffer.transferFee <= buyer.budget,
        "La prueba necesita presupuesto suficiente."
    );

    const long long buyerBudget = buyer.budget;
    const long long sellerBudget = seller.budget;
    const size_t buyerPlayers = buyer.players.size();
    const size_t sellerPlayers = seller.players.size();

    // Una oferta invalida no consume rondas.
    TransferOffer invalidOffer;
    invalidOffer.transferFee = 0;

    const ClubTransferNegotiationResponse invalid =
        submitClubTransferNegotiationOffer(
            career, buyer, seller, player,
            session, invalidOffer
        );

    expect(
        invalid.decision ==
            ClubTransferNegotiationDecision::Rejected &&
            session.round == 0 &&
            !session.completed,
        "Una oferta invalida no debe consumir rondas."
    );

    TransferOffer unsupported = acceptableOffer;
    unsupported.sellOnPercentage = 20;

    const ClubTransferNegotiationResponse unsupportedResult =
        submitClubTransferNegotiationOffer(
            career, buyer, seller, player,
            session, unsupported
        );

    expect(
        unsupportedResult.decision ==
            ClubTransferNegotiationDecision::Rejected &&
            session.round == 0,
        "Una condicion no implementada no debe "
        "consumir rondas."
    );

    // La primera oferta baja genera contraoferta.
    const ClubTransferNegotiationResponse first =
        submitClubTransferNegotiationOffer(
            career, buyer, seller, player,
            session, lowOffer
        );

    expect(
        first.decision ==
            ClubTransferNegotiationDecision::CounterOffer &&
            session.round == 1 &&
            !session.completed &&
            session.lastOffer.transferFee ==
                lowOffer.transferFee,
        "La primera oferta debe registrar una ronda "
        "y mantener la negociacion abierta."
    );

    expect(
        first.counterOffer.transferFee >
            lowOffer.transferFee,
        "La contraoferta debe superar "
        "la propuesta insuficiente."
    );

    // Una sesion nueva puede cerrarse por acuerdo.
    ClubTransferNegotiationSession acceptedSession =
        beginClubTransferNegotiation(
            career, buyer, seller, player
        );

    const ClubTransferNegotiationResponse accepted =
        submitClubTransferNegotiationOffer(
            career, buyer, seller, player,
            acceptedSession, acceptableOffer
        );

    expect(
        accepted.decision ==
            ClubTransferNegotiationDecision::Accepted &&
            acceptedSession.completed &&
            acceptedSession.accepted &&
            acceptedSession.round == 1 &&
            acceptedSession.agreedTerms.transferFee ==
                acceptableOffer.transferFee,
        "Una oferta aceptada debe registrar "
        "el acuerdo y cerrar la sesion."
    );

    const ClubTransferNegotiationResponse repeated =
        submitClubTransferNegotiationOffer(
            career, buyer, seller, player,
            acceptedSession, acceptableOffer
        );

    expect(
        repeated.decision ==
            ClubTransferNegotiationDecision::Rejected &&
            acceptedSession.round == 1 &&
            acceptedSession.accepted,
        "Un acuerdo cerrado no puede "
        "volver a consumir rondas."
    );

    // Agotar las cuatro rondas sin acuerdo.
    ClubTransferNegotiationSession exhausted =
        beginClubTransferNegotiation(
            career, buyer, seller, player
        );

    for (int i = 0; i < 3; ++i) {
        const ClubTransferNegotiationResponse response =
            submitClubTransferNegotiationOffer(
                career, buyer, seller, player,
                exhausted, lowOffer
            );

        expect(
            response.decision ==
                ClubTransferNegotiationDecision::CounterOffer &&
                exhausted.round == i + 1 &&
                !exhausted.completed,
            "Las primeras tres ofertas bajas "
            "deben permitir contraofertas."
        );
    }

    const ClubTransferNegotiationResponse last =
        submitClubTransferNegotiationOffer(
            career, buyer, seller, player,
            exhausted, lowOffer
        );

    expect(
        last.decision ==
            ClubTransferNegotiationDecision::Rejected &&
            exhausted.round == 4 &&
            exhausted.completed &&
            !exhausted.accepted,
        "La cuarta oferta insuficiente "
        "debe terminar la negociacion."
    );

    const ClubTransferNegotiationResponse afterExhaustion =
        submitClubTransferNegotiationOffer(
            career, buyer, seller, player,
            exhausted, acceptableOffer
        );

    expect(
        afterExhaustion.decision ==
            ClubTransferNegotiationDecision::Rejected &&
            exhausted.round == 4,
        "No debe poder reabrirse una negociacion agotada."
    );

    // Retirarse cierra la negociacion sin firmar.
    ClubTransferNegotiationSession withdrawn =
        beginClubTransferNegotiation(
            career, buyer, seller, player
        );

    withdrawClubTransferNegotiation(withdrawn);

    expect(
        withdrawn.withdrawn &&
            withdrawn.completed &&
            !withdrawn.accepted &&
            withdrawn.round == 0,
        "Retirarse debe cerrar la sesion "
        "sin consumir rondas."
    );

    const ClubTransferNegotiationResponse afterWithdrawal =
        submitClubTransferNegotiationOffer(
            career, buyer, seller, player,
            withdrawn, acceptableOffer
        );

    expect(
        afterWithdrawal.decision ==
            ClubTransferNegotiationDecision::Rejected &&
            withdrawn.round == 0,
        "Una sesion abandonada no puede reanudarse."
    );

    // Una sesion de otra semana tampoco puede avanzar.
    ClubTransferNegotiationSession outdated =
        beginClubTransferNegotiation(
            career, buyer, seller, player
        );

    Career nextWeek = career;
    ++nextWeek.currentWeek;

    const ClubTransferNegotiationResponse stale =
        submitClubTransferNegotiationOffer(
            nextWeek, buyer, seller, player,
            outdated, acceptableOffer
        );

    expect(
        stale.decision ==
            ClubTransferNegotiationDecision::Rejected &&
            outdated.round == 0,
        "Una negociacion de otra semana "
        "no debe consumir rondas."
    );

    expect(
        buyer.budget == buyerBudget &&
            seller.budget == sellerBudget &&
            buyer.players.size() == buyerPlayers &&
            seller.players.size() == sellerPlayers,
        "Negociar, aceptar o retirarse no debe "
        "mover dinero ni jugadores."
    );
}

void testClubTransferNegotiationOfferEvaluation() {
    Career career;
    career.currentSeason = 3;
    career.currentWeek = 2;

    Team buyer = makeTeam(
        "Comprador Ofertas",
        "primera division",
        70, 3, 3,
        "Balanced",
        "Equilibrado",
        100000000
    );

    Team seller = makeTeam(
        "Vendedor Ofertas",
        "primera division",
        68, 3, 3,
        "Balanced",
        "Equilibrado",
        8000000
    );

    buyer.budget = 100000000;

    expect(
        !seller.players.empty(),
        "La prueba necesita un jugador vendedor."
    );

    const Player& player = seller.players.front();

    ClubTransferNegotiationSession session =
        beginClubTransferNegotiation(
            career, buyer, seller, player
        );

    const long long buyerBudget = buyer.budget;
    const long long sellerBudget = seller.budget;
    const size_t buyerPlayers = buyer.players.size();
    const size_t sellerPlayers = seller.players.size();

    TransferOffer acceptedOffer;
    acceptedOffer.transferFee =
        session.sellerDemand.transferFee;

    expect(
        acceptedOffer.transferFee > 0 &&
            acceptedOffer.transferFee <= buyer.budget,
        "La prueba debe disponer de presupuesto "
        "para una oferta aceptable."
    );

    const ClubTransferNegotiationResponse accepted =
        evaluateClubTransferNegotiationOffer(
            career, buyer, seller, player,
            session, acceptedOffer
        );

    expect(
        accepted.decision ==
            ClubTransferNegotiationDecision::Accepted,
        "El vendedor debe aceptar una oferta "
        "que cubra su expectativa."
    );

    TransferOffer lowOffer;
    lowOffer.transferFee = max(
        1LL,
        session.sellerDemand.transferFee / 2
    );

    const ClubTransferNegotiationResponse counter =
        evaluateClubTransferNegotiationOffer(
            career, buyer, seller, player,
            session, lowOffer
        );

    expect(
        counter.decision ==
            ClubTransferNegotiationDecision::CounterOffer &&
            counter.counterOffer.transferFee >
                lowOffer.transferFee,
        "Una propuesta baja debe generar "
        "una contraoferta superior."
    );

    TransferOffer invalidOffer;
    invalidOffer.transferFee = 0;

    const ClubTransferNegotiationResponse invalid =
        evaluateClubTransferNegotiationOffer(
            career, buyer, seller, player,
            session, invalidOffer
        );

    expect(
        invalid.decision ==
            ClubTransferNegotiationDecision::Rejected,
        "Una oferta sin importe debe rechazarse."
    );

    TransferOffer unsupported = acceptedOffer;
    unsupported.sellOnPercentage = 20;

    const ClubTransferNegotiationResponse unsupportedResult =
        evaluateClubTransferNegotiationOffer(
            career, buyer, seller, player,
            session, unsupported
        );

    expect(
        unsupportedResult.decision ==
            ClubTransferNegotiationDecision::Rejected,
        "Las condiciones aun no implementadas "
        "no deben aceptarse silenciosamente."
    );

    ClubTransferNegotiationSession finalRound = session;
    finalRound.round = finalRound.maxRounds - 1;

    const ClubTransferNegotiationResponse rejected =
        evaluateClubTransferNegotiationOffer(
            career, buyer, seller, player,
            finalRound, lowOffer
        );

    expect(
        rejected.decision ==
            ClubTransferNegotiationDecision::Rejected,
        "Una ultima oferta insuficiente "
        "debe rechazarse."
    );

    Career nextSeason = career;
    ++nextSeason.currentSeason;

    const ClubTransferNegotiationResponse stale =
        evaluateClubTransferNegotiationOffer(
            nextSeason, buyer, seller, player,
            session, acceptedOffer
        );

    expect(
        stale.decision ==
            ClubTransferNegotiationDecision::Rejected,
        "Una sesion de otra temporada "
        "no debe aceptar ofertas."
    );

    expect(
        session.round == 0 &&
            !session.completed &&
            !session.accepted &&
            buyer.budget == buyerBudget &&
            seller.budget == sellerBudget &&
            buyer.players.size() == buyerPlayers &&
            seller.players.size() == sellerPlayers,
        "Evaluar ofertas no debe modificar "
        "la sesion, presupuestos ni plantillas."
    );
}

void testClubTransferNegotiationInitialization() {
    Career career;

    career.currentSeason = 3;
    career.currentWeek = 2;

    Team buyer = makeTeam(
        "Comprador Interactivo",
        "primera division",
        70, 3, 3,
        "Balanced",
        "Equilibrado",
        9000000
    );

    Team seller = makeTeam(
        "Vendedor Interactivo",
        "primera division",
        68, 3, 3,
        "Balanced",
        "Equilibrado",
        8000000
    );

    expect(
        !seller.players.empty(),
        "La prueba necesita un jugador vendedor."
    );

    const Player& player = seller.players.front();

    const long long buyerBudget = buyer.budget;
    const long long sellerBudget = seller.budget;

    const size_t buyerPlayers = buyer.players.size();
    const size_t sellerPlayers = seller.players.size();

    ClubTransferNegotiationSession session =
        beginClubTransferNegotiation(
            career,
            buyer,
            seller,
            player
        );

    expect(
        session.buyerClubName == buyer.name &&
            session.sellerClubName == seller.name &&
            session.playerName == player.name,
        "La sesion debe identificar ambos clubes "
        "y el jugador."
    );

    expect(
        session.startSeason == 3 &&
            session.startWeek == 2,
        "La sesion debe registrar el momento "
        "de inicio."
    );

    expect(
        session.sellerDemand.transferFee > 0,
        "El vendedor debe establecer "
        "una expectativa economica positiva."
    );

    expect(
        session.round == 0 &&
            session.maxRounds == 4 &&
            !session.completed &&
            !session.accepted &&
            !session.withdrawn,
        "La negociacion debe comenzar abierta "
        "y sin rondas consumidas."
    );

    expect(
        session.lastOffer.transferFee == 0 &&
            session.agreedTerms.transferFee == 0,
        "No debe existir una oferta presentada "
        "ni un acuerdo al iniciar."
    );

    expect(
        buyer.budget == buyerBudget &&
            seller.budget == sellerBudget &&
            buyer.players.size() == buyerPlayers &&
            seller.players.size() == sellerPlayers,
        "Iniciar la negociacion no debe "
        "modificar clubes ni presupuestos."
    );

    ClubTransferNegotiationSession invalid =
        beginClubTransferNegotiation(
            career,
            buyer,
            buyer,
            player
        );

    expect(
        invalid.completed &&
            !invalid.accepted,
        "No debe permitirse negociar "
        "con el mismo club."
    );
}

void testRenewalNegotiationRoundLifecycle() {
    Team team = makeTeam(
        "Club Rondas",
        "primera division",
        70, 3, 3,
        "Balanced",
        "Equilibrado",
        9000000
    );

    expect(!team.players.empty(),
           "Se necesita un jugador para las pruebas de rondas.");

    Player& player = team.players.front();
    player.name = "Jugador Rondas";
    player.age = 26;
    player.wage = 25000;
    player.value = 500000;
    player.contractWeeks = 52;
    player.happiness = 80;
    player.wantsToLeave = false;
    player.promisedRole.clear();

    const NegotiationPromise promise =
        NegotiationPromise::Starter;

    const int currentWeek = 1;

    RenewalNegotiationSession session =
        beginRenewalNegotiation(
            team, player, promise, currentWeek
        );

    const ContractOffer requested = session.requestedTerms;

    ContractOffer negotiable = requested;
    negotiable.wage =
        max(1LL, requested.wage * 75 / 100);

    const long long originalBudget = team.budget;
    const long long originalWage = player.wage;
    const int originalWeeks = player.contractWeeks;

    const RenewalNegotiationResponse first =
        submitRenewalNegotiationOffer(
            team, player, session, negotiable,
            promise, currentWeek
        );

    expect(first.decision ==
               RenewalNegotiationDecision::CounterOffer,
           "La primera propuesta debe generar una contraoferta.");

    expect(session.round == 1 &&
               !session.completed &&
               session.lastOffer.wage == negotiable.wage,
           "La primera oferta debe avanzar la negociacion una ronda.");

    const RenewalNegotiationResponse second =
        submitRenewalNegotiationOffer(
            team, player, session, requested,
            promise, currentWeek
        );

    expect(second.decision ==
               RenewalNegotiationDecision::Accepted,
           "Aceptar las exigencias debe cerrar el acuerdo.");

    expect(session.round == 2 && session.completed && session.accepted,
           "La aceptacion debe cerrar la sesion en la segunda ronda.");

    const RenewalNegotiationResponse repeated =
        submitRenewalNegotiationOffer(
            team, player, session, requested,
            promise, currentWeek
        );

    expect(repeated.decision ==
               RenewalNegotiationDecision::Rejected &&
               session.round == 2,
           "Una sesion cerrada no debe admitir mas ofertas.");

    RenewalNegotiationSession invalidSession =
        beginRenewalNegotiation(
            team, player, promise, currentWeek
        );

    ContractOffer invalid = requested;
    invalid.wage = 0;

    const RenewalNegotiationResponse invalidResult =
        submitRenewalNegotiationOffer(
            team, player, invalidSession, invalid,
            promise, currentWeek
        );

    expect(invalidResult.decision ==
               RenewalNegotiationDecision::Rejected &&
               invalidSession.round == 0 &&
               !invalidSession.completed &&
               !invalidSession.accepted,
           "Una oferta invalida no debe consumir rondas.");

    RenewalNegotiationSession exhausted =
        beginRenewalNegotiation(
            team, player, promise, currentWeek
        );

    for (int i = 0; i < 3; ++i) {
        const RenewalNegotiationResponse response =
            submitRenewalNegotiationOffer(
                team, player, exhausted, negotiable,
                promise, currentWeek
            );

        expect(response.decision ==
                   RenewalNegotiationDecision::CounterOffer,
               "Las primeras tres rondas deben permitir contraofertas.");

        expect(exhausted.round == i + 1 &&
                   !exhausted.completed,
               "Las rondas intermedias deben mantener la sesion abierta.");
    }

    const RenewalNegotiationResponse last =
        submitRenewalNegotiationOffer(
            team, player, exhausted, negotiable,
            promise, currentWeek
        );

    expect(last.decision ==
               RenewalNegotiationDecision::Rejected &&
               exhausted.round == 4 &&
               exhausted.completed &&
               !exhausted.accepted,
           "La cuarta ronda insuficiente debe terminar la negociacion.");

    RenewalNegotiationSession withdrawn =
        beginRenewalNegotiation(
            team, player, promise, currentWeek
        );

    withdrawRenewalNegotiation(withdrawn);

    expect(withdrawn.withdrawn &&
               withdrawn.completed &&
               !withdrawn.accepted &&
               withdrawn.round == 0,
           "Retirarse debe cerrar la sesion sin consumir rondas.");

    const RenewalNegotiationResponse afterWithdrawal =
        submitRenewalNegotiationOffer(
            team, player, withdrawn, requested,
            promise, currentWeek
        );

    expect(afterWithdrawal.decision ==
               RenewalNegotiationDecision::Rejected &&
               withdrawn.round == 0,
           "Una sesion abandonada no debe poder reanudarse.");

    expect(team.budget == originalBudget &&
               player.wage == originalWage &&
               player.contractWeeks == originalWeeks,
           "Las rondas no deben modificar las finanzas ni el contrato.");
}

void testRenewalAvailableInNextSeason() {
    const NegotiationPromise promise =
        NegotiationPromise::Starter;

    Career career;
    career.currentSeason = 4;
    career.currentWeek = 1;

    career.allTeams.push_back(
        makeTeam(
            "Club Nueva Temporada",
            "primera division",
            70, 3, 3,
            "Balanced",
            "Equilibrado",
            100000000
        )
    );

    career.setActiveDivision("primera division");

    career.myTeam =
        career.findTeamByName("Club Nueva Temporada");

    expect(
        career.myTeam != nullptr &&
            !career.myTeam->players.empty(),
        "La prueba necesita un club con jugadores."
    );

    Team& team = *career.myTeam;
    team.budget = 100000000;

    Player& player = team.players.front();

    player.name = "Jugador Nueva Temporada";
    player.age = 26;
    player.value = 500000;
    player.wage = 25000;
    player.contractWeeks = 40;
    player.happiness = 75;
    player.wantsToLeave = false;
    player.promisedRole.clear();

    // El futbolista ya renovo en la temporada 4.
    player.lastRenewedSeason = career.currentSeason;

    const long long initialBudget = team.budget;
    const long long initialWage = player.wage;
    const int initialContract = player.contractWeeks;

    const ServiceResult blocked =
        renewPlayerContractService(
            career,
            player.name,
            NegotiationProfile::Balanced,
            promise
        );

    expect(
        !blocked.ok,
        "La renovacion repetida debe rechazarse "
        "durante la misma temporada."
    );

    expect(
        team.budget == initialBudget &&
            player.wage == initialWage &&
            player.contractWeeks == initialContract,
        "Un rechazo no debe alterar las finanzas "
        "ni las condiciones del contrato."
    );

    // Reproducir el cambio de temporada del motor.
    ++career.currentSeason;
    career.currentWeek = 1;

    expect(
        career.currentSeason == 5 &&
            player.lastRenewedSeason == 4,
        "El historial debe conservar la temporada "
        "anterior sin bloquear la nueva."
    );

    RenewalNegotiationSession newSession =
        beginRenewalNegotiation(
            team,
            player,
            promise,
            career.currentWeek
        );

    const ContractOffer requested =
        newSession.requestedTerms;

    const RenewalNegotiationResponse accepted =
        submitRenewalNegotiationOffer(
            team,
            player,
            newSession,
            requested,
            promise,
            career.currentWeek
        );

    expect(
        accepted.decision ==
            RenewalNegotiationDecision::Accepted &&
            newSession.completed &&
            newSession.accepted,
        "El jugador debe poder aceptar una nueva "
        "oferta durante la temporada siguiente."
    );

    const ServiceResult signedContract =
        finalizeRenewalNegotiationService(
            career,
            newSession,
            promise
        );

    expect(
        signedContract.ok &&
            newSession.contractSigned,
        "La nueva renovacion debe poder formalizarse."
    );

    expect(
        player.lastRenewedSeason == career.currentSeason,
        "La nueva firma debe registrar "
        "la temporada 5."
    );

    const long long budgetAfterSigning = team.budget;
    const long long wageAfterSigning = player.wage;
    const int contractAfterSigning = player.contractWeeks;
    const long long clauseAfterSigning = player.releaseClause;

    const ServiceResult repeated =
        renewPlayerContractService(
            career,
            player.name,
            NegotiationProfile::Balanced,
            promise
        );

    expect(
        !repeated.ok,
        "No debe permitirse una segunda renovacion "
        "durante la temporada 5."
    );

    expect(
        team.budget == budgetAfterSigning &&
            player.wage == wageAfterSigning &&
            player.contractWeeks == contractAfterSigning &&
            player.releaseClause == clauseAfterSigning,
        "Una segunda renovacion bloqueada no debe "
        "modificar el contrato ni el presupuesto."
    );
}

void testInteractiveRenewalSigningService() {
    const NegotiationPromise promise =
        NegotiationPromise::Starter;

    Career career;
    career.currentSeason = 1;
    career.currentWeek = 1;

    career.allTeams.push_back(
        makeTeam(
            "Club Firma",
            "primera division",
            70, 3, 3,
            "Balanced",
            "Equilibrado",
            100000000
        )
    );

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Club Firma");

    expect(career.myTeam != nullptr,
           "La prueba necesita un club controlado.");

    Team& team = *career.myTeam;
    team.budget = 100000000;

    expect(!team.players.empty(),
           "La prueba necesita un jugador para renovar.");

    Player& player = team.players.front();

    player.name = "Jugador Firma";
    player.age = 26;
    player.value = 500000;
    player.wage = 25000;
    player.contractWeeks = 40;
    player.happiness = 75;
    player.wantsToLeave = false;
    player.promisedRole.clear();

    RenewalNegotiationSession session =
        beginRenewalNegotiation(
            team,
            player,
            promise,
            career.currentWeek
        );

    const ContractOffer offer = session.requestedTerms;

    const RenewalNegotiationResponse response =
        submitRenewalNegotiationOffer(
            team,
            player,
            session,
            offer,
            promise,
            career.currentWeek
        );

    expect(response.decision ==
               RenewalNegotiationDecision::Accepted &&
               session.completed &&
               session.accepted,
           "La oferta completa debe generar un acuerdo aceptado.");

    const long long originalBudget = team.budget;

    const long long upfrontCost =
        offer.signingBonus +
        offer.agentFee +
        offer.loyaltyBonus;

    const size_t originalPromises =
        career.activePromises.size();

    ServiceResult signedResult =
        finalizeRenewalNegotiationService(
            career,
            session,
            promise
        );

    expect(signedResult.ok,
           string("La firma debe completarse: ") +
               joinLines(signedResult.messages));

    expect(session.contractSigned,
           "La sesion debe registrar que el contrato fue firmado.");

    expect(player.lastRenewedSeason == career.currentSeason,
           "La renovacion debe registrar la temporada actual.");

    const long long budgetBeforeRepeatedRenewal = team.budget;

    const ServiceResult repeatedRenewal =
        renewPlayerContractService(
            career,
            player.name,
            NegotiationProfile::Balanced,
            promise
        );

    expect(!repeatedRenewal.ok &&
               team.budget == budgetBeforeRepeatedRenewal,
           "No se debe renovar dos veces al mismo jugador en una temporada.");

    expect(player.wage == offer.wage &&
               player.contractWeeks == offer.contractWeeks &&
               player.releaseClause == offer.releaseClause,
           "La firma debe aplicar las condiciones pactadas.");

    expect(team.budget == originalBudget - upfrontCost,
           "Las primas y comisiones deben descontarse una sola vez.");

    expect(!player.wantsToLeave &&
               player.happiness >= 75,
           "La renovacion debe mejorar la situacion del jugador.");

    expect(career.activePromises.size() ==
               originalPromises + 1,
           "La promesa de titularidad debe registrarse.");

    const long long budgetAfterSigning = team.budget;
    const long long wageAfterSigning = player.wage;
    const int weeksAfterSigning = player.contractWeeks;
    const size_t promisesAfterSigning =
        career.activePromises.size();

    ServiceResult duplicateResult =
        finalizeRenewalNegotiationService(
            career,
            session,
            promise
        );

    expect(!duplicateResult.ok,
           "No se debe permitir una segunda firma.");

    expect(team.budget == budgetAfterSigning &&
               player.wage == wageAfterSigning &&
               player.contractWeeks == weeksAfterSigning &&
               career.activePromises.size() == promisesAfterSigning,
           "La doble firma no debe alterar el presupuesto ni el contrato.");

    Career poorCareer;
    poorCareer.currentSeason = 1;
    poorCareer.currentWeek = 1;

    poorCareer.allTeams.push_back(
        makeTeam(
            "Club Sin Fondos",
            "primera division",
            70, 3, 3,
            "Balanced",
            "Equilibrado",
            1000000
        )
    );

    poorCareer.setActiveDivision("primera division");
    poorCareer.myTeam =
        poorCareer.findTeamByName("Club Sin Fondos");

    expect(poorCareer.myTeam != nullptr,
           "Se necesita el club de presupuesto insuficiente.");

    Team& poorTeam = *poorCareer.myTeam;

    expect(!poorTeam.players.empty(),
           "El club sin fondos necesita un jugador.");

    Player& poorPlayer = poorTeam.players.front();

    poorPlayer.name = "Jugador Sin Fondos";
    poorPlayer.age = 26;
    poorPlayer.value = 500000;
    poorPlayer.wage = 25000;
    poorPlayer.contractWeeks = 40;
    poorPlayer.happiness = 75;
    poorPlayer.wantsToLeave = false;
    poorPlayer.promisedRole.clear();

    RenewalNegotiationSession poorSession =
        beginRenewalNegotiation(
            poorTeam,
            poorPlayer,
            promise,
            poorCareer.currentWeek
        );

    const ContractOffer poorOffer =
        poorSession.requestedTerms;

    const RenewalNegotiationResponse poorAgreement =
        submitRenewalNegotiationOffer(
            poorTeam,
            poorPlayer,
            poorSession,
            poorOffer,
            promise,
            poorCareer.currentWeek
        );

    expect(poorAgreement.decision ==
               RenewalNegotiationDecision::Accepted,
           "El representante puede aceptar antes de verificar fondos.");

    const long long requiredBudget =
        poorOffer.signingBonus +
        poorOffer.agentFee +
        poorOffer.loyaltyBonus +
        poorOffer.wage * 6;

    expect(requiredBudget > 0,
           "La prueba necesita un compromiso financiero positivo.");

    poorTeam.budget = requiredBudget - 1;

    const long long insufficientBudget = poorTeam.budget;
    const long long previousWage = poorPlayer.wage;
    const int previousWeeks = poorPlayer.contractWeeks;
    const long long previousClause = poorPlayer.releaseClause;
    const size_t previousPromises =
        poorCareer.activePromises.size();

    ServiceResult insufficientResult =
        finalizeRenewalNegotiationService(
            poorCareer,
            poorSession,
            promise
        );

    expect(!insufficientResult.ok,
           "Un presupuesto insuficiente debe impedir la firma.");

    expect(poorTeam.budget == insufficientBudget &&
               poorPlayer.wage == previousWage &&
               poorPlayer.contractWeeks == previousWeeks &&
               poorPlayer.releaseClause == previousClause &&
               poorCareer.activePromises.size() == previousPromises &&
               !poorSession.contractSigned &&
               poorPlayer.lastRenewedSeason != poorCareer.currentSeason,
           "La firma fallida no debe modificar contratos ni finanzas.");

    // Una firma fallida debe poder reintentarse con fondos suficientes.
    poorTeam.budget = requiredBudget + 100000;

    ServiceResult recoveredResult =
        finalizeRenewalNegotiationService(
            poorCareer,
            poorSession,
            promise
        );

    expect(recoveredResult.ok && poorSession.contractSigned,
           string("El acuerdo debe poder firmarse al recuperar fondos: ") +
               joinLines(recoveredResult.messages));

    expect(
        poorPlayer.lastRenewedSeason == poorCareer.currentSeason,
        "Una firma recuperada debe registrar la temporada."
    );

    // Una negociacion abandonada nunca puede formalizarse.
    RenewalNegotiationSession withdrawn =
        beginRenewalNegotiation(
            poorTeam,
            poorPlayer,
            promise,
            poorCareer.currentWeek
        );

    withdrawRenewalNegotiation(withdrawn);

    const long long budgetBeforeWithdrawal = poorTeam.budget;

    ServiceResult withdrawnResult =
        finalizeRenewalNegotiationService(
            poorCareer,
            withdrawn,
            promise
        );

    expect(!withdrawnResult.ok &&
               !withdrawn.contractSigned &&
               poorTeam.budget == budgetBeforeWithdrawal,
           "Una negociacion abandonada no debe generar gastos.");
}

void testNegotiationTracksAgentCosts() {
    Career career;
    Team team = makeTeam("Club Grande", "primera division", 74, 4, 4, "Pressing", "Contra-presion", 1500000);
    Player player = team.players.front();
    player.contractWeeks = 40;
    player.value = max(player.value, 200000LL);
    player.releaseClause = max(player.releaseClause, 450000LL);

    const NegotiationState state = runRenewalNegotiation(career,
                                                         team,
                                                         player,
                                                         NegotiationProfile::Balanced,
                                                         NegotiationPromise::Starter,
                                                         12);
    expect(state.playerAccepted,
           "La renovacion de prueba debe cerrarse para validar el paquete contractual.");
    expect(state.agreedAgentFee > 0 && state.agreedLoyaltyBonus > 0,
           "La negociacion debe capturar fee de agente y bonus de fidelidad.");
    expect(state.agreedAppearanceBonus > 0,
           "La negociacion debe incluir bonus por partido.");
}

void testRoleDutyShapesMatchSnapshot() {
    Player player = makePlayer("Duty Test", "DEF", 68, 74, 24, 72, 72);
    player.role = "Carrilero";

    int attackAttack = player.attack;
    int defenseAttack = player.defense;
    player.roleDuty = "Ataque";
    match_internal::applyRoleModifier(player, attackAttack, defenseAttack);

    int attackDefend = player.attack;
    int defenseDefend = player.defense;
    player.roleDuty = "Defensa";
    match_internal::applyRoleModifier(player, attackDefend, defenseDefend);

    expect(attackAttack > attackDefend,
           "El duty ofensivo debe subir mas el peso ofensivo del rol respecto al duty defensivo.");
    expect(defenseDefend > defenseAttack,
           "El duty defensivo debe subir mas el peso defensivo del rol respecto al duty ofensivo.");
}

void testTeamIdentitySeedsWorldMetadata() {
    Team team = makeTeam("Metadata FC", "primera division", 69, 3, 3, "Pressing", "Contra-presion", 700000);
    team.headCoachName.clear();
    team.transferPolicy.clear();
    team.scoutingRegions.clear();
    team.goalkeepingCoach = 0;
    team.performanceAnalyst = 0;

    ensureTeamIdentity(team);

    expect(!team.headCoachName.empty(), "La identidad del club debe sembrar un entrenador principal.");
    expect(!team.transferPolicy.empty(), "La identidad del club debe sembrar una politica de mercado.");
    expect(!team.scoutingRegions.empty(), "La identidad del club debe sembrar una red minima de scouting.");
    expect(team.goalkeepingCoach > 0 && team.performanceAnalyst > 0,
           "La identidad del club debe completar el staff ampliado.");
}

void testManagerInboxTracksNewsAndScouting() {
    Career career;
    career.currentSeason = 1;
    career.currentWeek = 3;
    career.allTeams.push_back(makeTeam("Inbox United", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 800000));
    career.allTeams.push_back(makeTeam("Region Sur FC", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 620000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Inbox United");
    expect(career.myTeam != nullptr, "La prueba de inbox necesita club usuario.");

    career.myTeam->scoutingRegions = {"Metropolitana", "Sur"};
    career.findTeamByName("Region Sur FC")->youthRegion = "Sur";
    career.addNews("[Mundo] Prueba de noticia prioritaria.");
    const size_t before = career.managerInbox.size();
    const ScoutingSessionResult session = runScoutingSessionService(career, "Sur", "DEF");
    expect(session.service.ok, "La sesion de scouting de prueba debe completarse.");
    expect(career.managerInbox.size() > before,
           "El inbox del manager debe crecer con noticias y scouting relevante.");
}

void testConfiguredWorldDataLoads() {
    const int managerChangeChance = world_state_service::worldRuleValue("manager_change_chance", 0);
    const vector<string> regions = world_state_service::listConfiguredScoutingRegions();
    expect(managerChangeChance > 0, "Las reglas de mundo configuradas deben cargarse desde CSV o fallback.");
    expect(find(regions.begin(), regions.end(), "Internacional") != regions.end(),
           "La lista configurable de regiones debe exponer la cobertura internacional.");
}

void testLeagueRegistryLoadsConfiguredData() {
    const vector<DivisionInfo>& divisions = listRegisteredDivisions();
    expect(!divisions.empty(), "El registro de ligas debe exponer divisiones configuradas.");
    expect(divisions.front().folder.find("LigaChilena") != string::npos,
           "El registro de ligas debe entregar carpetas de datos reales.");
    expect(registeredCompetitionRulesPath().find("competition_rules.csv") != string::npos,
           "El registro de ligas debe exponer la ruta de reglas de competicion.");
}

void testAnalyticsAndInboxServicesProduceUsefulBlocks() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 5;
    career.allTeams.push_back(makeTeam("Analitica FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 800000));
    career.allTeams.push_back(makeTeam("Rival Analitico", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 620000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Analitica FC");
    expect(career.myTeam != nullptr, "La prueba de analitica necesita club usuario.");
    career.lastMatchCenter.opponentName = "Rival Analitico";
    career.lastMatchCenter.myGoals = 2;
    career.lastMatchCenter.oppGoals = 1;
    career.lastMatchCenter.myExpectedGoalsTenths = 16;
    career.lastMatchCenter.oppExpectedGoalsTenths = 8;
    career.lastMatchCenter.tacticalSummary = "Se gano la espalda del rival.";
    career.lastMatchCenter.fatigueSummary = "El lateral derecho termino cargado.";
    career.addInboxItem("Hay revision de contratos en tres puestos.", "Directiva");
    career.scoutInbox.push_back("Scout: aparece una opcion joven en el sur.");

    const auto analytics = analytics_service::buildTeamAnalyticsLines(career, *career.myTeam);
    const auto inbox = inbox_service::buildInboxSummaryLines(career, 4);
    expect(!analytics.empty() && analytics.front().find("Indice ofensivo") != string::npos,
           "El data hub debe producir lineas utiles para reportes y GUI.");
    expect(!inbox.empty() && inbox.front().find("|") != string::npos,
           "El inbox combinado debe resumir canal y contenido.");
}

void testGameSettingsCycleAndDifficultyImpact() {
    GameSettings settings;

    const GameDifficulty previousDifficulty =
        currentCareerRuntimeContext().difficulty;

    {
        CareerRuntimeContext context =
            currentCareerRuntimeContext();

        ScopedCareerRuntimeContext scopedContext(context);

        setGameDifficulty(GameDifficulty::Realistic);

        expect(
            currentCareerRuntimeContext().difficulty ==
                GameDifficulty::Realistic,
            "El contexto debe transmitir dificultad realista."
        );

        setGameDifficulty(GameDifficulty::Accessible);

        expect(
            currentCareerRuntimeContext().difficulty ==
                GameDifficulty::Accessible,
            "El contexto debe permitir cambiar de dificultad."
        );
    }

    expect(
        currentCareerRuntimeContext().difficulty ==
            previousDifficulty,
        "Al cerrar el contexto debe restaurarse la dificultad anterior."
    );
    settings.volume = 70;
    expect(game_settings::nextVolume(settings.volume) == 75,
           "El volumen debe ciclar al siguiente escalon previsto.");
    game_settings::cycleDifficulty(settings);
    expect(settings.difficulty == GameDifficulty::Challenging,
           "La dificultad debe avanzar al siguiente nivel.");
    game_settings::cycleSimulationSpeed(settings);
    expect(settings.simulationSpeed == SimulationSpeed::Rapid,
           "La velocidad de simulacion debe avanzar al siguiente ritmo previsto.");
    game_settings::cycleSimulationMode(settings);
    expect(settings.simulationMode == SimulationMode::Fast,
           "El modo de simulacion debe alternar entre detallado y rapido.");
    expect(game_settings::settingsSummary(settings).find("Velocidad") != string::npos,
           "El resumen de configuracion debe incluir la velocidad de simulacion.");

    Career career;
    career.boardConfidence = 52;
    career.managerReputation = 50;
    career.allTeams.push_back(makeTeam("Proyecto Ligero", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 600000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Proyecto Ligero");
    expect(career.myTeam != nullptr, "La prueba de settings necesita club usuario.");

    const long long baseBudget = career.myTeam->budget;
    settings.difficulty = GameDifficulty::Accessible;
    game_settings::applyNewCareerDifficulty(career, settings);

    expect(career.myTeam->budget > baseBudget,
           "La dificultad accesible debe dar algo mas de aire economico al arranque.");
    expect(career.boardConfidence > 52,
           "La dificultad accesible debe mejorar el respaldo inicial de la directiva.");
}

void testGameSettingsPersistenceAndFrontendScope() {
    const string settingsDir = processScopedTestPath("saves/test_settings_runtime");
    const string settingsPath = settingsDir + "/game_settings.cfg";
    std::remove(settingsPath.c_str());

    GameSettings original;
    original.volume = 25;
    original.difficulty = GameDifficulty::Challenging;
    original.simulationSpeed = SimulationSpeed::Relaxed;
    original.simulationMode = SimulationMode::Fast;
    original.language = UiLanguage::English;
    original.textSpeed = TextSpeed::Rapid;
    original.visualProfile = VisualProfile::HighContrast;
    original.menuMusicMode = MenuMusicMode::FrontendPages;
    original.menuAudioFade = false;
    original.menuThemeId = "el-crack";

    expect(game_settings::saveToDisk(original, settingsPath),
           "La configuracion del frontend debe persistirse en disco.");
    expect(pathExists(settingsPath),
           "Guardar configuracion debe crear tambien carpetas intermedias si hacen falta.");

    GameSettings loaded;
    loaded.volume = 100;
    loaded.difficulty = GameDifficulty::Accessible;
    loaded.simulationSpeed = SimulationSpeed::Rapid;
    loaded.simulationMode = SimulationMode::Detailed;
    loaded.language = UiLanguage::Spanish;
    loaded.textSpeed = TextSpeed::Relaxed;
    loaded.visualProfile = VisualProfile::Broadcast;
    loaded.menuMusicMode = MenuMusicMode::Off;
    loaded.menuAudioFade = true;
    loaded.menuThemeId = "otro";

    expect(game_settings::loadFromDisk(loaded, settingsPath),
           "La configuracion persistida debe volver a cargarse.");
    expect(loaded.volume == 25, "El volumen debe sobrevivir entre sesiones.");
    expect(loaded.difficulty == GameDifficulty::Challenging, "La dificultad persistida debe restaurarse.");
    expect(loaded.simulationSpeed == SimulationSpeed::Relaxed, "La velocidad persistida debe restaurarse.");
    expect(loaded.simulationMode == SimulationMode::Fast, "El modo de simulacion persistido debe restaurarse.");
    expect(loaded.language == UiLanguage::English, "El idioma persistido debe restaurarse.");
    expect(loaded.textSpeed == TextSpeed::Rapid, "La velocidad de texto persistida debe restaurarse.");
    expect(loaded.visualProfile == VisualProfile::HighContrast, "El perfil visual persistido debe restaurarse.");
    expect(loaded.menuMusicMode == MenuMusicMode::FrontendPages, "El alcance de musica persistido debe restaurarse.");
    expect(!loaded.menuAudioFade, "La preferencia de fade de audio debe sobrevivir entre sesiones.");
    expect(game_settings::shouldPlayMenuMusic(loaded, false, true),
           "El modo de musica extendido debe habilitar audio en otras pantallas del frontend.");
    expect(!game_settings::shouldPlayMenuMusic(loaded, false, false),
           "El audio del menu no debe salir del frontend.");
    expect(game_settings::uiPulseDelayMs(loaded) > game_settings::pageTransitionDelayMs(loaded),
           "El pulso general debe ser mas lento que la transicion de pagina.");

    std::remove(settingsPath.c_str());
}

void testLegacyDivisionIdentifiersCanonicalizeOnLoad() {
    Career original;
    original.currentSeason = 3;
    original.currentWeek = 11;
    original.managerName = "Moises";
    original.boardConfidence = 61;
    original.allTeams.push_back(makeTeam("Audax Italiano", "primera division", 71, 3, 3, "Balanced", "Equilibrado", 700000));
    original.allTeams.push_back(makeTeam("Rival Clasico", "primera division", 68, 2, 2, "Defensive", "Bloque bajo", 620000));
    original.setActiveDivision("primera division");
    original.myTeam = original.findTeamByName("Audax Italiano");
    expect(original.myTeam != nullptr, "La prueba de migracion de divisiones necesita club controlado.");

    ostringstream encoded;
    expect(save_serialization::serializeCareer(encoded, original),
           "La carrera base debe serializarse antes de simular un save legacy.");

    string legacySave = replaceAllCopy(encoded.str(), "primera division", "Primera Division");
    istringstream input(legacySave);
    Career loaded;
    loaded.saveFile = "saves/legacy_division_test.txt";
    expect(save_serialization::deserializeCareer(input, loaded),
           "El cargador debe aceptar identificadores legacy de division.");
    expect(loaded.activeDivision == "primera division",
           "La division activa debe migrarse al ID canonico.");
    expect(!loaded.divisions.empty() && loaded.divisions.front().id == "primera division",
           "La lista de divisiones cargadas debe reconstruirse con IDs canonicos.");
    expect(std::all_of(loaded.allTeams.begin(), loaded.allTeams.end(), [](const Team& team) {
               return team.division == "primera division";
           }),
           "Los equipos del save legacy deben quedar normalizados al ID canonico.");
    expect(loaded.myTeam != nullptr && loaded.myTeam->division == "primera division",
           "El club usuario debe mantener la division canonica tras la migracion.");

    // Regression: a valid unemployed career must survive serialization.
    Career unemployed = original;
    unemployed.myTeam = unemployed.findTeamByName("Audax Italiano");
    expect(unemployed.myTeam != nullptr,
           "La prueba de desempleo requiere un club inicial.");

    unemployed.syncActiveHumanManager();
    unemployed.myTeam = nullptr;
    unemployed.syncActiveHumanManager();

    if (unemployed.schedule.empty()) {
        unemployed.schedule.resize(1);
    }

    expect(!unemployed.humanManagers.empty() &&
               unemployed.humanManagers.front().teamName.empty(),
           "El perfil desempleado debe conservar el club vacio.");

    ostringstream unemployedEncoded;
    expect(save_serialization::serializeCareer(unemployedEncoded, unemployed),
           "La carrera desempleada debe poder serializarse.");

    istringstream unemployedInput(unemployedEncoded.str());
    Career unemployedLoaded;
    expect(save_serialization::deserializeCareer(unemployedInput, unemployedLoaded),
           "Una carrera valida sin club debe poder cargarse.");

    expect(unemployedLoaded.myTeam == nullptr,
           "Cargar una carrera desempleada no debe asignar un club.");

    expect(!unemployedLoaded.humanManagers.empty() &&
               unemployedLoaded.activeHumanManagerIndex >= 0 &&
               unemployedLoaded.activeHumanManagerIndex <
                   static_cast<int>(unemployedLoaded.humanManagers.size()) &&
               unemployedLoaded.humanManagers[
                   static_cast<size_t>(unemployedLoaded.activeHumanManagerIndex)
               ].teamName.empty(),
           "La carga debe conservar el perfil del entrenador sin club.");

    expect(unemployedLoaded.managerName == unemployed.managerName &&
               unemployedLoaded.managerReputation == unemployed.managerReputation,
           "La carga debe conservar la identidad y reputacion del entrenador.");

    expect(unemployedLoaded.currentSeason == unemployed.currentSeason &&
               unemployedLoaded.currentWeek == unemployed.currentWeek,
           "La carga sin club debe conservar temporada y semana.");
}

void testUnemployedCareerDiskRoundTrip() {
    // Regression: saving a career without a club must preserve
    // the unemployed manager and the career calendar on disk.
    const string savePath = processScopedTestPath(
        "build-ci/footballito_unemployed_roundtrip_test.txt"
    );
    const string resolvedPath = resolveProjectPath(savePath);

    expect(
        !pathExists(resolvedPath) &&
        !pathExists(resolvedPath + ".bak") &&
        !pathExists(resolvedPath + ".tmp"),
        "La ruta exclusiva de la prueba debe estar libre."
    );

    // Only files belonging to this test can be deleted.
    struct OwnedTestSaveCleanup {
        string path;

        ~OwnedTestSaveCleanup() {
            std::remove(path.c_str());
            std::remove((path + ".bak").c_str());
            std::remove((path + ".tmp").c_str());
        }
    } cleanup{resolvedPath};

    Career unemployed;
    unemployed.currentSeason = 4;
    unemployed.currentWeek = 3;
    unemployed.currentDate =
        footballito_calendar::Date{2026, 1, 19};
    unemployed.currentDay = 1;
    unemployed.managerName = "DT Laboral Ficticio";
    unemployed.managerReputation = 73;

    unemployed.allTeams.push_back(
        makeTeam(
            "Club Laboral Norte",
            "primera division",
            68, 3, 3,
            "Balanced", "Equilibrado"
        )
    );

    unemployed.allTeams.push_back(
        makeTeam(
            "Club Laboral Sur",
            "primera division",
            65, 3, 3,
            "Balanced", "Equilibrado"
        )
    );

    unemployed.setActiveDivision("primera division");
    unemployed.myTeam =
        unemployed.findTeamByName("Club Laboral Norte");

    expect(
        unemployed.myTeam != nullptr,
        "La prueba necesita un club ficticio inicial."
    );

    unemployed.syncActiveHumanManager();

    unemployed.schedule.assign(
        8,
        vector<pair<int, int>>{{0, 1}}
    );

    unemployed.myTeam = nullptr;
    unemployed.syncActiveHumanManager();
    unemployed.saveFile = savePath;

    expect(
        unemployed.activeHumanManagerIndex >= 0 &&
        unemployed.activeHumanManagerIndex <
            static_cast<int>(unemployed.humanManagers.size()) &&
        unemployed.humanManagers[
            static_cast<size_t>(
                unemployed.activeHumanManagerIndex
            )
        ].teamName.empty(),
        "El entrenador debe estar desempleado antes del guardado."
    );

    expect(
        unemployed.saveCareer(),
        "Debe guardarse una carrera ficticia sin club."
    );

    Career loaded;
    loaded.saveFile = savePath;

    expect(
        loaded.loadCareer(),
        "Debe cargarse una carrera desempleada desde disco."
    );

    expect(
        loaded.myTeam == nullptr,
        "La carga no debe contratar automaticamente al entrenador."
    );

    expect(
        loaded.activeHumanManagerIndex >= 0 &&
        loaded.activeHumanManagerIndex <
            static_cast<int>(loaded.humanManagers.size()) &&
        loaded.humanManagers[
            static_cast<size_t>(
                loaded.activeHumanManagerIndex
            )
        ].teamName.empty(),
        "La carga debe conservar el perfil sin club."
    );

    expect(
        loaded.managerName == unemployed.managerName &&
        loaded.managerReputation == unemployed.managerReputation,
        "La carga debe preservar identidad y reputacion."
    );

    expect(
        loaded.currentSeason == unemployed.currentSeason &&
        loaded.currentWeek == unemployed.currentWeek &&
        loaded.currentDay == unemployed.currentDay &&
        loaded.currentDate.year == unemployed.currentDate.year &&
        loaded.currentDate.month == unemployed.currentDate.month &&
        loaded.currentDate.day == unemployed.currentDate.day,
        "La carga debe conservar el calendario completo."
    );

    expect(
        loaded.getActiveTeamCount() > 0 &&
        !loaded.schedule.empty(),
        "La carrera cargada debe conservar una liga activa."
    );
}

void testManagerHubDigestCombinesStaffAndAgenda() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 7;
    career.boardConfidence = 33;
    career.boardMonthlyObjective = "Entrar a puestos altos";
    career.boardMonthlyTarget = 3;
    career.boardMonthlyProgress = 1;
    career.allTeams.push_back(makeTeam("Hub FC", "primera division", 69, 4, 4, "Pressing", "Contra-presion", 180000));
    career.allTeams.push_back(makeTeam("Radar Sur", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 640000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Hub FC");
    expect(career.myTeam != nullptr, "La prueba del hub necesita club usuario.");

    career.myTeam->morale = 44;
    career.myTeam->debt = 420000;
    career.myTeam->players[0].contractWeeks = 8;
    career.myTeam->players[0].fitness = 53;
    career.myTeam->players[0].fatigueLoad = 76;
    career.myTeam->players[1].happiness = 39;
    career.scoutingShortlist.push_back("Radar Sur|" + career.findTeamByName("Radar Sur")->players[0].name);
    career.addInboxItem("La directiva pide reaccion inmediata.", "Directiva");

    const auto priority = inbox_service::buildPriorityInboxLines(career, 6);
    const auto actionable = inbox_service::buildActionableInbox(career, 6);
    const string digest = inbox_service::buildManagerHubDigest(career, 6);

    expect(!priority.empty(), "El hub del manager debe producir lineas priorizadas.");
    expect(!actionable.empty() && !actionable.front().destination.empty() && !actionable.front().command.empty(),
           "El hub debe producir entradas accionables con destino y comando.");
    expect(joinLines(priority).find("->") != string::npos,
           "Las lineas priorizadas deben mostrar hacia donde actuar.");
    expect(joinLines(priority).find("Staff |") != string::npos,
           "El hub debe mezclar alertas del staff.");
    expect(joinLines(priority).find("Agenda |") != string::npos,
           "El hub debe mezclar acciones del manager.");
    expect(digest.find("Centro del manager") != string::npos && digest.find("Staff |") != string::npos,
           "El digest del hub debe quedar legible para GUI e inbox.");
}

void testManagerAdviceHighlightsUrgentActions() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 6;
    career.boardConfidence = 34;
    career.boardMonthlyObjective = "Sumar al menos 6 puntos en 4 semanas";
    career.boardMonthlyTarget = 6;
    career.boardMonthlyProgress = 2;
    career.allTeams.push_back(makeTeam("Plan FC", "primera division", 68, 4, 4, "Pressing", "Contra-presion", 120000));
    career.allTeams.push_back(makeTeam("Rival Sur", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 620000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Plan FC");
    expect(career.myTeam != nullptr, "La prueba de recomendaciones necesita club usuario.");

    career.myTeam->debt = 500000;
    career.myTeam->morale = 42;
    career.myTeam->players[0].contractWeeks = 8;
    career.myTeam->players[1].contractWeeks = 10;
    career.myTeam->players[0].fitness = 54;
    career.myTeam->players[0].fatigueLoad = 74;
    career.myTeam->players[1].happiness = 36;
    career.activePromises.push_back({career.myTeam->players[0].name, "Minutos", "Titular", 4, 8, 1, false, false});

    const auto advice = manager_advice::buildManagerActionLines(career, 6);
    const string dump = joinLines(advice);
    expect(dump.find("Renovar") != string::npos,
           "Las recomendaciones deben detectar contratos cortos.");
    expect(dump.find("vestuario") != string::npos || dump.find("Vestuario") != string::npos,
           "Las recomendaciones deben detectar gestion emocional urgente.");
    expect(dump.find("Directiva") != string::npos,
           "Las recomendaciones deben detectar presion de directiva.");
}

void testSuggestedBoardObjectiveReasonMatchesSituation() {
    expect(boardObjectiveTypeFromText("Sumar al menos 6 puntos en 4 semanas") ==
               BoardObjectiveType::Points,
           "Clasificador central: objetivo de puntos.");

    expect(boardObjectiveTypeFromText("Dar 2 titularidades a sub-20") ==
               BoardObjectiveType::YouthStarts,
           "Clasificador central: objetivo juvenil.");

    expect(boardObjectiveTypeFromText("Mejorar la posicion liguera") ==
               BoardObjectiveType::Position,
           "Clasificador central: objetivo de posicion.");

    expect(boardObjectiveTypeFromText("Mantener presupuesto por sobre $200000") ==
               BoardObjectiveType::Budget,
           "Clasificador central: objetivo de presupuesto.");

    expect(boardObjectiveTypeFromText("Rotar jugadores y cuidar cargas en 4 semanas") ==
               BoardObjectiveType::Recovery,
           "Clasificador central: objetivo de recuperacion.");

    expect(boardObjectiveTypeFromText("Salir de la zona de riesgo de descenso en 4 semanas") ==
               BoardObjectiveType::RelegationRisk,
           "Clasificador central: objetivo nuevo de descenso.");

    expect(boardObjectiveTypeFromText("No descender en las proximas 4 semanas") ==
               BoardObjectiveType::RelegationRisk,
           "Clasificador central: compatibilidad con descenso antiguo.");

    expect(boardObjectiveTypeFromText("Entrar al top 3") ==
               BoardObjectiveType::Position,
           "Clasificador central: objetivo personalizado de clasificacion.");

    expect(boardObjectiveTypeFromText("Objetivo desconocido") ==
               BoardObjectiveType::Unknown,
           "Clasificador central: objetivo no reconocido.");

    expect(boardObjectiveUnderPressure(BoardObjectiveType::Position, 15, 12) &&
               !boardObjectiveUnderPressure(BoardObjectiveType::Position, 10, 12),
           "La presion de clasificacion debe interpretar correctamente las posiciones.");

    expect(boardObjectiveUnderPressure(BoardObjectiveType::Points, 4, 6) &&
               !boardObjectiveUnderPressure(BoardObjectiveType::Points, 6, 6),
           "La presion de puntos debe interpretar correctamente el progreso.");

    Career career;
    career.currentSeason = 1;
    career.currentWeek = 2;
    career.allTeams.push_back(makeTeam("Prueba FC", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 50000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Prueba FC");
    expect(career.myTeam != nullptr, "La prueba del objetivo sugerido necesita club usuario.");

    career.myTeam->sponsorWeekly = 20000;
    career.myTeam->budget = 45000;
    career.myTeam->debt = 0;
    const string objective = manager_advice::buildSuggestedBoardObjective(career);
    const string reason = manager_advice::buildSuggestedBoardObjectiveReason(career);

    expect(objective.find("presupuesto") != string::npos,
           "El objetivo sugerido debe priorizar presupuesto cuando el club es de caja ajustada.");
    expect(reason.find("finanzas") != string::npos || reason.find("deuda") != string::npos,
           "La razon debe mencionar finanzas o deuda en escenarios de presupuesto ajustado.");

    // Adopcion real de una recomendacion financiera.
    career.schedule.resize(12);

    expect(manager_advice::adoptSuggestedBoardObjective(career),
           "La directiva debe permitir adoptar el objetivo financiero.");

    expect(career.boardMonthlyObjective == objective,
           "La adopcion debe conservar el objetivo recomendado.");

    expect(career.boardMonthlyTarget == 100000 &&
               career.boardMonthlyProgress == 45000,
           "La adopcion financiera debe calcular meta y progreso.");

    expect(career.boardMonthlyDeadlineWeek == 6,
           "La adopcion debe establecer un plazo de cuatro semanas.");

    // Restaurar el escenario antes de evaluar las lesiones.
    career.boardMonthlyObjective.clear();
    career.boardMonthlyTarget = 0;
    career.boardMonthlyProgress = 0;
    career.boardMonthlyDeadlineWeek = 0;
    career.myTeam->budget = 300000;
    career.myTeam->debt = 0;
    career.myTeam->players[0].injured = true;
    career.myTeam->players[1].injured = true;
    career.myTeam->players[2].injured = true;
    const string injuryObjective = manager_advice::buildSuggestedBoardObjective(career);
    const string injuryReason = manager_advice::buildSuggestedBoardObjectiveReason(career);
    expect(injuryObjective.find("Rotar") != string::npos || injuryObjective.find("cuidar") != string::npos,
           "El objetivo sugerido debe recomendar rotacion cuando hay varias lesiones.");
    expect(injuryReason.find("lesionados") != string::npos,
           "La razon debe mencionar lesionados cuando hay un riesgo de bajas.");
    // Adopcion real de una recomendacion de recuperacion.
    expect(manager_advice::adoptSuggestedBoardObjective(career),
           "La directiva debe permitir adoptar el objetivo de recuperacion.");

    expect(career.boardMonthlyObjective == injuryObjective,
           "La adopcion debe conservar la recomendacion por lesiones.");

    expect(boardObjectiveTypeFromText(career.boardMonthlyObjective) ==
               BoardObjectiveType::Recovery,
           "La adopcion debe identificar el objetivo de recuperacion.");

    expect(career.boardMonthlyTarget == 1 &&
               career.boardMonthlyProgress == 0 &&
               career.boardMonthlyDeadlineWeek == 6,
           "La recuperacion debe requerir una accion en cuatro semanas.");

    // Sin club controlado, el servicio no debe alterar los objetivos.
    Career withoutTeam;
    withoutTeam.boardMonthlyObjective = "Objetivo anterior";
    withoutTeam.boardMonthlyTarget = 7;

    expect(!manager_advice::adoptSuggestedBoardObjective(withoutTeam) &&
               withoutTeam.boardMonthlyObjective == "Objetivo anterior" &&
               withoutTeam.boardMonthlyTarget == 7,
           "No se debe adoptar un objetivo cuando falta el equipo.");
    // Prueba de riesgo de descenso mensual.
    Career relegationCareer;
    relegationCareer.currentSeason = 1;
    relegationCareer.currentWeek = 3;
    relegationCareer.schedule.resize(12);

    relegationCareer.allTeams.push_back(
        makeTeam("Riesgo FC", "primera division", 68, 3, 3,
                 "Balanced", "Equilibrado", 900000));

    for (int i = 1; i <= 7; ++i) {
        relegationCareer.allTeams.push_back(
            makeTeam("Rival Riesgo " + to_string(i),
                     "primera division", 60 + i, 3, 3,
                     "Balanced", "Equilibrado", 900000));
        relegationCareer.allTeams.back().points = i * 3;
    }

    relegationCareer.setActiveDivision("primera division");
    relegationCareer.myTeam =
        relegationCareer.findTeamByName("Riesgo FC");

    expect(relegationCareer.myTeam != nullptr,
           "La prueba de descenso necesita un club controlado.");
    expect(relegationCareer.currentCompetitiveFieldSize() == 8,
           "La prueba de descenso necesita ocho equipos en la clasificacion.");

    const int safeLimit =
        max(1, relegationCareer.currentCompetitiveFieldSize() * 3 / 4);

    auto verifyRelegationObjective =
        [&](const string& objective, int points, bool expectedSuccess) {
            relegationCareer.myTeam->points = points;

            const int rank = relegationCareer.currentCompetitiveRank();
            expect(rank == (points == 99 ? 1 : 8),
                   "La prueba de descenso debe utilizar la posicion real.");

            relegationCareer.boardMonthlyObjective = objective;
            relegationCareer.boardMonthlyObjectiveType = BoardObjectiveType::Unknown;
            relegationCareer.boardMonthlyTarget = safeLimit;
            relegationCareer.boardMonthlyProgress = 0;
            relegationCareer.boardMonthlyDeadlineWeek =
                relegationCareer.currentWeek;
            relegationCareer.boardConfidence = 50;

            relegationCareer.updateDynamicObjectiveStatus();

            expect(relegationCareer.boardConfidence ==
                       (expectedSuccess ? 54 : 46),
                   "La directiva debe evaluar correctamente el riesgo de descenso. " +
                    string("Objetivo: ") + objective +
                    "; puntos: " + to_string(points) +
                    "; posicion previa: " + to_string(rank) +
                    "; confianza real: " +
                        to_string(relegationCareer.boardConfidence) +
                    "; confianza esperada: " +
                        to_string(expectedSuccess ? 54 : 46));
        };

    verifyRelegationObjective(
        "Salir de la zona de riesgo de descenso en 4 semanas", 99, true);
    verifyRelegationObjective(
        "Salir de la zona de riesgo de descenso en 4 semanas", 0, false);

    verifyRelegationObjective(
        "No descender en las proximas 4 semanas", 99, true);
    verifyRelegationObjective(
        "No descender en las proximas 4 semanas", 0, false);
}

void testCareerStorylinesAddChileanFixtureContext() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 6;
    career.allTeams.push_back(makeTeam("Historia Local", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 720000));
    career.allTeams.push_back(makeTeam("Historia Rival", "primera division", 68, 4, 4, "Pressing", "Presion alta", 680000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Historia Local");
    Team* rival = career.findTeamByName("Historia Rival");
    expect(career.myTeam != nullptr && rival != nullptr,
           "La narrativa semanal necesita club controlado y rival.");

    career.myTeam->primaryRival = rival->name;
    career.myTeam->youthRegion = "Metropolitana";
    rival->youthRegion = "Sur";
    career.myTeam->points = 12;
    rival->points = 14;
    career.schedule = {{}, {}, {}, {}, {}, {{1, 0}}};

    const auto storylines = manager_advice::buildCareerStorylines(career, 8);
    const string dump = joinLines(storylines);
    expect(dump.find("Semana de clasico") != string::npos,
           "La narrativa debe elevar partidos de rivalidad como semana de clasico.");
    expect(dump.find("Semana de viaje") != string::npos,
           "La narrativa debe detectar visitas fuera de la zona del club.");
    expect(dump.find("Partido bisagra") != string::npos,
           "La narrativa debe marcar duelos cercanos por puntos en la tabla.");
}

void testTransferBriefingBuildsActionableMarketView() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 4;
    career.managerReputation = 72;
    career.scoutingShortlist.push_back("Mercado Norte|Objetivo Creativo");

    career.allTeams.push_back(makeTeam("Mercado Local", "primera division", 66, 3, 3, "Balanced", "Equilibrado", 950000));
    career.allTeams.push_back(makeTeam("Mercado Norte", "primera division", 72, 3, 3, "Balanced", "Equilibrado", 820000));
    career.allTeams.push_back(makeTeam("Mercado Sur", "primera division", 70, 2, 2, "Defensive", "Bloque bajo", 760000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Mercado Local");
    expect(career.myTeam != nullptr, "La prueba de briefing de mercado necesita club usuario.");

    Team* seller = career.findTeamByName("Mercado Norte");
    expect(seller != nullptr, "La prueba de briefing de mercado necesita club vendedor.");
    seller->players.clear();

    Player target = makePlayer("Objetivo Creativo", "MED", 76, 84, 22, 74, 76);
    target.value = 420000;
    target.releaseClause = 760000;
    target.wage = 18000;
    target.contractWeeks = 16;
    target.currentForm = 72;
    seller->addPlayer(target);

    Player loanTarget = makePlayer("Proyecto Cedido", "MED", 71, 83, 20, 75, 77);
    loanTarget.value = 360000;
    loanTarget.releaseClause = 700000;
    loanTarget.wage = 11000;
    loanTarget.contractWeeks = 92;
    seller->addPlayer(loanTarget);

    const auto options = transfer_briefing::buildTransferOptions(career, "MED", true, 5);
    expect(!options.empty(), "El briefing de mercado debe devolver objetivos.");
    expect(!options.front().competitionLabel.empty() &&
               !options.front().actionLabel.empty() &&
               !options.front().packageLabel.empty(),
           "Cada objetivo debe bajar el mercado a competencia, accion y paquete.");

    const auto pulse = transfer_briefing::buildMarketPulseLines(career, 4);
    expect(!pulse.empty(), "El mercado debe devolver una lectura resumida para la semana.");

    const auto opportunities = transfer_briefing::buildTransferOpportunityLines(career, "MED", 2);
    expect(!opportunities.empty() && opportunities.front().find("Entrada") != string::npos,
           "Las oportunidades resumidas deben incluir el paquete economico recomendado.");
}

void testScoutingBriefingMasksUncertainAttributes() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 4;
    career.allTeams.push_back(makeTeam("Radar Bajo", "primera division", 66, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Cantera Oculta", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Radar Bajo");
    expect(career.myTeam != nullptr, "La prueba de scouting incierto necesita club usuario.");
    career.myTeam->scoutingChief = 18;

    Team* seller = career.findTeamByName("Cantera Oculta");
    expect(seller != nullptr, "La prueba de scouting incierto necesita club vendedor.");
    seller->players.clear();
    Player target = makePlayer("Volante Tapado", "MED", 77, 88, 24, 74, 76);
    target.contractWeeks = 60;
    target.value = 520000;
    target.wage = 16000;
    seller->addPlayer(target);

    auto lowOptions = transfer_briefing::buildTransferOptions(career, "MED", true, 3);
    auto lowIt = find_if(lowOptions.begin(), lowOptions.end(), [](const transfer_briefing::TransferOptionBrief& option) {
        return option.playerName == "Volante Tapado";
    });
    expect(lowIt != lowOptions.end(), "El briefing debe listar al objetivo con scouting bajo.");
    expect(lowIt->skillLabel.find("-") != string::npos && lowIt->potentialLabel.find("-") != string::npos,
           "Con baja confianza el scouting debe mostrar rangos, no valores exactos.");

    career.myTeam->scoutingChief = 92;
    career.scoutingShortlist.push_back("Cantera Oculta|Volante Tapado");
    career.scoutingAssignments.push_back({"Cantera Oculta", "MED", "Urgente", 4, 95});
    auto highOptions = transfer_briefing::buildTransferOptions(career, "MED", true, 3);
    auto highIt = find_if(highOptions.begin(), highOptions.end(), [](const transfer_briefing::TransferOptionBrief& option) {
        return option.playerName == "Volante Tapado";
    });
    expect(highIt != highOptions.end(), "El briefing debe mantener al objetivo tras subir la cobertura.");
    expect(highIt->skillLabel == "77" && highIt->potentialLabel == "88",
           "Con alta confianza el scouting debe desbloquear valores exactos.");
}

void testTransferWindowBlocksImmediateDeals() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 8;
    career.managerReputation = 72;

    career.allTeams.push_back(makeTeam("Ventana Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 950000));
    career.allTeams.push_back(makeTeam("Ventana Norte", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 850000));
    career.setActiveDivision("primera division");
    career.schedule.assign(20, vector<pair<int, int>>{{0, 1}});
    career.myTeam = career.findTeamByName("Ventana Local");
    expect(career.myTeam != nullptr, "La prueba de ventana necesita club usuario.");

    expect(!transfer_market::isTransferWindowOpen(career),
           "La semana 8 debe quedar fuera de la ventana inicial y media.");
    const string label = transfer_market::transferWindowLabel(career);
    expect(label.find("Mercado cerrado") != string::npos,
           "La etiqueta de mercado debe declarar cierre de ventana.");

    ServiceResult buyResult =
        buyTransferTargetService(career, "Ventana Norte", "Ventana Norte_P1", NegotiationProfile::Balanced);
    expect(!buyResult.ok, "El servicio debe bloquear fichajes inmediatos fuera de ventana.");
    expect(joinLines(buyResult.messages).find("Mercado cerrado") != string::npos,
           "El bloqueo debe explicar que el mercado esta cerrado.");

    career.currentWeek = 10;
    expect(transfer_market::isTransferWindowOpen(career),
           "La semana media debe abrir una segunda ventana de mercado.");
}

void testTransferServicesMoveBoughtAndLoanedPlayers() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 1;
    career.managerReputation = 95;

    career.allTeams.push_back(makeTeam("Mercado Local", "primera division", 72, 3, 3, "Balanced", "Equilibrado", 8000000));
    career.allTeams.push_back(makeTeam("Mercado Vendedor", "primera b", 68, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("Mercado Destino", "primera b", 64, 2, 3, "Balanced", "Equilibrado", 800000));
    career.allTeams[0].sponsorWeekly = 140000;
    career.allTeams[0].fanBase = 80;
    career.allTeams[0].trainingFacilityLevel = 5;
    career.allTeams[0].youthFacilityLevel = 5;
    career.allTeams[0].assistantCoach = 84;
    career.allTeams[0].performanceAnalyst = 84;
    career.allTeams[1].fanBase = 12;
    career.allTeams[1].trainingFacilityLevel = 1;
    career.allTeams[1].youthFacilityLevel = 1;
    career.allTeams[1].sponsorWeekly = 35000;
    career.allTeams[1].players[0].wantsToLeave = true;
    career.allTeams[1].players[0].ambition = 35;
    career.allTeams[1].players[0].professionalism = 80;
    career.allTeams[1].players[0].adaptation = 80;
    ensureTeamIdentity(career.allTeams[0]);
    ensureTeamIdentity(career.allTeams[1]);
    career.allTeams[1].addPlayer(makePlayer("Mercado Vendedor_Extra1", "MED", 66, 74, 22, 74, 76));
    career.allTeams[1].addPlayer(makePlayer("Mercado Vendedor_Extra2", "DEL", 65, 73, 23, 72, 75));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Mercado Local");
    expect(career.myTeam != nullptr, "La prueba de mercado necesita club usuario.");

    auto hasPlayer = [](const Team* team, const string& playerName) {
        return team && any_of(team->players.begin(), team->players.end(), [&](const Player& player) {
            return player.name == playerName;
        });
    };

    Team* seller = career.findTeamByName("Mercado Vendedor");
    Team* receiver = career.findTeamByName("Mercado Destino");
    expect(seller != nullptr && receiver != nullptr, "La prueba de mercado necesita clubes destino.");

    ServiceResult buyResult =
        buyTransferTargetService(career,
                                 "Mercado Vendedor",
                                 "Mercado Vendedor_P1",
                                 NegotiationProfile::Safe,
                                 NegotiationPromise::Starter);
    expect(buyResult.ok,
           string("El servicio debe permitir comprar jugadores en ventana abierta. ") + joinLines(buyResult.messages));
    expect(hasPlayer(career.myTeam, "Mercado Vendedor_P1"), "El jugador comprado debe entrar al plantel usuario.");
    expect(!hasPlayer(seller, "Mercado Vendedor_P1"), "El jugador comprado debe salir del club vendedor.");

    const string loanee = "Mercado Vendedor_P2";
    seller->players.front().wage = 42000;
    seller->preferredXI = {loanee};
    seller->captain = loanee;
    career.scoutingShortlist = {seller->name + "|" + loanee};
    const long long funds = seller->budget + career.myTeam->budget;
    const long long payroll = finance_system::calculateWeeklyPayroll(*career.myTeam);
    ServiceResult loanInResult = loanInPlayerService(career, "Mercado Vendedor", "Mercado Vendedor_P2", 26);
    expect(loanInResult.ok, "El servicio debe permitir pedir un jugador cedido en ventana abierta.");
    expect(hasPlayer(career.myTeam, "Mercado Vendedor_P2"), "El jugador cedido debe entrar al plantel usuario.");
    auto loanedIn = find_if(career.myTeam->players.begin(), career.myTeam->players.end(), [](const Player& player) {
        return player.name == "Mercado Vendedor_P2";
    });
    expect(loanedIn != career.myTeam->players.end() && loanedIn->onLoan && loanedIn->parentClub == "Mercado Vendedor",
           "El prestamo entrante debe conservar club propietario y estado de cesion.");

    expect(loanedIn->wageBeforeLoan == 42000 && loanedIn->wage != 42000 &&
               finance_system::calculateWeeklyPayroll(*career.myTeam) > payroll &&
               seller->budget + career.myTeam->budget == funds &&
               seller->preferredXI.empty() && seller->captain.empty() && career.scoutingShortlist.empty(),
           "La cesion debe mover el cargo, aplicar el sueldo parcial y limpiar el once y el seguimiento.");
    expect(!sellPlayerService(career, loanee).ok, "Un jugador a prestamo no se puede vender.");

    const long long beforeLoan = career.myTeam->budget;
    receiver->budget = 1;
    expect(!loanOutPlayerService(career, "Mercado Local_P3", receiver->name, 20).ok &&
               career.myTeam->budget == beforeLoan && receiver->budget == 1 &&
               hasPlayer(career.myTeam, "Mercado Local_P3") && !hasPlayer(receiver, "Mercado Local_P3"),
           "Una cesion impagable debe dejar intactas ambas plantillas y presupuestos.");
    receiver->budget = 800000;
    ServiceResult loanOutResult = loanOutPlayerService(career, "Mercado Local_P3", "Mercado Destino", 20);
    expect(loanOutResult.ok, "El servicio debe permitir ceder jugadores propios en ventana abierta.");
    expect(!hasPlayer(career.myTeam, "Mercado Local_P3"), "El jugador cedido debe salir temporalmente del plantel usuario.");
    expect(hasPlayer(receiver, "Mercado Local_P3"), "El jugador cedido debe llegar al club destino.");
    expect(beforeLoan < career.myTeam->budget && beforeLoan + 800000 == career.myTeam->budget + receiver->budget,
           "El ingreso del cedente debe coincidir con el pago del receptor.");

    stringstream save;
    Career restored;
    expect(save_serialization::serializeCareer(save, career) &&
               save_serialization::deserializeCareer(save, restored) && restored.myTeam,
           "Debe poder recuperarse una carrera con cesiones activas.");
    restored.myTeam->preferredBench = {loanee};
    restored.myTeam->cornerTaker = loanee;
    auto& temporary = restored.myTeam->players.back();
    expect(temporary.name == loanee, "El ultimo fichaje debe ser el cedido.");
    temporary.contractWeeks = 1;
    CareerService(restored).processContractUpdates();
    expect(hasPlayer(restored.myTeam, loanee) && restored.myTeam->players.back().contractWeeks == 1 &&
               restored.myTeam->players.back().wageBeforeLoan == 42000,
           "El receptor no puede renovar ni liberar al jugador que pertenece a otro club.");
    for (int week = 0; week < 20; ++week) transfer_market::processLoanReturns(restored);
    expect(hasPlayer(restored.myTeam, "Mercado Local_P3") && hasPlayer(restored.myTeam, loanee),
           "Solo debe regresar el cedido cuyo prestamo ya termino.");
    for (int week = 20; week < 26; ++week) transfer_market::processLoanReturns(restored);
    const Team* parent = restored.findTeamByName("Mercado Vendedor");
    expect(parent && !parent->players.empty() && parent->players.back().name == loanee &&
               parent->players.back().wage == 42000 && parent->players.back().wageBeforeLoan == -1 &&
               !parent->players.back().onLoan && !hasPlayer(restored.myTeam, loanee) &&
               restored.myTeam->preferredBench.empty() && restored.myTeam->cornerTaker.empty(),
           "El regreso debe restaurar el contrato original y limpiar las selecciones del receptor.");
}

void testTransferSaleAndPreContract() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 1;
    career.managerReputation = 95;
    career.allTeams.push_back(makeTeam("Local", "primera division", 75, 3, 3, "Balanced", "Equilibrado", 9000000));
    career.allTeams.push_back(makeTeam("Origen", "primera b", 62, 2, 2, "Balanced", "Equilibrado", 400000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Local");
    Team& buyer = *career.myTeam;
    Team& seller = career.allTeams.back();
    buyer.addPlayer(makePlayer("Suplente", "DEL", 64, 67, 25, 66, 70));
    buyer.fanBase = 95;
    buyer.sponsorWeekly = 160000;
    ensureTeamIdentity(buyer);
    ensureTeamIdentity(seller);
    const Player sold = buyer.players.front();
    buyer.preferredXI = {sold.name};
    const long long budget = buyer.budget;
    const long long wages = finance_system::calculateWeeklyPayroll(buyer);
    const auto sale = sellPlayerService(career, buyer.players.front().name);
    expect(sale.ok && joinLines(sale.messages).find(sold.name) != string::npos &&
               buyer.budget == budget + max(10000LL, sold.value * 105 / 100) &&
               finance_system::calculateWeeklyPayroll(buyer) < wages && buyer.preferredXI.empty(),
           "La venta debe identificar al jugador correcto, abonar el precio y liberar su sueldo.");

    Player& target = seller.players.front();
    target.contractWeeks = 8;
    target.wantsToLeave = true;
    target.ambition = 30;
    target.adaptation = 90;
    const string name = target.name;
    const long long before = buyer.budget;
    const long long initialPayroll = finance_system::calculateWeeklyPayroll(buyer);
    auto sign = [&] {
        return signPreContractService(career, seller.name, name, NegotiationProfile::Safe, NegotiationPromise::Starter);
    };
    const auto result = sign();
    expect(result.ok && career.pendingTransfers.size() == 1, "Debe firmarse el precontrato. " + joinLines(result.messages));
    const PendingTransfer deal = career.pendingTransfers.front();
    expect(deal.fee > 0 && buyer.budget == before - deal.fee &&
               finance_system::calculateWeeklyPayroll(buyer) == initialPayroll && seller.players.front().name == name,
           "Al firmar se paga el paquete de entrada y el sueldo sigue en origen.");
    expect(!sign().ok && !buyTransferTargetService(career, seller.name, name, NegotiationProfile::Safe,
                                                  NegotiationPromise::Starter).ok &&
               !loanInPlayerService(career, seller.name, name, 26).ok &&
               buyer.budget == before - deal.fee && career.pendingTransfers.size() == 1,
           "Un precontrato firmado no puede cobrarse de nuevo ni perderse por un segundo traspaso.");
    stringstream save;
    Career restored;
    expect(save_serialization::serializeCareer(save, career) &&
               save_serialization::deserializeCareer(save, restored) && restored.myTeam,
           "El precontrato debe sobrevivir al guardado.");
    Team* origin = restored.findTeamByName(seller.name);
    expect(origin && restored.pendingTransfers.size() == 1, "Debe conservarse el club de origen.");
    origin->preferredXI = {name};
    origin->budget = 0;
    origin->players.front().contractWeeks = 1;
    CareerService(restored).processContractUpdates();
    expect(!origin->players.empty() && origin->players.front().name == name,
           "El vencimiento del contrato anterior no debe borrar al jugador comprometido.");
    restored.executePendingTransfers();
    expect(restored.pendingTransfers.size() == 1, "El jugador debe esperar la siguiente temporada.");
    ++restored.currentSeason;
    restored.executePendingTransfers();
    restored.executePendingTransfers();
    expect(restored.pendingTransfers.empty() && origin->preferredXI.empty() &&
               restored.myTeam->players.size() == buyer.players.size() + 1 &&
               restored.myTeam->players.back().name == name && restored.myTeam->players.back().wage == deal.wage &&
               restored.myTeam->budget == before - deal.fee &&
               finance_system::calculateWeeklyPayroll(*restored.myTeam) > initialPayroll,
           "El jugador debe incorporarse una vez con el salario pactado y sin otro cargo.");
}

void testMarketPulseReflectsClosedWindow() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 8;
    career.allTeams.push_back(makeTeam("Pulso Cerrado", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 650000));
    career.allTeams.push_back(makeTeam("Pulso Rival", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 650000));
    career.setActiveDivision("primera division");
    career.schedule.assign(20, vector<pair<int, int>>{{0, 1}});
    career.myTeam = career.findTeamByName("Pulso Cerrado");
    expect(career.myTeam != nullptr, "La prueba de pulso de mercado necesita club usuario.");

    const auto pulse = transfer_briefing::buildMarketPulseLines(career, 5);
    const string text = joinLines(pulse);
    expect(text.find("Mercado cerrado") != string::npos,
           "El pulso de mercado debe avisar cuando la ventana esta cerrada.");
    expect(text.find("shortlist") != string::npos || text.find("precontratos") != string::npos,
           "El pulso cerrado debe orientar hacia preparacion y no cierre inmediato.");
}

void testLateDeficitRaisesUrgencyInMatchPhase() {
    Team home = makeTeam("Urgencia Local", "primera division", 71, 3, 3, "Balanced", "Equilibrado", 780000);
    Team away = makeTeam("Urgencia Visitante", "primera division", 71, 3, 3, "Balanced", "Equilibrado", 780000);

    setRandomSeed(20260325);
    const MatchSetup setup = match_context::buildMatchSetup(home, away, false, false);
    setRandomSeed(4242);
    const MatchPhaseEvaluation even =
        match_phase::evaluatePhase(setup, home, away, setup.home, setup.away, 5, 76, 90, 0, 0, 11, 11);
    setRandomSeed(4242);
    const MatchPhaseEvaluation chasing =
        match_phase::evaluatePhase(setup, home, away, setup.home, setup.away, 5, 76, 90, 0, 1, 11, 11);
    resetRandomSeed();

    expect(chasing.report.homeUrgency > even.report.homeUrgency,
           "Ir perdiendo al final debe aumentar la urgencia del local.");
    expect(chasing.homeAttack >= even.homeAttack || chasing.homeAttacks >= even.homeAttacks,
           "El contexto de remontada debe empujar el volumen ofensivo.");
    expect(chasing.report.homeDefensiveRisk >= even.report.homeDefensiveRisk,
           "Empujar el resultado debe venir con mas riesgo defensivo.");
}

void testMatchInstructionsShapeChanceProfiles() {
    Team wide = makeTeam("Bandas FC", "primera division", 71, 3, 3, "Balanced", "Por bandas", 780000);
    wide.width = 5;
    Team patient = wide;
    patient.name = "Pausa FC";
    patient.matchInstruction = "Pausar juego";
    patient.width = 3;
    Team opponent = makeTeam("Rival Medio", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 760000);

    setRandomSeed(20260326);
    const MatchSetup wideSetup = match_context::buildMatchSetup(wide, opponent, false, false);
    setRandomSeed(20260326);
    const MatchSetup patientSetup = match_context::buildMatchSetup(patient, opponent, false, false);

    setRandomSeed(7777);
    const MatchPhaseEvaluation wideEval =
        match_phase::evaluatePhase(wideSetup, wide, opponent, wideSetup.home, wideSetup.away, 2, 31, 45, 0, 0, 11, 11);
    setRandomSeed(7777);
    const MatchPhaseEvaluation patientEval =
        match_phase::evaluatePhase(patientSetup, patient, opponent, patientSetup.home, patientSetup.away, 2, 31, 45, 0, 0, 11, 11);
    resetRandomSeed();

    expect(wideEval.report.homeChanceProbability > patientEval.report.homeChanceProbability,
           "Atacar por bandas debe generar mas probabilidad de ocasiones que pausar el juego.");
    expect(wideEval.homeAttacks >= patientEval.homeAttacks,
           "El plan por bandas debe sostener al menos el mismo volumen ofensivo.");
}

void testMatchInjuryTriggersRealReplacement() {
    Team team = makeTeam("Lesionados FC", "primera division", 70, 4, 4, "Pressing", "Contra-presion", 820000);
    Team opponent = makeTeam("Rival Control", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 810000);
    (void)opponent;

    vector<int> activeXI = team.getStartingXIIndices();
    expect(!activeXI.empty(), "La prueba de lesion necesita once inicial.");
    const int riskyIndex = activeXI.front();
    team.players[static_cast<size_t>(riskyIndex)].fitness = 34;
    team.players[static_cast<size_t>(riskyIndex)].fatigueLoad = 88;
    team.players[static_cast<size_t>(riskyIndex)].injuryHistory = 5;
    ensurePlayerProfile(team.players[static_cast<size_t>(riskyIndex)], true);

    vector<int> participants = activeXI;
    MatchTimeline timeline;
    vector<string> injuredPlayers;

    setRandomSeed(20260325);
    match_event_generator::maybeInjure(team, activeXI, participants, 1.0, 30, 45, timeline, injuredPlayers);
    resetRandomSeed();

    expect(!injuredPlayers.empty(), "El motor debe registrar la lesion forzada.");
    expect(find(activeXI.begin(), activeXI.end(), riskyIndex) == activeXI.end(),
           "El jugador lesionado no debe seguir activo en el XI.");
    expect(participants.size() >= 12,
           "Una lesion con banca disponible debe registrar un reemplazo.");
    expect(any_of(timeline.events.begin(), timeline.events.end(), [](const MatchEvent& event) {
               return event.type == MatchEventType::Substitution;
           }),
           "La cronologia debe reflejar el cambio obligado por lesion.");
}

void testAiSubstitutionsKeepInitialBench() {
    Team team = makeTeam(
        "Banquillo Estable IA", "primera division",
        70, 4, 4, "Balanced", "Equilibrado", 800000
    );

    Team opponent = makeTeam(
        "Rival Banquillo", "primera division",
        69, 3, 3, "Balanced", "Equilibrado", 800000
    );

    const vector<int> startingXi =
        team.getStartingXIIndices();

    const vector<int> initialBench =
        team.getBenchIndices(7);

    expect(
        startingXi.size() == 11 &&
        initialBench.size() >= 2,
        "Se necesitan titulares y suplentes iniciales."
    );

    for (int index : startingXi) {
        Player& player =
            team.players[static_cast<size_t>(index)];

        player.fitness = 25;
        player.currentForm = 20;
        player.fatigueLoad = 90;
    }

    for (int index : initialBench) {
        Player& player =
            team.players[static_cast<size_t>(index)];

        player.fitness = 95;
        player.currentForm = 85;
        player.fatigueLoad = 0;
        player.injured = false;
        player.matchesSuspended = 0;
    }

    vector<int> xi = startingXi;
    vector<int> participants = startingXi;
    vector<string> cautioned;
    MatchTimeline timeline;

    ai_match_manager::applyInMatchManagement(
        team, opponent, xi, participants, cautioned,
        60, 0, 1, 11, 0, timeline, &initialBench
    );

    expect(
        participants.size() > startingXi.size(),
        "La IA debe realizar un cambio con titulares agotados."
    );

    const int substitute = participants.back();

    expect(
        find(initialBench.begin(), initialBench.end(), substitute)
            != initialBench.end(),
        "El suplente debe pertenecer al banquillo inicial."
    );

    expect(
        find(startingXi.begin(), startingXi.end(), substitute)
            == startingXi.end(),
        "Un titular inicial no debe reingresar."
    );

    ai_match_manager::applyInMatchManagement(
        team, opponent, xi, participants, cautioned,
        75, 0, 1, 11, 0, timeline, &initialBench
    );

    vector<int> observed;

    for (int index : participants) {
        expect(
            find(observed.begin(), observed.end(), index)
                == observed.end(),
            "Un futbolista no puede ingresar dos veces."
        );

        observed.push_back(index);
    }

    for (size_t i = startingXi.size();
         i < participants.size(); ++i) {
        expect(
            find(initialBench.begin(), initialBench.end(),
                 participants[i]) != initialBench.end(),
            "Todos los ingresos deben proceder del banquillo inicial."
        );
    }
}
void testAiDifficultyInMatchSubstitutions() {
    Team originalCpu = makeTeam(
        "IA Dificultad Cambios",
        "primera division",
        70, 4, 4,
        "Balanced", "Equilibrado", 800000
    );

    Team human = makeTeam(
        "Usuario Dificultad Cambios",
        "primera division",
        69, 3, 3,
        "Balanced", "Equilibrado", 800000
    );

    const vector<int> startingXi =
        originalCpu.getStartingXIIndices();

    const vector<int> startingBench =
        originalCpu.getBenchIndices(7);

    expect(
        startingXi.size() == 11 &&
        startingBench.size() >= 2,
        "La prueba necesita titulares y suplentes."
    );

    // El banquillo se fija antes del desgaste del encuentro.
    for (int index : startingXi) {
        Player& player =
            originalCpu.players[static_cast<size_t>(index)];

        player.fitness = 28;
        player.currentForm = 20;
        player.fatigueLoad = 90;
    }

    for (int index : startingBench) {
        Player& player =
            originalCpu.players[static_cast<size_t>(index)];

        player.fitness = 94;
        player.currentForm = 82;
        player.fatigueLoad = 0;
        player.injured = false;
        player.matchesSuspended = 0;
    }

    auto substitutionsAt = [&](
        GameDifficulty difficulty,
        bool facingHuman,
        int minute,
        int goalsFor,
        int goalsAgainst,
        bool emergency
    ) {
        Team cpu = originalCpu;

        vector<int> xi = startingXi;
        vector<int> participants = startingXi;
        vector<string> cautioned;
        MatchTimeline timeline;

        if (emergency) {
            cpu.players[
                static_cast<size_t>(xi.front())
            ].injured = true;
        }

        CareerRuntimeContext context =
            currentCareerRuntimeContext();

        context.difficulty = difficulty;

        ScopedCareerRuntimeContext scope(context);

        ai_match_manager::applyInMatchManagement(
            cpu,
            human,
            xi,
            participants,
            cautioned,
            minute,
            goalsFor,
            goalsAgainst,
            11,
            0,
            timeline,
            &startingBench,
            facingHuman
        );

        return static_cast<int>(count_if(
            timeline.events.begin(),
            timeline.events.end(),
            [&](const MatchEvent& event) {
                return event.type ==
                           MatchEventType::Substitution &&
                       event.teamName == cpu.name;
            }
        ));
    };

    // En Accesible se posponen los cambios planificados.
    expect(
        substitutionsAt(
            GameDifficulty::Accessible,
            true, 60, 0, 1, false
        ) == 0,
        "Accesible debe esperar antes de sustituir."
    );

    expect(
        substitutionsAt(
            GameDifficulty::Accessible,
            true, 65, 0, 1, false
        ) > 0,
        "Accesible debe permitir cambios desde el minuto 65."
    );

    // Normal conserva la primera ventana original.
    expect(
        substitutionsAt(
            GameDifficulty::Normal,
            true, 53, 0, 1, false
        ) == 0,
        "Normal no debe adelantar la primera ventana."
    );

    expect(
        substitutionsAt(
            GameDifficulty::Normal,
            true, 60, 0, 1, false
        ) > 0,
        "Normal debe conservar sus cambios desde el minuto 55."
    );

    // Desafiante reacciona antes cuando va perdiendo.
    expect(
        substitutionsAt(
            GameDifficulty::Challenging,
            true, 50, 0, 1, false
        ) > 0,
        "Desafiante debe reaccionar antes al marcador."
    );

    // Realista adelanta la sustitucion si existe desgaste.
    expect(
        substitutionsAt(
            GameDifficulty::Realistic,
            true, 53, 0, 1, false
        ) > 0,
        "Realista debe responder al desgaste colectivo."
    );

    // La atencion medica no depende de la dificultad.
    expect(
        substitutionsAt(
            GameDifficulty::Accessible,
            true, 30, 0, 1, true
        ) > 0,
        "Una lesion debe permitir cambios de emergencia."
    );

    // Los partidos sin rival humano no reciben ajustes.
    expect(
        substitutionsAt(
            GameDifficulty::Challenging,
            false, 50, 0, 1, false
        ) == 0,
        "CPU-CPU no debe anticipar cambios por dificultad."
    );

    const int accessibleCpuCpu = substitutionsAt(
        GameDifficulty::Accessible,
        false, 60, 0, 1, false
    );

    const int challengingCpuCpu = substitutionsAt(
        GameDifficulty::Challenging,
        false, 60, 0, 1, false
    );

    const int realisticCpuCpu = substitutionsAt(
        GameDifficulty::Realistic,
        false, 60, 0, 1, false
    );

    expect(
        accessibleCpuCpu == challengingCpuCpu &&
        challengingCpuCpu == realisticCpuCpu,
        "La dificultad no debe alterar sustituciones CPU-CPU."
    );
}
void testAiInMatchTacticsRespectDifficulty() {
    Team originalCpu = makeTeam(
        "IA Tactica Dificultad",
        "primera division",
        70, 3, 3,
        "Balanced", "Equilibrado", 800000
    );

    Team human = makeTeam(
        "Usuario Tactico",
        "primera division",
        70, 3, 3,
        "Balanced", "Equilibrado", 800000
    );

    auto evaluate = [&](GameDifficulty difficulty,
                        bool facingHuman,
                        int fitness,
                        int minute,
                        int goalsFor,
                        int goalsAgainst) {
        Team cpu = originalCpu;

        cpu.tactics = "Balanced";
        cpu.matchInstruction = "Equilibrado";
        cpu.pressingIntensity = 3;
        cpu.tempo = 3;
        cpu.defensiveLine = 3;
        cpu.lastTacticalChangeMinute = -100;

        for (Player& player : cpu.players) {
            player.fitness = fitness;
            player.injured = false;
            player.matchesSuspended = 0;
        }

        CareerRuntimeContext runtime =
            currentCareerRuntimeContext();

        runtime.difficulty = difficulty;

        ScopedCareerRuntimeContext scope(runtime);

        vector<string> events;

        team_ai::applyInMatchCpuAdjustment(
            cpu,
            human,
            minute,
            goalsFor,
            goalsAgainst,
            &events,
            11,
            0,
            11,
            0,
            facingHuman
        );

        return cpu;
    };

    const Team normal = evaluate(
        GameDifficulty::Normal,
        true, 85, 60, 0, 1
    );

    const Team accessible = evaluate(
        GameDifficulty::Accessible,
        true, 85, 60, 0, 1
    );

    const Team challenging = evaluate(
        GameDifficulty::Challenging,
        true, 85, 60, 0, 1
    );

    expect(
        accessible.pressingIntensity ==
            max(1, normal.pressingIntensity - 1) &&
        accessible.tempo ==
            max(1, normal.tempo - 1),
        "Accesible debe moderar presion y ritmo durante el partido."
    );

    expect(
        challenging.pressingIntensity ==
            min(5, normal.pressingIntensity + 1) &&
        challenging.tempo ==
            min(5, normal.tempo + 1),
        "Desafiante debe incrementar la intensidad al remontar."
    );

    const Team normalTired = evaluate(
        GameDifficulty::Normal,
        true, 45, 70, 0, 0
    );

    const Team realisticTired = evaluate(
        GameDifficulty::Realistic,
        true, 45, 70, 0, 0
    );

    expect(
        realisticTired.pressingIntensity ==
            max(1, normalTired.pressingIntensity - 1) &&
        realisticTired.tempo ==
            max(1, normalTired.tempo - 1),
        "Realista debe moderar la exigencia con jugadores agotados."
    );

    if (normalTired.tactics != "Defensive") {
        expect(
            realisticTired.matchInstruction == "Pausar juego",
            "Realista debe gestionar la posesion con desgaste."
        );
    }

    const Team normalLeading = evaluate(
        GameDifficulty::Normal,
        true, 85, 75, 1, 0
    );

    const Team challengingLeading = evaluate(
        GameDifficulty::Challenging,
        true, 85, 75, 1, 0
    );

    const Team realisticLeading = evaluate(
        GameDifficulty::Realistic,
        true, 85, 75, 1, 0
    );

    expect(
        challengingLeading.defensiveLine ==
            max(1, normalLeading.defensiveLine - 1),
        "Desafiante debe proteger una ventaja en el cierre."
    );

    expect(
        realisticLeading.defensiveLine ==
            max(1, normalLeading.defensiveLine - 1),
        "Realista debe gestionar defensivamente una ventaja."
    );

    // CPU-CPU: ninguna diferencia por dificultad.
    const Team normalCpuCpu = evaluate(
        GameDifficulty::Normal,
        false, 85, 60, 0, 1
    );

    const Team accessibleCpuCpu = evaluate(
        GameDifficulty::Accessible,
        false, 85, 60, 0, 1
    );

    const Team challengingCpuCpu = evaluate(
        GameDifficulty::Challenging,
        false, 85, 60, 0, 1
    );

    const Team realisticCpuCpu = evaluate(
        GameDifficulty::Realistic,
        false, 85, 60, 0, 1
    );

    auto sameTacticalState = [](const Team& left,
                                const Team& right) {
        return left.tactics == right.tactics &&
               left.matchInstruction == right.matchInstruction &&
               left.pressingIntensity == right.pressingIntensity &&
               left.tempo == right.tempo &&
               left.defensiveLine == right.defensiveLine &&
               left.width == right.width &&
               left.markingStyle == right.markingStyle &&
               left.lastTacticalChangeMinute ==
                   right.lastTacticalChangeMinute;
    };

    expect(
        sameTacticalState(normalCpuCpu, accessibleCpuCpu) &&
        sameTacticalState(normalCpuCpu, challengingCpuCpu) &&
        sameTacticalState(normalCpuCpu, realisticCpuCpu),
        "Los duelos CPU-CPU deben conservar las mismas tacticas."
    );
}
void testAiTacticalTimelineAndCooldown() {
    Team originalCpu = makeTeam(
        "IA Cronologia Tactica", "primera division",
        70, 3, 3, "Balanced", "Equilibrado", 800000
    );

    Team human = makeTeam(
        "Usuario Cronologia", "primera division",
        70, 3, 3, "Balanced", "Equilibrado", 800000
    );

    struct Observation {
        int firstDifficultyEvents = 0;
        int secondDifficultyEvents = 0;
        int pressing = 0;
        int tempo = 0;
        int defensiveLine = 0;
        int tacticalChangeMinute = 0;
        string tactics;
        string instruction;
        vector<string> tacticalEvents;
    };

    auto exercise = [&](GameDifficulty difficulty,
                        bool facingHuman) {
        Team cpu = originalCpu;

        cpu.tactics = "Balanced";
        cpu.matchInstruction = "Equilibrado";
        cpu.pressingIntensity = 3;
        cpu.tempo = 3;
        cpu.defensiveLine = 3;
        cpu.lastTacticalChangeMinute = -100;

        for (Player& player : cpu.players) {
            player.fitness = 85;
            player.injured = false;
            player.matchesSuspended = 0;
        }

        vector<int> xi = cpu.getStartingXIIndices();
        vector<int> participants = xi;
        vector<int> emptyBench;
        vector<string> cautioned;
        MatchTimeline timeline;

        expect(
            xi.size() == 11,
            "La integracion necesita un XI completo."
        );

        CareerRuntimeContext context =
            currentCareerRuntimeContext();

        context.difficulty = difficulty;
        ScopedCareerRuntimeContext scope(context);

        auto applyAt = [&](int minute) {
            ai_match_manager::applyInMatchManagement(
                cpu, human,
                xi, participants, cautioned,
                minute,
                0, 1,
                11, 0,
                timeline,
                &emptyBench,
                facingHuman
            );
        };

        auto countDifficultyEvents = [&]() {
            return static_cast<int>(count_if(
                timeline.events.begin(),
                timeline.events.end(),
                [&](const MatchEvent& event) {
                    return event.type ==
                               MatchEventType::TacticalChange &&
                           event.teamName == cpu.name &&
                           event.description.find(
                               "el rival intensifica la presion para remontar"
                           ) != string::npos;
                }
            ));
        };

        applyAt(60);

        Observation result;
        result.firstDifficultyEvents = countDifficultyEvents();

        // Tres minutos despues no debe repetirse la
        // misma orden por dificultad.
        applyAt(63);

        result.secondDifficultyEvents = countDifficultyEvents();
        result.pressing = cpu.pressingIntensity;
        result.tempo = cpu.tempo;
        result.defensiveLine = cpu.defensiveLine;
        result.tacticalChangeMinute =
            cpu.lastTacticalChangeMinute;
        result.tactics = cpu.tactics;
        result.instruction = cpu.matchInstruction;

        for (const MatchEvent& event : timeline.events) {
            if (event.type == MatchEventType::TacticalChange &&
                event.teamName == cpu.name) {
                result.tacticalEvents.push_back(event.description);
            }
        }

        return result;
    };

    const Observation challenging = exercise(
        GameDifficulty::Challenging, true
    );

    expect(
        challenging.firstDifficultyEvents == 1,
        "Desafiante debe registrar la reaccion tactica "
        "en la cronologia."
    );

    expect(
        challenging.secondDifficultyEvents ==
            challenging.firstDifficultyEvents,
        "La IA no debe repetir su ajuste de dificultad "
        "antes del intervalo tactico."
    );

    const Observation normal = exercise(
        GameDifficulty::Normal, true
    );

    expect(
        normal.firstDifficultyEvents == 0 &&
        normal.secondDifficultyEvents == 0,
        "Normal no debe emitir eventos de intensidad "
        "exclusivos de Desafiante."
    );

    const Observation normalCpuCpu = exercise(
        GameDifficulty::Normal, false
    );

    const Observation challengingCpuCpu = exercise(
        GameDifficulty::Challenging, false
    );

    expect(
        normalCpuCpu.tactics ==
            challengingCpuCpu.tactics &&
        normalCpuCpu.instruction ==
            challengingCpuCpu.instruction &&
        normalCpuCpu.pressing ==
            challengingCpuCpu.pressing &&
        normalCpuCpu.tempo ==
            challengingCpuCpu.tempo &&
        normalCpuCpu.defensiveLine ==
            challengingCpuCpu.defensiveLine &&
        normalCpuCpu.tacticalChangeMinute ==
            challengingCpuCpu.tacticalChangeMinute &&
        normalCpuCpu.tacticalEvents ==
            challengingCpuCpu.tacticalEvents,
        "La cronologia y tacticas CPU-CPU deben ser "
        "independientes de la dificultad."
    );
}

void testFullMatchDifficultyIntegration() {
    struct ResetRngOnExit {
        ~ResetRngOnExit() {
            resetRandomSeed();
        }
    } resetRngOnExit;

    Team originalHome = makeTeam(
        "Motor Dificultad Local",
        "primera division",
        72, 4, 4,
        "Balanced", "Equilibrado", 850000
    );

    Team originalAway = makeTeam(
        "Motor Dificultad Visitante",
        "primera division",
        71, 4, 4,
        "Balanced", "Equilibrado", 830000
    );

    for (Player& player : originalHome.players) {
        player.fitness = 77;
        player.injured = false;
        player.matchesSuspended = 0;
    }

    for (Player& player : originalAway.players) {
        player.fitness = 77;
        player.injured = false;
        player.matchesSuspended = 0;
    }

    struct Observation {
        vector<int> decisionMinutes;
        vector<string> eventSignature;
        int phases = 0;
        int homeGoals = 0;
        int awayGoals = 0;
        int homeSubstitutions = 0;
        int awaySubstitutions = 0;
        int humanTacticalChanges = 0;
        int rivalDifficultyNotes = 0;
    };

    auto runMatch = [&](
        GameDifficulty difficulty,
        bool interactive,
        bool userControlsHome
    ) {
        Team home = originalHome;
        Team away = originalAway;

        CareerRuntimeContext context =
            currentCareerRuntimeContext();

        context.difficulty = difficulty;

        ScopedCareerRuntimeContext scope(context);

        setRandomSeed(1106001);

        Observation observation;

        auto managerDecision =
            [&](const match_engine::InteractiveMatchState& state) {
                observation.decisionMinutes.push_back(state.minute);
                return match_engine::ManagerDecision{};
            };

        const match_engine::MatchSimulationData data =
            interactive
                ? match_engine::simulateInteractive(
                    home,
                    away,
                    userControlsHome,
                    managerDecision,
                    false,
                    false
                )
                : match_engine::simulate(
                    home,
                    away,
                    false,
                    false
                );

        const MatchResult& result = data.result;

        observation.phases =
            static_cast<int>(result.timeline.phases.size());

        observation.homeGoals = result.homeGoals;
        observation.awayGoals = result.awayGoals;
        observation.homeSubstitutions =
            result.homeSubstitutions;
        observation.awaySubstitutions =
            result.awaySubstitutions;

        const string& humanName =
            userControlsHome ? home.name : away.name;

        const string& rivalName =
            userControlsHome ? away.name : home.name;

        for (const MatchEvent& event : result.timeline.events) {
            observation.eventSignature.push_back(
                to_string(static_cast<int>(event.type)) + "|" +
                to_string(event.minute) + "|" +
                event.teamName + "|" +
                event.description
            );

            if (event.type != MatchEventType::TacticalChange) {
                continue;
            }

            if (interactive && event.teamName == humanName) {
                observation.humanTacticalChanges++;
            }

            if (interactive &&
                event.teamName == rivalName &&
                event.description.find("el rival ") !=
                    string::npos) {
                observation.rivalDifficultyNotes++;
            }
        }

        return observation;
    };

    const GameDifficulty difficulties[] = {
        GameDifficulty::Accessible,
        GameDifficulty::Normal,
        GameDifficulty::Challenging,
        GameDifficulty::Realistic
    };

    const char* difficultyLabels[] = {
        "Accesible",
        "Normal",
        "Desafiante",
        "Realista"
    };

    const vector<int> expectedMinutes = {
        15, 30, 45, 60, 75
    };

    // La prueba utiliza el motor real en ambas orientaciones.
    for (bool userControlsHome : {true, false}) {
        int normalDifficultyNotes = -1;

        for (size_t index = 0; index < 4; ++index) {
            const Observation observation = runMatch(
                difficulties[index],
                true,
                userControlsHome
            );

            expect(
                observation.decisionMinutes == expectedMinutes,
                "Todas las dificultades deben conservar los "
                "cinco puntos de decision del entrenador."
            );

            expect(
                observation.phases == 6,
                "El motor interactivo debe conservar "
                "las seis fases del encuentro."
            );

            expect(
                observation.humanTacticalChanges == 0,
                "La IA no debe modificar automaticamente "
                "las tacticas del equipo humano."
            );

            expect(
                observation.homeSubstitutions >= 0 &&
                observation.homeSubstitutions <= 5 &&
                observation.awaySubstitutions >= 0 &&
                observation.awaySubstitutions <= 5,
                "Ningun equipo debe superar el limite "
                "de cinco sustituciones."
            );

            if (difficulties[index] == GameDifficulty::Normal) {
                normalDifficultyNotes =
                    observation.rivalDifficultyNotes;
            }

            if (difficulties[index] == GameDifficulty::Realistic) {
                expect(
                    normalDifficultyNotes >= 0 &&
                    observation.rivalDifficultyNotes >
                        normalDifficultyNotes,
                    "Realista debe generar mas ajustes "
                    "especificos que Normal en el motor "
                    "interactivo, independientemente de "
                    "si el usuario juega de local o visitante."
                );
            }

            cout
                << "[ENGINE_DIFFICULTY] "
                << difficultyLabels[index]
                << " | Usuario "
                << (userControlsHome ? "local" : "visitante")
                << " | Decisiones "
                << observation.decisionMinutes.size()
                << " | Fases "
                << observation.phases
                << " | Ajustes especificos rivales "
                << observation.rivalDifficultyNotes
                << " | Marcador "
                << observation.homeGoals
                << "-"
                << observation.awayGoals
                << '\n';
        }
    }

    // Misma semilla, mismos equipos, simulacion automatica:
    // cambiar la dificultad no debe alterar sus resultados.
    const Observation automaticNormal = runMatch(
        GameDifficulty::Normal,
        false,
        true
    );

    expect(
        automaticNormal.decisionMinutes.empty() &&
        automaticNormal.phases == 6,
        "La simulacion automatica no debe solicitar "
        "decisiones humanas."
    );

    for (GameDifficulty difficulty : difficulties) {
        const Observation automatic = runMatch(
            difficulty,
            false,
            true
        );

        expect(
            automatic.decisionMinutes.empty(),
            "La simulacion automatica no debe activar "
            "el modo interactivo."
        );

        expect(
            automatic.phases ==
                automaticNormal.phases &&
            automatic.homeGoals ==
                automaticNormal.homeGoals &&
            automatic.awayGoals ==
                automaticNormal.awayGoals &&
            automatic.homeSubstitutions ==
                automaticNormal.homeSubstitutions &&
            automatic.awaySubstitutions ==
                automaticNormal.awaySubstitutions &&
            automatic.eventSignature ==
                automaticNormal.eventSignature,
            "La dificultad no debe cambiar resultados "
            "ni eventos en simulaciones CPU-CPU."
        );
    }

    cout
        << "[ENGINE_DIFFICULTY] "
        << "Simulaciones automaticas preservadas"
        << '\n';
}

void testAiMatchManagerPerformsAndReportsSubstitution() {
    Team team = makeTeam(
        "IA Cambios FC",
        "primera division",
        70,
        4,
        4,
        "Balanced",
        "Equilibrado",
        820000
    );

    Team opponent = makeTeam(
        "Rival IA Cambios",
        "primera division",
        69,
        3,
        3,
        "Balanced",
        "Equilibrado",
        810000
    );

    vector<int> activeXI = team.getStartingXIIndices();
    expect(activeXI.size() >= 11,
           "La prueba de cambios IA necesita un once inicial completo.");
    expect(team.players.size() > activeXI.size(),
           "La prueba de cambios IA necesita al menos un suplente disponible.");

    vector<int> participants = activeXI;
    vector<string> cautionedPlayers;
    MatchTimeline timeline;

    const int injuredIndex = activeXI.front();
    Player& injured =
        team.players[static_cast<size_t>(injuredIndex)];

    injured.injured = true;
    injured.fitness = 20;
    injured.fatigueLoad = 100;
    ensurePlayerProfile(injured, true);

    const size_t participantsBefore = participants.size();

    ai_match_manager::applyInMatchManagement(
        team,
        opponent,
        activeXI,
        participants,
        cautionedPlayers,
        60,
        0,
        0,
        static_cast<int>(opponent.getStartingXIIndices().size()),
        0,
        timeline
    );

    const auto substitutionIt = find_if(
        timeline.events.begin(),
        timeline.events.end(),
        [&](const MatchEvent& event) {
            return event.type == MatchEventType::Substitution &&
                   event.teamName == team.name;
        }
    );

    expect(substitutionIt != timeline.events.end(),
           "La IA debe registrar una sustitucion cuando tiene un titular lesionado.");

    expect(find(activeXI.begin(), activeXI.end(), injuredIndex) ==
               activeXI.end(),
           "El jugador lesionado debe salir del XI de la IA.");

    expect(participants.size() > participantsBefore,
           "La IA debe registrar al suplente como nuevo participante.");

    expect(substitutionIt->description.find("sale") != string::npos &&
               substitutionIt->description.find("entra") != string::npos,
           "El evento de sustitucion IA debe indicar quien sale y quien entra.");
}

void testTransferEvaluationPenalizesMedicalRisk() {
    Career career;
    Team buyer = makeTeam("Comprador Saludable", "primera division", 72, 3, 3, "Balanced", "Equilibrado", 900000);
    Team seller = makeTeam("Vendedor Test", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 700000);
    const ClubTransferStrategy strategy = ai_transfer_manager::buildClubTransferStrategy(career, buyer);

    Player healthy = makePlayer("Creador Sano", "MED", 74, 84, 23, 76, 78);
    healthy.contractWeeks = 40;
    healthy.value = 420000;
    healthy.releaseClause = 820000;
    healthy.wage = 17000;

    Player risky = healthy;
    risky.name = "Creador Fragil";
    risky.fitness = 44;
    risky.fatigueLoad = 82;
    risky.injuryHistory = 5;
    ensurePlayerProfile(risky, true);

    const TransferTarget healthyTarget = ai_transfer_manager::evaluateTarget(career, buyer, seller, healthy, strategy);
    const TransferTarget riskyTarget = ai_transfer_manager::evaluateTarget(career, buyer, seller, risky, strategy);

    expect(riskyTarget.medicalRisk > healthyTarget.medicalRisk,
           "El target fragil debe reflejar mas riesgo medico.");
    expect(riskyTarget.totalScore < healthyTarget.totalScore,
           "El mercado debe penalizar perfiles con mayor riesgo fisico.");
}

void testAiClubStyleTransferLimitsApplied() {
    Career career;
    career.currentSeason = 3;

    Team ordered = makeTeam(
        "Club de Control", "primera division",
        70, 3, 3, "Balanced", "Equilibrado", 760000
    );
    ordered.clubStyle = "Control de posesion";

    const ClubTransferStrategy strategy =
        ai_transfer_manager::buildClubTransferStrategy(career, ordered);

    const TeamPersonalityProfile profile =
        buildTeamPersonalityProfile(ordered);

    long long expectedWage = std::max(
        20000LL,
        finance_system::calculateWeeklyPayroll(ordered) / 4
    );

    expectedWage += expectedWage / 12;

    if (profile.saleBias >= 72) {
        expectedWage = expectedWage * 3 / 4;
    } else if (profile.starterBias >= 72 &&
               !strategy.needsLiquidity) {
        expectedWage = expectedWage * 11 / 10;
    }

    expect(
        strategy.maxWageBudget == expectedWage,
        "La IA debe conservar el bonus salarial de su estilo."
    );

    Team vertical = ordered;
    vertical.clubStyle = "Presion vertical";
    vertical.headCoachStyle = "Intensidad";
    vertical.transferPolicy = "Mercado de oportunidades";

    const TeamPersonalityProfile verticalProfile =
        buildTeamPersonalityProfile(vertical);

    const ClubTransferStrategy verticalStrategy =
        ai_transfer_manager::buildClubTransferStrategy(career, vertical);

    int expectedTargets = verticalStrategy.promotionPush ? 6 : 4;

    if (verticalProfile.riskAppetite >= 60) {
        expectedTargets = std::max(expectedTargets, 6);
    }

    if (verticalProfile.riskAppetite >= 76 ||
        verticalProfile.starterBias >= 76) {
        expectedTargets = std::max(expectedTargets, 7);
    }

    if (verticalProfile.saleBias >= 72) {
        expectedTargets = std::min(expectedTargets, 3);
    }

    expect(
        verticalStrategy.maxTargets == expectedTargets,
        "La IA debe conservar sus prioridades de fichajes."
    );
}

void testAiHumanTeamTacticsRemainUnchanged() {
    Team controlled = makeTeam(
        "Club del Jugador", "primera division",
        72, 3, 3, "Offensive", "Por bandas", 850000
    );

    Team opponent = makeTeam(
        "Rival CPU", "primera division",
        73, 4, 4, "Pressing", "Contra-presion", 860000
    );

    controlled.tactics = "Offensive";
    controlled.matchInstruction = "Por bandas";
    controlled.pressingIntensity = 2;
    controlled.tempo = 5;
    controlled.width = 4;
    controlled.defensiveLine = 3;

    team_ai::adjustCpuTactics(controlled, opponent, &controlled);

    expect(
        controlled.tactics == "Offensive" &&
        controlled.matchInstruction == "Por bandas" &&
        controlled.pressingIntensity == 2 &&
        controlled.tempo == 5 &&
        controlled.width == 4 &&
        controlled.defensiveLine == 3,
        "La IA no debe cambiar las tacticas del jugador."
    );
}

void testAdministrativeMatchAnalysisIsNotDraw() {
    Career career;

    career.allTeams.push_back(makeTeam(
        "Local administrativo",
        "primera division",
        70, 3, 3,
        "Balanced", "Equilibrado", 700000
    ));

    career.allTeams.push_back(makeTeam(
        "Visitante administrativo",
        "primera division",
        70, 3, 3,
        "Balanced", "Equilibrado", 700000
    ));

    Team* home = career.findTeamByName(
        "Local administrativo"
    );

    Team* away = career.findTeamByName(
        "Visitante administrativo"
    );

    expect(home != nullptr && away != nullptr,
           "Se necesitan ambos equipos.");

    career.myTeam = home;

    for (Team* team : {home, away}) {
        for (size_t i = 0; i < team->players.size(); ++i) {
            team->players[i].injured = i >= 6;
            team->players[i].matchesSuspended = 0;
        }
    }

    const MatchResult result =
        simulateMatch(*home, *away, false, false);

    expect(result.verdict == "Doble incomparecencia",
           "La prueba requiere una doble incomparecencia.");

    career_match_analysis::storeMatchAnalysis(
        career, *home, *away, result, false
    );

    expect(
        career.lastMatchAnalysis.find(
            "Doble incomparecencia"
        ) != string::npos,
        "El informe debe identificar la doble incomparecencia."
    );

    expect(
        career.lastMatchAnalysis.find(
            "Empate cerrado"
        ) == string::npos,
        "La doble incomparecencia no debe considerarse empate."
    );

    expect(
        career.lastMatchAnalysis.find(
            "Resultado administrativo:"
        ) != string::npos,
        "El informe debe identificar el resultado administrativo."
    );

    expect(
        !career.lastMatchReportLines.empty(),
        "El motivo administrativo debe conservarse en el historial."
    );

    expect(
        career.lastMatchPlayerOfTheMatch.empty(),
        "Un partido no disputado no puede tener figura del partido."
    );
}
void testInsufficientPlayersAdministrativeResults() {
    auto restrictToSix = [](Team& team) {
        for (size_t i = 0; i < team.players.size(); ++i) {
            team.players[i].injured = i >= 6;
            team.players[i].matchesSuspended = 0;
        }
    };

    {
        Team home = makeTeam(
            "Local incompleto", "primera division",
            70, 3, 3, "Balanced", "Equilibrado", 700000
        );

        Team away = makeTeam(
            "Visita habilitada", "primera division",
            70, 3, 3, "Balanced", "Equilibrado", 700000
        );

        restrictToSix(home);

        expect(home.getStartingXIIndices().size() == 6,
               "La prueba necesita seis jugadores habilitados.");

        const MatchResult result =
            simulateMatch(home, away, false, false);

        expect(result.homeGoals == 0 && result.awayGoals == 3,
               "El local sin jugadores suficientes debe perder 0-3.");

        expect(home.losses == 1 && away.wins == 1 &&
               home.points == 0 && away.points == 3,
               "La incomparecencia debe actualizar la clasificacion.");

        expect(result.timeline.phases.empty() &&
               result.timeline.events.empty(),
               "No deben simularse fases de un partido no disputado.");

        for (const Player& player : home.players) {
            expect(player.matchesPlayed == 0 &&
                   player.startsThisSeason == 0 &&
                   player.goals == 0,
                   "No deben adjudicarse estadisticas al equipo ausente.");
        }

        for (const Player& player : away.players) {
            expect(player.matchesPlayed == 0 &&
                   player.startsThisSeason == 0 &&
                   player.goals == 0,
                   "No deben adjudicarse estadisticas al rival.");
        }
    }

    {
        Team home = makeTeam(
            "Local habilitado", "primera division",
            70, 3, 3, "Balanced", "Equilibrado", 700000
        );

        Team away = makeTeam(
            "Visita incompleta", "primera division",
            70, 3, 3, "Balanced", "Equilibrado", 700000
        );

        restrictToSix(away);

        const MatchResult result = simulateMatch(
            static_cast<Career*>(nullptr),
            home,
            away,
            false,
            false
        );

        expect(result.homeGoals == 3 && result.awayGoals == 0,
               "La visita sin jugadores suficientes debe perder 3-0.");

        expect(home.points == 3 && away.points == 0,
               "El resultado administrativo debe dar puntos al local.");
    }

    {
        Team home = makeTeam(
            "Local sin jugadores", "primera division",
            70, 3, 3, "Balanced", "Equilibrado", 700000
        );

        Team away = makeTeam(
            "Visita sin jugadores", "primera division",
            70, 3, 3, "Balanced", "Equilibrado", 700000
        );

        restrictToSix(home);
        restrictToSix(away);

        const MatchResult result =
            simulateMatch(home, away, false, false);

        expect(result.homeGoals == 0 && result.awayGoals == 0,
               "La doble incomparecencia no debe asignar goles.");

        expect(home.points == 0 && away.points == 0 &&
               home.losses == 1 && away.losses == 1,
               "La doble incomparecencia no debe repartir puntos.");

        expect(result.timeline.phases.empty(),
               "Una doble incomparecencia no debe simularse.");
    }

    {
        Team home = makeTeam(
            "Local interactivo", "primera division",
            70, 3, 3, "Balanced", "Equilibrado", 700000
        );

        Team away = makeTeam(
            "Rival interactivo", "primera division",
            70, 3, 3, "Balanced", "Equilibrado", 700000
        );

        restrictToSix(away);

        bool callbackCalled = false;

        const MatchResult result = simulateInteractiveMatch(
            nullptr,
            home,
            away,
            true,
            [&](const match_engine::InteractiveMatchState&) {
                callbackCalled = true;
                return match_engine::ManagerDecision{};
            },
            false,
            false
        );

        expect(result.homeGoals == 3 && result.awayGoals == 0,
               "El Match Center debe respetar la incomparecencia.");

        expect(!callbackCalled,
               "Un partido no disputado no debe solicitar decisiones.");

        expect(result.timeline.phases.empty(),
               "El Match Center no debe inventar fases de juego.");
    }
}

void testStartingXiNeverSelectsUnavailablePlayers() {
    Team team = makeTeam(
        "Rival con bajas",
        "primera division",
        70, 3, 3,
        "Balanced",
        "Equilibrado",
        800000
    );

    expect(
        team.players.size() >= 11,
        "La prueba necesita una plantilla de al menos 11 jugadores."
    );

    team.preferredXI.clear();

    // Dejar solo siete futbolistas disponibles.
    for (size_t i = 0; i < team.players.size(); ++i) {
        team.players[i].injured = i >= 8;
        team.players[i].matchesSuspended = 0;
    }

    team.players[0].matchesSuspended = 1;

    // Ni siquiera una preferencia manual debe habilitar
    // jugadores lesionados o suspendidos.
    team.preferredXI.push_back(team.players[0].name);
    team.preferredXI.push_back(team.players[8].name);

    const std::vector<int> xi = team.getStartingXIIndices();

    expect(
        xi.size() <= 7,
        "El motor no debe completar el once con futbolistas indisponibles."
    );

    std::vector<bool> used(team.players.size(), false);

    for (int index : xi) {
        expect(
            index >= 0 &&
            index < static_cast<int>(team.players.size()),
            "La alineacion contiene un indice invalido."
        );

        expect(
            !used[static_cast<size_t>(index)],
            "La alineacion contiene jugadores duplicados."
        );

        used[static_cast<size_t>(index)] = true;

        const Player& player =
            team.players[static_cast<size_t>(index)];

        expect(
            !player.injured,
            "Un jugador lesionado no puede integrar el once inicial."
        );

        expect(
            player.matchesSuspended <= 0,
            "Un jugador suspendido no puede integrar el once inicial."
        );
    }
}

void testCpuTacticsRespectGameDifficulty() {
    Team originalCpu = makeTeam(
        "Rival de dificultad",
        "primera division",
        70, 3, 3,
        "Balanced", "Equilibrado", 700000
    );

    Team human = makeTeam(
        "Usuario de dificultad",
        "primera division",
        70, 3, 3,
        "Balanced", "Equilibrado", 700000
    );

    originalCpu.morale = 80;

    for (Player& player : originalCpu.players) {
        player.fitness = 85;
        player.injured = false;
        player.matchesSuspended = 0;
    }

    human.tactics = "Pressing";
    human.pressingIntensity = 4;
    human.defensiveLine = 2;
    human.width = 4;

    auto prepared = [&](GameDifficulty difficulty,
                        bool facingHuman,
                        const Team& source) {
        Team cpu = source;

        CareerRuntimeContext context =
            currentCareerRuntimeContext();

        context.difficulty = difficulty;

        ScopedCareerRuntimeContext scope(context);

        team_ai::adjustCpuTactics(
            cpu,
            human,
            facingHuman ? &human : nullptr
        );

        return cpu;
    };

    const Team normal = prepared(
        GameDifficulty::Normal, true, originalCpu
    );

    const Team accessible = prepared(
        GameDifficulty::Accessible, true, originalCpu
    );

    const Team challenging = prepared(
        GameDifficulty::Challenging, true, originalCpu
    );

    expect(
        accessible.pressingIntensity ==
            max(1, normal.pressingIntensity - 1),
        "Accesible debe reducir la intensidad de presion."
    );

    expect(
        accessible.tempo == max(1, normal.tempo - 1),
        "Accesible debe reducir el ritmo del rival."
    );

    expect(
        challenging.pressingIntensity ==
            min(5, normal.pressingIntensity + 1),
        "Desafiante debe aumentar la presion con buena condicion."
    );

    // La dificultad no debe desequilibrar los partidos CPU-CPU.
    const Team normalCpuCpu = prepared(
        GameDifficulty::Normal, false, originalCpu
    );

    const Team challengingCpuCpu = prepared(
        GameDifficulty::Challenging, false, originalCpu
    );

    expect(
        normalCpuCpu.tactics == challengingCpuCpu.tactics &&
        normalCpuCpu.pressingIntensity ==
            challengingCpuCpu.pressingIntensity &&
        normalCpuCpu.tempo == challengingCpuCpu.tempo &&
        normalCpuCpu.matchInstruction ==
            challengingCpuCpu.matchInstruction,
        "La dificultad no debe alterar duelos CPU contra CPU."
    );

    // Realista debe moderar la exigencia si hay cansancio.
    Team tiredCpu = originalCpu;

    for (Player& player : tiredCpu.players) {
        player.fitness = 62;
    }

    const Team tiredNormal = prepared(
        GameDifficulty::Normal, true, tiredCpu
    );

    const Team tiredRealistic = prepared(
        GameDifficulty::Realistic, true, tiredCpu
    );

    expect(
        tiredRealistic.pressingIntensity ==
            max(1, tiredNormal.pressingIntensity - 1),
        "Realista debe administrar la presion con cansancio."
    );

    // El ajuste prepartido nunca debe modificar al usuario.
    Team controlled = human;
    const Team before = controlled;

    {
        CareerRuntimeContext context =
            currentCareerRuntimeContext();

        context.difficulty = GameDifficulty::Challenging;

        ScopedCareerRuntimeContext scope(context);

        team_ai::adjustCpuTactics(
            controlled, originalCpu, &controlled
        );
    }

    expect(
        controlled.tactics == before.tactics &&
        controlled.pressingIntensity ==
            before.pressingIntensity &&
        controlled.matchInstruction ==
            before.matchInstruction,
        "La dificultad no debe modificar las tacticas humanas."
    );
}
void testTeamPersonalityProfileShapesCpuTactics() {
    Team intense = makeTeam("Presion Identitaria", "primera division", 71, 3, 3, "Balanced", "Equilibrado", 760000);
    intense.headCoachStyle = "Intensidad";
    intense.clubStyle = "Presion vertical";
    intense.transferPolicy = "Mercado de oportunidades";
    intense.youthIdentity = "Desarrollo mixto";
    intense.morale = 74;
    for (auto& player : intense.players) {
        player.fitness = 78;
        player.injured = false;
    }

    Team ordered = makeTeam("Bloque Identitario", "primera division", 71, 3, 3, "Balanced", "Equilibrado", 760000);
    ordered.headCoachStyle = "Orden";
    ordered.clubStyle = "Bloque ordenado";
    ordered.transferPolicy = "Vender antes de comprar";
    ordered.youthIdentity = "Talento local";
    ordered.morale = 66;
    for (auto& player : ordered.players) {
        player.fitness = 78;
        player.injured = false;
    }

    Team opponent = makeTeam("Rival Referencia", "primera division", 69, 4, 4, "Pressing", "Contra-presion", 740000);
    for (auto& player : opponent.players) {
        player.fitness = 76;
        player.injured = false;
    }

    team_ai::adjustCpuTactics(intense, opponent);
    team_ai::adjustCpuTactics(ordered, opponent);

    expect(intense.tactics == "Pressing" || intense.pressingIntensity >= 4,
           "Un proyecto de intensidad debe traducirse en una IA mas agresiva.");
    expect(ordered.tactics == "Defensive" || ordered.defensiveLine <= 2,
           "Un proyecto de orden debe tender a un bloque mas conservador.");
}

void testTransferEvaluationReflectsClubPersonality() {
    Career career;
    career.currentSeason = 3;

    Team academy = makeTeam("Academia Azul", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 1600000);
    academy.headCoachStyle = "Control";
    academy.clubStyle = "Control de posesion";
    academy.youthIdentity = "Cantera estructurada";
    academy.transferPolicy = "Cantera y valor futuro";
    academy.youthFacilityLevel = 4;
    academy.youthCoach = 82;
    ensureTeamIdentity(academy);

    Team contender = makeTeam("Contendiente Rojo", "primera division", 73, 4, 4, "Pressing", "Contra-presion", 2000000);
    contender.headCoachStyle = "Ofensivo";
    contender.clubStyle = "Ataque por bandas";
    contender.youthIdentity = "Plantel de mercado";
    contender.transferPolicy = "Competir por titulares hechos";
    contender.clubPrestige = 78;
    ensureTeamIdentity(contender);

    Team seller = makeTeam("Mercado Gris", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 900000);
    ensureTeamIdentity(seller);

    Player prospect = makePlayer("Proyecto Fino", "MED", 68, 87, 19, 76, 78);
    prospect.value = 380000;
    prospect.releaseClause = 760000;
    prospect.wage = 12000;
    prospect.contractWeeks = 96;
    prospect.currentForm = 58;

    Player ready = makePlayer("Titular Hecho", "DEL", 82, 83, 27, 77, 80);
    ready.value = 420000;
    ready.releaseClause = 840000;
    ready.wage = 18000;
    ready.contractWeeks = 88;
    ready.currentForm = 79;

    const ClubTransferStrategy academyStrategy = ai_transfer_manager::buildClubTransferStrategy(career, academy);
    const ClubTransferStrategy contenderStrategy = ai_transfer_manager::buildClubTransferStrategy(career, contender);

    const TransferTarget academyProspect =
        ai_transfer_manager::evaluateTarget(career, academy, seller, prospect, academyStrategy);
    const TransferTarget academyReady =
        ai_transfer_manager::evaluateTarget(career, academy, seller, ready, academyStrategy);
    const TransferTarget contenderProspect =
        ai_transfer_manager::evaluateTarget(career, contender, seller, prospect, contenderStrategy);
    const TransferTarget contenderReady =
        ai_transfer_manager::evaluateTarget(career, contender, seller, ready, contenderStrategy);

    expect(academyProspect.totalScore > academyReady.totalScore,
           "Un club formador debe priorizar el talento joven sobre el impacto corto.");
    expect(contenderReady.totalScore > contenderProspect.totalScore,
           "Un club hecho para competir ya debe valorar mas al titular listo.");
}

void testOpponentReportIncludesCompetitivePersonality() {
    Career career;
    career.allTeams.push_back(makeTeam("Mi Club", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 820000));
    career.allTeams.push_back(makeTeam("Rival con Sello", "primera division", 72, 4, 3, "Balanced", "Equilibrado", 840000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Mi Club");
    Team* rival = career.findTeamByName("Rival con Sello");
    expect(career.myTeam != nullptr && rival != nullptr, "La prueba de informe rival necesita dos clubes.");

    rival->headCoachStyle = "Intensidad";
    rival->transferPolicy = "Rearme competitivo";
    rival->clubStyle = "Ataque por bandas";
    rival->morale = 67;
    career.schedule = {{{0, 1}}};
    career.currentWeek = 1;

    const string report = buildOpponentReport(career);
    expect(report.find("DT Intensidad") != string::npos,
           "El informe rival debe exponer la personalidad del entrenador.");
    expect(report.find("mercado Competir por titulares hechos") != string::npos,
           "El informe rival debe traducir la politica de mercado a una lectura usable.");
}

void testNextOpponentPlanBuildsActionableLines() {
    Career career;
    career.allTeams.push_back(makeTeam("Plan Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 820000));
    career.allTeams.push_back(makeTeam("Plan Rival", "primera division", 72, 5, 4, "Pressing", "Contra-presion", 840000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Plan Local");
    Team* rival = career.findTeamByName("Plan Rival");
    expect(career.myTeam != nullptr && rival != nullptr, "La prueba de plan rival necesita dos clubes.");

    rival->defensiveLine = 5;
    rival->width = 4;
    rival->morale = 74;
    career.schedule = {{{0, 1}}};
    career.currentWeek = 1;

    const vector<string> plan = buildNextOpponentPlanLines(career, 5);
    const string text = joinLines(plan);
    expect(plan.size() >= 4, "El plan rival debe entregar varias lineas accionables.");
    expect(text.find("Plan Rival") != string::npos, "El plan rival debe nombrar al oponente.");
    expect(text.find("Amenaza") != string::npos, "El plan rival debe exponer la amenaza principal.");
    expect(text.find("Vulnerabilidad") != string::npos, "El plan rival debe sugerir donde atacar.");
    expect(text.find("Plan sugerido") != string::npos, "El plan rival debe recomendar una instruccion o microciclo.");
}

void testMatchPreparationPlanServiceAppliesOpponentInstruction() {
    Career career;
    career.allTeams.push_back(makeTeam("Plan Aplicado", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 920000));
    career.allTeams.push_back(makeTeam("Rival Alto", "primera division", 72, 4, 4, "Pressing", "Contra-presion", 880000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Plan Aplicado");
    Team* rival = career.findTeamByName("Rival Alto");
    expect(career.myTeam != nullptr && rival != nullptr, "La prueba de plan aplicado necesita dos clubes.");

    rival->defensiveLine = 5;
    rival->width = 4;
    rival->pressingIntensity = 3;
    career.currentWeek = 1;
    career.schedule = {{{0, 1}}};

    const ServiceResult result = applyMatchPreparationPlanService(career);
    const string messages = joinLines(result.messages);
    expect(result.ok, "El plan de partido contextual debe aplicarse.");
    expect(career.myTeam->trainingFocus == "Preparacion partido",
           "El plan aplicado debe orientar el entrenamiento a preparacion de partido.");
    expect(career.myTeam->matchInstruction == "Juego directo",
           "Ante linea defensiva alta, el plan aplicado debe sugerir juego directo.");
    expect(messages.find("Plan de partido aplicado") != string::npos &&
               messages.find("Checklist del asistente") != string::npos,
           "El servicio debe explicar el plan aplicado y anexar checklist del asistente.");
}

void testMatchPreparationMatchesPreview() {
    Career career;
    career.allTeams.push_back(makeTeam("Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado"));
    career.allTeams.push_back(makeTeam("Visita", "primera division", 72, 4, 4, "Pressing", "Contra-presion"));
    career.setActiveDivision("primera division");
    career.myTeam = &career.allTeams.front();
    career.schedule = {{{0,1}}};
    career.currentWeek = 1;
    for (auto& p : career.myTeam->players) p.fitness = 58;
    auto& rival = career.allTeams.back();
    struct Scenario { int line, width, pressure; const char* instruction; };
    for (const auto& scenario : {Scenario{5,2,5,"Juego directo"}, Scenario{3,2,4,"Por bandas"},
                                 Scenario{3,3,5,"Pausar juego"}, Scenario{2,4,2,"Contra-presion"}}) {
        rival.defensiveLine = scenario.line;
        rival.width = scenario.width;
        rival.pressingIntensity = scenario.pressure;
        career.managerStress.energy = 80;
        const auto plan = matchPreparationFor(&rival);
        expect(plan.instruction == scenario.instruction && !plan.reason.empty(), "El plan debe explicar la instruccion.");
        const auto checklist = joinLines(buildNextOpponentPlanLines(career, 4));
        expect(checklist.find("instruccion " + plan.instruction + " | entrenamiento " + plan.training) != string::npos,
               "El informe y el servicio deben coincidir incluso con fatiga acumulada.");
        const auto result = applyMatchPreparationPlanService(career);
        expect(result.ok && career.myTeam->matchInstruction == plan.instruction &&
               career.myTeam->trainingFocus == plan.training && career.managerStress.energy == 76,
               "Aplicar exactamente la preparacion anunciada y descontar cuatro puntos de energia.");
    }
    career.schedule.clear();
    career.managerStress.energy = 2;
    expect(applyMatchPreparationPlanService(career).ok && career.myTeam->matchInstruction == "Equilibrado" &&
           career.managerStress.energy == 0, "La preparacion general conserva el limite inferior de energia.");
}

void testMonthlyDevelopmentCycleImprovesStableProspects() {
    Team team = makeTeam("Cantera Pro", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 860000);
    team.youthCoach = 82;
    team.trainingFacilityLevel = 4;
    team.youthFacilityLevel = 4;
    team.performanceAnalyst = 78;
    team.assistantCoach = 76;

    vector<int> originalSkills;
    originalSkills.reserve(team.players.size());
    for (size_t i = 0; i < team.players.size(); ++i) {
        Player& player = team.players[i];
        if (i < 4) {
            player.age = 18 + static_cast<int>(i % 2);
            player.skill = 60 + static_cast<int>(i);
            player.potential = player.skill + 16;
            player.professionalism = 82;
            player.happiness = 72;
            player.matchesPlayed = 6;
            player.startsThisSeason = 4;
            player.currentForm = 68;
            player.fatigueLoad = 18;
            player.fitness = 78;
            player.developmentPlan = (i % 2 == 0) ? "Creatividad" : "Finalizacion";
            applyPositionStats(player);
            ensurePlayerProfile(player, true);
        }
        originalSkills.push_back(player.skill);
    }

    setRandomSeed(20260325);
    const development::MonthlyDevelopmentSummary summary = development::runMonthlyDevelopmentCycle(team, 20);
    resetRandomSeed();

    const bool anyImproved = any_of(team.players.begin(), team.players.end(), [&](const Player& player) {
        const ptrdiff_t index = &player - team.players.data();
        return index >= 0 && index < static_cast<ptrdiff_t>(originalSkills.size()) &&
               player.skill > originalSkills[static_cast<size_t>(index)];
    });

    expect(summary.improvedPlayers > 0 && anyImproved,
           "La progresion mensual debe empujar al menos a un prospecto estable.");
}

void testMatchCenterAddsRecommendedAdjustments() {
    Career career;
    career.lastMatchAnalysis = "Partido denso y largo.";
    career.lastMatchPlayerOfTheMatch = "Figura Test";
    career.lastMatchCenter.competitionLabel = "Liga";
    career.lastMatchCenter.opponentName = "Rival Tactico";
    career.lastMatchCenter.venueLabel = "Visita";
    career.lastMatchCenter.myGoals = 0;
    career.lastMatchCenter.oppGoals = 2;
    career.lastMatchCenter.myShots = 6;
    career.lastMatchCenter.oppShots = 15;
    career.lastMatchCenter.myShotsOnTarget = 1;
    career.lastMatchCenter.oppShotsOnTarget = 7;
    career.lastMatchCenter.myPossession = 39;
    career.lastMatchCenter.oppPossession = 61;
    career.lastMatchCenter.myExpectedGoalsTenths = 7;
    career.lastMatchCenter.oppExpectedGoalsTenths = 18;
    career.lastMatchCenter.weather = "Lluvia";
    career.lastMatchCenter.tacticalSummary = "El rival encontro la espalda.";
    career.lastMatchCenter.fatigueSummary = "El equipo llego roto al cierre.";
    career.lastMatchCenter.postMatchImpact = "Moral -4";
    career.lastMatchCenter.phaseSummaries = {"1-15: el rival rompe por fuera"};

    const MatchCenterView view = match_center_service::buildLastMatchCenter(career, 3, 3);
    expect(view.available, "El match center debe quedar disponible con snapshot cargado.");
    expect(!view.recommendationLines.empty(),
           "El match center debe devolver ajustes sugeridos cuando el partido deja problemas claros.");
    const string dump = joinLines(view.recommendationLines);
    expect(dump.find("Proteger mejor el area") != string::npos || dump.find("volumen ofensivo") != string::npos,
           "Los ajustes sugeridos deben explicar que corregir tras el partido.");
}

void testClubPrestigeUsesCanonicalTerceraDivisionIds() {
    Team terceraA = makeTeam("Prestigio A", "tercera division a", 60, 3, 3, "Balanced", "Equilibrado", 260000);
    Team terceraB = terceraA;
    terceraB.name = "Prestigio B";
    terceraB.division = "tercera division b";

    expect(teamPrestigeScore(terceraA) > teamPrestigeScore(terceraB),
           "Las divisiones canonicas de Tercera deben conservar escalones distintos de prestigio.");
}

#ifdef _WIN32
void testFootballitoWindowFrames() {
    using namespace gui_win32;
    struct WindowOwner {
        HWND handle;
        ~WindowOwner() { if (handle) DestroyWindow(handle); }
    };
    const auto createHost = [](DWORD flags) {
        return CreateWindowExW(0, L"STATIC", L"", WS_POPUP | flags, 0, 0, 920, 560,
                               nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    };
    const auto headerHeight = [](HWND window) {
        RECT r{};
        POINT origin{};
        GetWindowRect(window, &r);
        ClientToScreen(window, &origin);
        return origin.y - r.top;
    };

    WindowOwner host{createHost(WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)};
    expect(host.handle != nullptr, "Se necesita una ventana de prueba.");
    dialogs::styleMain(host.handle);
    expect(getWindowTextUtf8(host.handle) == "Chilean Footballito",
           "La barra de titulo de Windows debe usar el nombre completo del juego.");
    const auto height = headerHeight(host.handle);
    expect(height > 10 && !(GetWindowLongPtrW(host.handle, GWL_STYLE) & WS_CAPTION),
           "El juego debe reservar su propia barra de titulo.");
    const auto style = GetWindowLongPtrW(host.handle, GWL_STYLE);
    const auto setStyle = [&](LONG_PTR value) {
        SetWindowLongPtrW(host.handle, GWL_STYLE, value);
        SetWindowPos(host.handle, nullptr, 0, 0, 0, 0,
                     SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    };
    setStyle(style & ~WS_OVERLAPPEDWINDOW);
    expect(headerHeight(host.handle) == 0, "F11 debe liberar el espacio de la barra de titulo.");
    setStyle(style);
    expect(headerHeight(host.handle) == height, "La barra debe volver al salir de pantalla completa.");

    for (auto panel : {dialogs::Panel::Archive, dialogs::Panel::World, dialogs::Panel::Report}) {
        WindowOwner popup{createHost(0)};
        expect(popup.handle != nullptr, "Se necesita un panel oculto.");
        HWND button = CreateWindowExW(0, L"BUTTON", L"Cerrar", WS_CHILD | WS_VISIBLE,
                                      20, 20, 200, 32, popup.handle, nullptr, GetModuleHandleW(nullptr), nullptr);
        dialogs::styleWindow(popup.handle, panel);
        expect(headerHeight(popup.handle) > 20 && GetWindowTextLengthW(popup.handle) > 0 &&
                   !(GetWindowLongPtrW(popup.handle, GWL_STYLE) & WS_CAPTION),
               "Los historiales e informes deben mostrar un titulo propio.");
        expect(button && (GetWindowLongPtrW(button, GWL_STYLE) & BS_TYPEMASK) == BS_OWNERDRAW &&
                   (GetWindowLongPtrW(button, GWL_STYLE) & WS_TABSTOP),
               "El boton debe usar el estilo del juego y aceptar el teclado.");
        RECT r{};
        GetWindowRect(popup.handle, &r);
        const int y = r.top + headerHeight(popup.handle) / 2;
        const int x = r.right - headerHeight(popup.handle) / 2;
        expect(SendMessageW(popup.handle, WM_NCHITTEST, 0, MAKELPARAM(x, y)) == HTCLOSE,
               "El aspa de cierre debe responder con la escala del monitor.");
    }
}

void testMatchViewLayout() {
    using namespace gui_win32::match_ui;
    for (const auto& client : {RECT{0,0,800,558}, RECT{0,0,1022,728}, RECT{0,0,1364,728}, RECT{0,0,1918,1040}}) {
        for (int dpi : {96, 120, 144, 192}) {
            const auto ui = layout(client, dpi);
            expect(ui.broadcast.top > 0 && ui.broadcast.bottom < ui.formation.top &&
                   ui.formation.bottom < ui.tactics.top &&
                   ui.tactics.bottom < ui.instructions.top && ui.instructions.bottom < ui.actions.top &&
                   ui.changes.bottom < ui.actions.top && ui.actions.bottom < ui.hint.top &&
                   ui.hint.bottom <= client.bottom, "Los paneles del partido deben quedar separados.");
            expect(ui.broadcast.bottom - ui.broadcast.top >= MulDiv(294, ui.dpi, 96),
                   "La cancha debe seguir disponible al aumentar la escala de Windows.");
            for (auto line : {ui.formation, ui.tactics, ui.instructions, ui.actions}) {
                const int count = line.top == ui.actions.top ? 4 : 5;
                for (int i = 0; i < count; ++i) {
                    const auto r = slot(line, i, count);
                    expect(r.left >= line.left && r.right <= line.right && r.bottom > r.top && r.right > r.left &&
                           (i == 0 || slot(line, i-1, count).right < r.left),
                           "Las opciones tácticas deben tener zonas de clic separadas.");
                }
            }
        }
    }
}

void testMatchViewSubstitutes() {
    using namespace gui_win32;
    struct Host {
        HWND window;
        HDC dc;
        ~Host() { if (dc) DeleteDC(dc); if (window) DestroyWindow(window); }
    } host{CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1022, 728,
                           nullptr, nullptr, GetModuleHandleW(nullptr), nullptr), CreateCompatibleDC(nullptr)};
    expect(host.window && host.dc, "Se necesita un lienzo oculto para las sustituciones.");
    AppState state;
    state.window = host.window;
    state.dpi = 120;
    state.career.allTeams.push_back(makeTeam("Local", "primera division", 72, 3, 3, "Balanced", "Equilibrado"));
    state.career.myTeam = &state.career.allTeams.front();
    state.simulationProgressActive = true;
    state.simulationProgressPhase = "EN VIVO | 62' | Local 1 - 0 Visita";
    auto& match = state.matchCenter;
    match.live = match.paused = match.substitutionPanelOpen = true;
    match.activeXi = state.career.myTeam->getStartingXIIndices();
    match.availableBench = state.career.myTeam->getBenchIndices(7);
    paintWindowChrome(state, host.dc);
    expect(match.substitutionOutRects.size() == 11 && !match.availableBench.empty() &&
           match.substitutionInRects.size() == match.availableBench.size(),
           "A 125% de escala deben estar los once titulares y toda la banca.");
    for (const auto& rows : {match.substitutionOutRects, match.substitutionInRects}) {
        LONG previous = match.substitutionPanelRect.top;
        for (const auto& r : rows) {
            expect(r.top > previous && !IsRectEmpty(&r) && r.bottom < match.substitutionPanelRect.bottom &&
                   r.bottom < match.continueRect.top, "Cada jugador debe conservar su propia zona de clic.");
            previous = r.bottom;
        }
    }
    match.activeXi[2] = -1;
    paintWindowChrome(state, host.dc);
    expect(IsRectEmpty(&match.substitutionOutRects.at(2)) && !IsRectEmpty(&match.substitutionOutRects.at(10)),
           "Una posición vacía no debe desplazar los índices de los demás jugadores.");
}

void testMatchViewInstructions() {
    using namespace gui_win32::match_ui;
    const array<string, 5> expected{"Bloque bajo", "Equilibrado", "Por bandas", "Contra-presion", "Juego directo"};
    for (size_t i = 0; i < tactics.size(); ++i) {
        const auto slots = instructionSlots(tactics[i]);
        set<string> choices;
        for (auto index : slots) choices.insert(instructions.at(index));
        expect(choices.size() == 5 && choices.count(expected[i]),
               "Cada mentalidad debe ofrecer cinco instrucciones distintas e incluir la predeterminada.");
    }
}

void testMatchViewReplay() {
    using namespace footballito_match_modern_1454q5;
    using namespace footballito_match_presentation_1454q14e;
    Cache cache;
    ViewData view;
    view.homeTeam = "CSD Colo-Colo";
    view.awayTeam = "Visita";
    view.phase = "EN VIVO | 89' | CSD Colo-Colo 1 - 1 Visita";
    view.detail = "Posesion 51%-49% | Tiros 5-3";
    present(cache, view, false, 0, 89, 200);
    const string goal = "EN VIVO | 90+2' | CSD Colo-Colo 2 - 1 Visita";
    view.phase = goal;
    view.detail = "Posesion 51%-49% | Tiros 6-3";
    view.events = {"90' Gol del local"};
    present(cache, view, true, 90, 90, 201);
    expect(scoreFromPhase(view.phase) == "1 - 1" && statSegment(view.detail, "Tiros") == "5-3" &&
           view.events.size() == 1 && view.events.front().find("Gol") == string::npos &&
           clockLabel(view).find(L"Jugada") != wstring::npos,
           "Durante la jugada se retienen el marcador, los tiros y el comentario del gol.");
    view.phase = goal;
    present(cache, view, false, 0, 90, 250);
    expect(scoreFromPhase(view.phase) == "2 - 1" && clockLabel(view) == L"90+2′",
           "El desenlace debe mostrar el gol y el tiempo añadido.");
}

void testScrollKeepsPartialPanelsVisible() {
    using namespace gui_win32;
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES};
    expect(InitCommonControlsEx(&controls) != FALSE, "No se pudo inicializar la tabla de Cantera.");
    // La ventana queda oculta. Solo interesan las posiciones y regiones de Win32.
    struct WindowOwner {
        HWND handle;
        ~WindowOwner() { if (handle) DestroyWindow(handle); }
    } host{CreateWindowExW(0, L"STATIC", L"", WS_POPUP | WS_VSCROLL, 0, 0, 1600, 760,
                            nullptr, nullptr, GetModuleHandleW(nullptr), nullptr)};
    expect(host.handle != nullptr, "Se necesita una ventana para medir el recorte.");

    AppState state;
    state.window = host.handle;
    state.dpi = 96;
    state.summaryEdit = CreateWindowExW(0, L"EDIT", L"Informe", WS_CHILD | WS_VISIBLE | ES_MULTILINE,
                                        0, 0, 1, 1, state.window, nullptr, GetModuleHandleW(nullptr), nullptr);
    state.squadList = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT,
                                      0, 0, 1, 1, state.window, nullptr, GetModuleHandleW(nullptr), nullptr);
    expect(state.summaryEdit && state.squadList, "No se pudieron crear los controles de prueba.");

    for (GuiPage page : {GuiPage::Squad, GuiPage::Tactics, GuiPage::Calendar, GuiPage::League,
                         GuiPage::Transfers, GuiPage::Finances, GuiPage::Youth, GuiPage::Board, GuiPage::News}) {
        state.currentPage = page;
        state.pageScrollY = 0;
        layoutWindow(state);
        // En Cantera, la lista es el primer control desplazable bajo los indicadores.
        HWND control = page == GuiPage::Youth ? state.squadList : state.summaryEdit;
        const auto& panel = page == GuiPage::Youth ? state.layout.secondaryPanel : state.layout.summaryPanel;
        const RECT start = panel.body;
        const RECT viewport = state.layout.scrollViewport;
        // Un control puede pintarse en WM_WINDOWPOSCHANGED, antes de terminar el layout.
        struct ClipTrace { LONG top; bool crossed; bool leaked; } trace{viewport.top, false, false};
        SUBCLASSPROC observe = [](HWND control, UINT msg, WPARAM wp, LPARAM lp,
                                 UINT_PTR, DWORD_PTR data) -> LRESULT {
            if (msg == WM_WINDOWPOSCHANGED) {
                auto& clip = *reinterpret_cast<ClipTrace*>(data);
                const RECT box = childRectOnParent(control, GetParent(control));
                if (box.top < clip.top && box.bottom > clip.top) {
                    clip.crossed = true;
                    RECT region{};
                    const int kind = GetWindowRgnBox(control, &region);
                    if (kind == ERROR || (kind != NULLREGION && box.top + region.top < clip.top)) {
                        clip.leaked = true;
                    }
                }
            }
            return DefSubclassProc(control, msg, wp, lp);
        };
        expect(SetWindowSubclass(control, observe, 1, reinterpret_cast<DWORD_PTR>(&trace)) != FALSE,
               "No se pudo observar el movimiento del panel.");
        state.pageScrollY = static_cast<int>(start.top - viewport.top) + 20;
        layoutWindow(state, true);
        RemoveWindowSubclass(control, observe, 1);
        expect(trace.crossed && !trace.leaked,
               pageTitleFor(page) + " debe recortar el panel antes de que pueda pintar sobre los botones.");

        RECT region{};
        const int kind = GetWindowRgnBox(control, &region);
        RECT bounds = childRectOnParent(control, state.window);
        OffsetRect(&region, bounds.left, bounds.top);
        RECT expected{};
        IntersectRect(&expected, &panel.body, &viewport);
        expect(kind == SIMPLEREGION && !IsRectEmpty(&expected) && EqualRect(&region, &expected),
               pageTitleFor(page) + " debe mantener visible el resto del panel al cruzar el borde superior.");

        state.pageScrollY = 0;
        layoutWindow(state, true);
        bounds = childRectOnParent(control, state.window);
        expect(EqualRect(&bounds, &start) && GetWindowRgnBox(control, &region) == ERROR,
               pageTitleFor(page) + " debe recuperar el panel completo al volver arriba.");
    }
}

void testTacticsScrollKeepsComboSizes() {
    using namespace gui_win32;
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES};
    expect(InitCommonControlsEx(&controls) != FALSE, "No se pudieron inicializar las tablas de Windows.");
    int resizeCount = 0;
    // El layout consulta IsWindowVisible. Mantener la ventana fuera del escritorio
    // y sin foco para ejercitar los selectores reales de Windows.
    struct WindowOwner {
        HWND handle;
        ~WindowOwner() { if (handle) DestroyWindow(handle); }
    } host{CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"",
                           WS_POPUP | WS_VSCROLL | WS_CLIPCHILDREN, -30000, -30000, 1366, 768,
                           nullptr, nullptr, GetModuleHandleW(nullptr), nullptr)};
    expect(host.handle != nullptr, "No se pudo crear la ventana de Tacticas.");
    AppState state;
    state.window = host.handle;
    state.dpi = 120;
    state.currentPage = GuiPage::Tactics;
    state.career.allTeams.emplace_back();
    state.career.myTeam = &state.career.allTeams.front();
    auto combo = [&]() {
        return CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                               0, 0, 100, 240, state.window, nullptr, GetModuleHandleW(nullptr), nullptr);
    };
    state.tacticFormationCombo = combo();
    state.tacticLineupSlotCombo = combo();
    state.squadList = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT,
                                      0, 0, 100, 150, state.window, nullptr, GetModuleHandleW(nullptr), nullptr);
    expect(state.tacticFormationCombo && state.tacticLineupSlotCombo && state.squadList,
           "Se necesitan los dos selectores y la tabla de la convocatoria.");
    ShowWindow(state.window, SW_SHOWNOACTIVATE);
    layoutWindow(state);
    SUBCLASSPROC observe = [](HWND control, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data) -> LRESULT {
        if (msg == WM_SIZE) ++*reinterpret_cast<int*>(data);
        return DefSubclassProc(control, msg, wp, lp);
    };
    for (HWND control : {state.tacticFormationCombo, state.tacticLineupSlotCombo}) {
        expect(SetWindowSubclass(control, observe, 1, reinterpret_cast<DWORD_PTR>(&resizeCount)) != FALSE,
               "No se pudo observar el selector tactico.");
    }
    auto inViewport = [&](HWND control) {
        RECT bounds = childRectOnParent(control, state.window), visible{};
        return IntersectRect(&visible, &bounds, &state.layout.scrollViewport) != FALSE;
    };
    bool sawFormation = false, sawSlot = false;
    for (int y = 0; y <= state.maxPageScrollY; y += 47) {
        state.pageScrollY = y;
        layoutWindow(state, true);
        sawFormation |= inViewport(state.tacticFormationCombo);
        sawSlot |= inViewport(state.tacticLineupSlotCombo);
    }
    state.pageScrollY = 0;
    layoutWindow(state, true);
    RemoveWindowSubclass(state.tacticFormationCombo, observe, 1);
    RemoveWindowSubclass(state.tacticLineupSlotCombo, observe, 1);
    expect(sawFormation && sawSlot, "Ambos selectores deben pasar por la zona visible.");
    expect(resizeCount == 0, "Desplazar Tacticas solo debe mover los selectores.");
}

void testCompactCareerAndPinnedHeaders() {
    using namespace gui_win32;
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES};
    expect(InitCommonControlsEx(&controls) != FALSE, "No se pudieron inicializar las tablas de Windows.");
    struct WindowOwner {
        HWND handle;
        ~WindowOwner() { if (handle) DestroyWindow(handle); }
    } host{CreateWindowExW(0, L"STATIC", L"", WS_POPUP | WS_VSCROLL, 0, 0, 1600, 900,
                            nullptr, nullptr, GetModuleHandleW(nullptr), nullptr)};
    expect(host.handle != nullptr, "Se necesita una ventana para medir la cabecera.");

    AppState state;
    state.window = host.handle;
    state.currentPage = GuiPage::League;
    state.career.allTeams.push_back(makeTeam("Club Prueba", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 850000));
    state.career.myTeam = &state.career.allTeams.front();
    state.tableList = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT,
                                      0, 0, 300, 200, state.window, nullptr, GetModuleHandleW(nullptr), nullptr);
    HWND title = ListView_GetHeader(state.tableList);
    expect(title != nullptr, "La tabla de Liga necesita un encabezado nativo.");

    state.settings.visualProfile = VisualProfile::Broadcast;
    layoutWindow(state);
    const int normalTop = state.layout.scrollViewport.top;
    state.settings.visualProfile = VisualProfile::Compact;
    layoutWindow(state);
    expect(state.layout.scrollViewport.top < normalTop, "Compacto debe dejar mas espacio a la tabla.");
    state.settings.visualProfile = VisualProfile::Broadcast;
    MoveWindow(state.window, 0, 0, 1100, 640, FALSE);
    layoutWindow(state);
    const RECT viewport = state.layout.scrollViewport;
    expect(viewport.top < normalTop, "Una ventana chica debe activar la cabecera reducida.");
    state.pageScrollY = static_cast<int>(state.layout.primaryPanel.body.top - viewport.top) + 45;
    layoutWindow(state, true);
    expect(childRectOnParent(state.tableList, state.window).top < viewport.top &&
               std::abs(childRectOnParent(title, state.window).top - viewport.top) <= 1,
           "Los titulos deben quedar en el borde visible al desplazar Liga.");
    state.pageScrollY = 0;
    layoutWindow(state, true);
    expect(childRectOnParent(title, state.tableList).top == 0,
           "Al volver arriba, el encabezado debe regresar a la tabla.");
}

void testNewCareerFormUsesOfficialCatalog() {
    using namespace gui_win32;
    struct WindowOwner {
        HWND handle;
        ~WindowOwner() { if (handle) DestroyWindow(handle); }
    } host{CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1366, 768,
                           nullptr, nullptr, GetModuleHandleW(nullptr), nullptr)};
    expect(host.handle != nullptr, "Se necesita una ventana para medir el formulario.");
    AppState state;
    state.window = host.handle;
    state.dpi = 120;
    const auto control = [&](LPCWSTR type) {
        return CreateWindowExW(0, type, L"", WS_CHILD, 0, 0, 100, 28,
                               state.window, nullptr, GetModuleHandleW(nullptr), nullptr);
    };
    state.managerEdit = control(L"EDIT");
    state.newCareerButton = control(L"BUTTON");
    expect(state.managerEdit && state.newCareerButton, "No se pudieron crear los campos de prueba.");
    SetWindowTextW(state.managerEdit, L"Nombre anterior");
    state.currentPage = GuiPage::MainMenu;
    state.career.allTeams.push_back(makeTeam("Club activo", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 850000));
    state.career.myTeam = &state.career.allTeams.front();
    state.career.managerName = "Manager activo";
    state.newCareerCatalog.divisions.push_back({"primera b", "", "Primera B"});
    state.newCareerCatalog.allTeams.push_back(makeTeam("Club nuevo", "primera b", 66, 2, 3, "Balanced", "Equilibrado", 490000));
    state.gameSetup.manager = "Nombre anterior";
    state.gameSetup.club = "Club activo";
    state.gameSetup.division = "primera division";
    state.gameSetup.ready = true;
    setCurrentPage(state, GuiPage::NewCareer);
    expect(!state.gameSetup.ready && state.gameSetup.currentStep == 1 &&
               state.gameSetup.manager.empty() && state.gameSetup.division.empty() && state.gameSetup.club.empty(),
           "Al abrir Nueva carrera debe aparecer un formulario limpio.");
    const RECT start = childRectOnParent(state.newCareerButton, state.window);
    expect(start.top >= state.layout.summaryPanel.outer.bottom && start.bottom <= 768 &&
               start.bottom > start.top && GetWindowTextLengthW(state.managerEdit) == 0,
           "Los botones deben caber bajo la vista previa a 1366x768 y escala de 125 por ciento.");
    set_division(state, "primera b");
    expect(state.gameSetup.currentStep == 2, "La division debe habilitar la seleccion de club.");
    set_club(state, "Club nuevo");
    expect(!state.gameSetup.ready && state.currentModel.summary.content.find("Club nuevo") != string::npos,
           "La vista previa debe usar el club del catalogo oficial, incluso si hay otra carrera.");
    set_manager(state, "Nuevo manager");
    expect(state.gameSetup.ready && state.currentModel.summary.content.find("Nuevo manager") != string::npos,
           "La vista previa debe responder al cambio de manager.");
    set_manager(state, "   ");
    expect(!state.gameSetup.ready, "Borrar el nombre debe volver a bloquear el inicio.");
    expect(state.career.managerName == "Manager activo" && state.career.myTeam->name == "Club activo",
           "Preparar otra carrera no debe cambiar la que esta activa.");
}

void testCareerTabMemory() {
    using namespace gui_win32;
    AppState state;
    state.career.allTeams.push_back(makeTeam("Club Prueba", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 850000));
    state.career.allTeams.push_back(makeTeam("Club Rival", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 620000));
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Club Prueba");
    state.currentPage = GuiPage::Finances;
    state.currentFilter = "Salarios";
    state.pageScrollY = 42;
    setCurrentPage(state, GuiPage::League);
    expect(state.currentFilter == "Grupo actual" && state.pageScrollY == 0,
           "Una seccion nueva debe abrirse con su propio filtro y desde arriba.");
    state.currentFilter = "Tabla general";
    state.pageScrollY = 90;
    setCurrentPage(state, GuiPage::Finances);
    expect(state.currentFilter == "Salarios" && state.pageScrollY == 42,
           "Al volver a Finanzas deben recuperarse tanto el filtro como el desplazamiento.");
    setCurrentPage(state, GuiPage::League, "Grupo actual");
    expect(state.currentFilter == "Grupo actual" && state.pageScrollY == 0,
           "Un acceso directo debe respetar el destino solicitado.");
    resetCareerNavigation(state);
    expect(state.pagePositions.empty() && state.pageScrollY == 0 && state.currentFilter == "Todo",
           "Las posiciones no deben pasar a otra carrera.");
}

void testClubPageNavigationAndStyle() {
    using namespace gui_win32;
    const struct {
        int control;
        GuiPage page;
        const char* title;
    } sections[] = {
        {IDC_PAGE_SQUAD_BUTTON, GuiPage::Squad, "Plantilla"},
        {IDC_PAGE_TACTICS_BUTTON, GuiPage::Tactics, "Tacticas"},
        {IDC_PAGE_CALENDAR_BUTTON, GuiPage::Calendar, "Calendario"},
        {IDC_PAGE_LEAGUE_BUTTON, GuiPage::League, "Liga"},
        {IDC_PAGE_TRANSFERS_BUTTON, GuiPage::Transfers, "Fichajes"},
        {IDC_PAGE_FINANCES_BUTTON, GuiPage::Finances, "Finanzas"},
        {IDC_PAGE_YOUTH_BUTTON, GuiPage::Youth, "Cantera"},
        {IDC_PAGE_BOARD_BUTTON, GuiPage::Board, "Directiva"},
        {IDC_PAGE_NEWS_BUTTON, GuiPage::News, "Noticias"}
    };
    for (const auto& section : sections) {
        const GuiPage page = pageForControlId(section.control);
        expect(isPageButtonId(section.control) && page == section.page &&
                   usesClubPageStyle(page) && pageTitleFor(page) == section.title,
               string("El boton, el estilo y la cabecera deben coincidir en ") + section.title);
    }
    expect(isCareerPage(GuiPage::Dashboard) && !usesClubPageStyle(GuiPage::Dashboard),
           "Inicio comparte las tablas de la carrera y conserva su cabecera.");
    for (GuiPage page : {GuiPage::MainMenu, GuiPage::Settings, GuiPage::Credits,
                         GuiPage::Saves, GuiPage::NewCareer}) {
        expect(!isCareerPage(page) && !usesClubPageStyle(page),
               "Los menus y la creacion de carrera deben conservar su estilo.");
    }
}

void testManagementViewFiltersChangeVisibleContent() {
    gui_win32::AppState state;
    state.currentPage = gui_win32::GuiPage::Finances;
    state.career.allTeams.push_back(makeTeam("Filtro Club", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 850000));
    state.career.allTeams.push_back(makeTeam("Filtro Rival", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 620000));
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Filtro Club");
    expect(state.career.myTeam != nullptr, "La prueba de filtros GUI necesita club usuario.");

    Team& team = *state.career.myTeam;
    team.players[0].contractWeeks = 8;
    team.players[0].wantsToLeave = true;
    team.headCoachTenureWeeks = 18;
    state.career.boardMonthlyObjective = "Entrar al top 3";
    state.career.boardMonthlyTarget = 3;
    state.career.boardMonthlyProgress = 1;
    state.career.boardWarningWeeks = 2;
    state.career.history.push_back({3, "primera division", "Filtro Club", 5, "Campeon Historico", "Ascenso", "Descenso", "Nota de temporada"});

    state.currentFilter = "Salarios";
    const gui_win32::GuiPageModel salaryFinance = gui_win32::buildFinancesModel(state);
    expect(salaryFinance.primary.title == "SalaryTable",
           "El filtro Salarios debe llevar la tabla salarial al panel principal.");

    state.currentFilter = "Infraestructura";
    const gui_win32::GuiPageModel infraFinance = gui_win32::buildFinancesModel(state);
    expect(infraFinance.primary.title == "Infrastructure",
           "El filtro Infraestructura debe priorizar instalaciones y staff.");

    state.currentPage = gui_win32::GuiPage::Board;
    state.currentFilter = "Historial";
    const gui_win32::GuiPageModel boardHistory = gui_win32::buildBoardModel(state);
    expect(boardHistory.primary.title == "CoachHistory",
           "El filtro Historial debe mover el historial al panel principal.");

    state.currentPage = gui_win32::GuiPage::Tactics;
    state.currentFilter = "Presion alta";
    const gui_win32::GuiPageModel pressModel = gui_win32::buildTacticsModel(state);
    state.currentFilter = "Bloque bajo";
    const gui_win32::GuiPageModel blockModel = gui_win32::buildTacticsModel(state);
    expect(pressModel.infoLine != blockModel.infoLine,
           "Los filtros tacticos deben cambiar el enfoque visible de la pagina.");
    string tacticalRows;
    for (const auto& row : pressModel.primary.rows) {
        for (const auto& cell : row) tacticalRows += cell + "\n";
    }
    string tacticalXi;
    for (const auto& row : pressModel.secondary.rows) {
        for (const auto& cell : row) tacticalXi += cell + "\n";
    }
    expect(pressModel.summary.content.find("Familiaridad tactica") != string::npos,
           "La vista de tacticas debe exponer familiaridad tactica en el resumen.");
    expect(tacticalRows.find("Riesgo plan") != string::npos &&
               tacticalRows.find("Balance roles") != string::npos,
           "El tablero tactico debe mostrar riesgo del plan y balance de roles.");
    expect(pressModel.secondary.columns.size() >= 7 &&
               (tacticalXi.find("Encaje") != string::npos ||
                tacticalXi.find("Ajuste") != string::npos ||
                tacticalXi.find("Riesgo de rol") != string::npos),
           "El once inicial debe mostrar rol y encaje tactico por jugador.");
    expect(pressModel.detail.content.find("Lectura de familiaridad") != string::npos,
           "El detalle tactico debe explicar familiaridad, riesgo y recomendacion.");
    expect(pressModel.detail.content.find("Mapa tactico") != string::npos &&
               pressModel.detail.content.find("DEL:") != string::npos &&
               pressModel.detail.content.find("ARQ:") != string::npos,
           "El detalle tactico debe incluir una cancha textual con lineas del XI.");
}

void testCalendarModelShowsMatchPreparationPreview() {
    // FOOTBALLITO_CALENDAR_FULL_PHASE_CLUB_1454I6
    {
        gui_win32::AppState fullPhase;
        fullPhase.currentPage = gui_win32::GuiPage::Calendar;
        fullPhase.currentFilter = "Toda la fase";
        fullPhase.career.allTeams.push_back(
            makeTeam("Fase Local", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 850000));
        fullPhase.career.allTeams.push_back(
            makeTeam("Fase Visitante", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 850000));
        fullPhase.career.setActiveDivision("primera division");
        fullPhase.career.myTeam =
            fullPhase.career.findTeamByName("Fase Local");
        fullPhase.career.currentWeek = 1;
        enterLeagueOpeningDay(fullPhase.career);
        fullPhase.career.schedule.clear();
        fullPhase.career.schedule.resize(26);
        for (auto& week : fullPhase.career.schedule) {
            week.push_back({0, 1});
        }
        expect(fullPhase.career.myTeam != nullptr,
               "La regresion de fase completa requiere un club.");
        const auto entire = gui_win32::buildCalendarModel(fullPhase);
        expect(entire.primary.rows.size() == 26,
               "Toda la fase debe mostrar los 26 encuentros restantes.");
        fullPhase.currentFilter = "Proximos 10";
        expect(gui_win32::buildCalendarModel(fullPhase).primary.rows.size() == 10,
               "Proximos 10 debe seguir limitado a diez encuentros.");
        fullPhase.currentFilter = "Proximos 5";
        expect(gui_win32::buildCalendarModel(fullPhase).primary.rows.size() == 5,
               "Proximos 5 debe seguir limitado a cinco encuentros.");
    }
    gui_win32::AppState state;
    state.currentPage = gui_win32::GuiPage::Calendar;
    state.currentFilter = "Proximos 5";
    state.career.allTeams.push_back(makeTeam("Calendario Club", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 850000));
    state.career.allTeams.push_back(makeTeam("Calendario Rival", "primera division", 73, 5, 4, "Pressing", "Contra-presion", 900000));
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Calendario Club");
    expect(state.career.myTeam != nullptr, "La prueba de calendario necesita club usuario.");
    state.career.currentWeek = 1;
    state.career.schedule = {{{1, 0}}, {{0, 1}}, {{0, 1}}};
    enterLeagueOpeningDay(state.career);
    state.career.myTeam->players[0].fitness = 55;
    state.career.myTeam->players[1].fatigueLoad = 65;
    state.career.myTeam->players[2].fatigueLoad = 68;

    const gui_win32::GuiPageModel model = gui_win32::buildCalendarModel(state);
    string rows;
    for (const auto& row : model.secondary.rows) {
        for (const auto& cell : row) rows += cell + "\n";
    }

    expect(model.primary.title == "FixtureListView",
           "Calendario debe conservar la lista de partidos como panel principal.");
    expect(model.secondary.title == "Preparación del partido",
           "Calendario debe priorizar la preparacion del proximo partido.");
    expect(model.summary.content.find("Previa:") != string::npos &&
               model.summary.content.find("Foco sugerido") != string::npos,
           "El resumen de calendario debe mostrar previa y foco sugerido.");
    expect(rows.find("Riesgo de fecha") != string::npos &&
               rows.find("Foco semanal") != string::npos &&
               rows.find("Calendario Rival") != string::npos,
           "El panel de preparacion debe mostrar rival, riesgo y foco semanal.");
    expect(model.detail.content.find("Previa del partido") != string::npos &&
               model.detail.content.find("Informe rival") != string::npos &&
               model.detail.content.find("Checklist previo") != string::npos,
           "El detalle del calendario debe incluir informe rival y checklist previo.");
    // FOOTBALLITO_STADIUM_TEST_1267
    // Comprobar que el recinto siempre corresponde al club local.
    gui_win32::AppState stadiumState;
    stadiumState.currentPage = gui_win32::GuiPage::Calendar;
    stadiumState.currentFilter = "Proximos 5";

    Career& stadiumCareer = stadiumState.career;

    stadiumCareer.allTeams.push_back(
        makeTeam("CD Universidad Católica", "primera division",
                 72, 3, 3, "Balanced", "Equilibrado", 850000)
    );

    stadiumCareer.allTeams.push_back(
        makeTeam("CSD Colo-Colo", "primera division",
                 75, 3, 3, "Balanced", "Equilibrado", 900000)
    );

    stadiumCareer.allTeams.push_back(
        makeTeam("Coquimbo Unido", "primera division",
                 70, 3, 3, "Balanced", "Equilibrado", 800000)
    );

    // FOOTBALLITO_STADIUM_TEST_1271
    // Cobreloa ascendio desde Primera B.
    stadiumCareer.allTeams.push_back(
        makeTeam("CD Cobreloa", "primera division",
                 71, 3, 3, "Balanced", "Equilibrado", 840000)
    );

    stadiumCareer.setActiveDivision("primera division");
    stadiumCareer.myTeam =
        stadiumCareer.findTeamByName("CD Universidad Católica");

    stadiumCareer.currentWeek = 1;
    enterLeagueOpeningDay(stadiumCareer);
    stadiumCareer.schedule = {
        {{0, 1}},
        {{1, 0}},
        {{2, 0}},
        {{3, 0}}
    };

    expect(
        stadiumCareer.myTeam != nullptr,
        "La prueba de estadios requiere Universidad Catolica."
    );

    const gui_win32::GuiPageModel stadiumModel =
        gui_win32::buildCalendarModel(stadiumState);

    expect(
        stadiumModel.primary.columns.size() == 5 &&
        stadiumModel.primary.columns[3].first == L"Estadio",
        "El calendario debe tener una columna Estadio."
    );

    expect(
        stadiumModel.primary.rows.size() == 4,
        "Deben existir cuatro partidos para comprobar sedes."
    );

    if (stadiumModel.primary.rows.size() == 4) {
        expect(
            stadiumModel.primary.rows[0][3] == "Claro Arena",
            "Universidad Catolica local debe jugar en Claro Arena."
        );

        expect(
            stadiumModel.primary.rows[1][3] ==
                "Estadio Monumental David Arellano",
            "Colo-Colo local debe determinar el estadio visitante."
        );

        expect(
            stadiumModel.primary.rows[2][3] ==
                "Estadio Municipal Francisco Sánchez Rumoroso",
            "Los nombres largos de estadios deben conservarse completos."
        );

        expect(
            stadiumModel.primary.rows[3][3] ==
                "Estadio Zorros del Desierto",
            "Cobreloa ascendido debe conservar su estadio de Primera B."
        );
    }

}

void testPreseasonCalendarAndOpponent() {
    using namespace footballito_calendar;
    gui_win32::AppState state;
    preparePreseason(state.career);
    state.currentPage = gui_win32::GuiPage::Calendar;
    state.currentFilter = "Proximos 5";
    const auto upcoming = gui_win32::buildCalendarModel(state);
    const auto& rows = upcoming.primary.rows;
    expect(rows.size() == 5 && rows[0][0].find("Sáb 10/01/2026 ") == 0 && rows[0][1] == "Amistoso" &&
           rows[1][0].find("Sáb 17/01/2026 ") == 0 && rows[2][0].find("Sáb 24/01/2026 ") == 0 &&
           rows[3][0].find("J1 ") == 0 && rows[3][0].find("01/01/2026") == string::npos,
           "Los amistosos deben preceder al debut oficial.");
    expect(gui_win32::buildOpponentPreview(state.career).date == rows[0][0] &&
           upcoming.summary.content.find("Pretemporada") != string::npos,
           "La previa y el calendario deben mostrar el mismo amistoso.");
    state.career.currentDate = {2026, 1, 10};
    state.career.currentDay = 6;
    expect(string(advanceButtonLabel(state.career)) == "Jugar amistoso" &&
           playScheduledCareerMatchService(state.career).ok &&
           string(advanceButtonLabel(state.career)) == "Avanzar día", "Debe cambiar el boton tras el amistoso.");
    state.currentFilter = "Esta jornada";
    const auto played = gui_win32::buildCalendarModel(state);
    expect(played.primary.rows.size() == 3 && played.primary.rows[0][1].find(" - ") != string::npos &&
           played.primary.rows[1][1] == "Pendiente", "El filtro debe conservar el marcador del amistoso.");
    state.career.currentDate = {2026, 1, 25};
    state.career.currentDay = 7;
    const auto official = gui_win32::buildOpponentPreview(state.career);
    expect(official.date == rows[3][0].substr(3) && !canPlayManagedMatchToday(state.career),
           "El domingo anterior a la liga debe aparecer el debut oficial sin adelantarlo.");
}

void testCalendarCurrentRoundResults() {
    gui_win32::AppState state;
    prepareDistributedLeagueWeek(state.career);
    state.currentPage = gui_win32::GuiPage::Calendar;
    state.currentFilter = "Esta jornada";
    expect(simulateCareerDayService(state.career).ok, "Debe avanzar hasta el martes.");
    const auto model = gui_win32::buildCalendarModel(state);
    const auto& rows = model.primary.rows;
    expect(model.summary.content.find("1 de 7 partidos disputados") != string::npos &&
           model.summary.content.find("Pendientes hoy: 1") != string::npos &&
           rows.size() == 7 && rows[0][0].find("J2 Lun 02/02/2026 ") == 0 &&
           rows[0][1].find(" - ") != string::npos && rows[1][1] == "Hoy" &&
           rows[2][1] == "Pendiente" && rows[6][0].find("J2 Dom 08/02/2026 ") == 0,
           "Esta jornada debe separar resultados, partidos de hoy y pendientes.");
    state.currentFilter = "Proximos 5";
    const auto upcoming = gui_win32::buildCalendarModel(state);
    expect(upcoming.primary.rows[0][0].find("J2 Jue 05/02/2026 ") == 0 &&
           upcoming.primary.rows[0][0] == "J2 " + gui_win32::buildOpponentPreview(state.career).date,
           "Los proximos partidos deben usar la fecha del equipo.");
}

void testCalendarModelShowsUnemployedDivisionFixtures() {
    gui_win32::AppState state;
    state.currentPage = gui_win32::GuiPage::Calendar;
    state.currentFilter = "Proximos 5";

    Career& career = state.career;
    career.currentSeason = 2;
    career.currentWeek = 1;
    career.currentDate =
        footballito_calendar::Date{2026, 1, 30};
    career.managerName = "DT Calendario Laboral Ficticio";
    career.managerReputation = 65;

    const string divisionId = "primera division";

    for (int i = 0; i < 4; ++i) {
        career.allTeams.push_back(
            makeTeam(
                "Calendario Laboral " + to_string(i + 1),
                divisionId,
                70 - i,
                3, 3,
                "Balanced", "Equilibrado",
                600000
            )
        );
    }

    career.setActiveDivision(divisionId);
    career.myTeam =
        career.findTeamByName("Calendario Laboral 1");

    expect(
        career.myTeam != nullptr &&
        career.getActiveTeamCount() == 4,
        "La prueba necesita cuatro clubes ficticios."
    );

    if (!career.myTeam ||
        career.getActiveTeamCount() != 4) {
        return;
    }

    career.syncActiveHumanManager();

    career.schedule = {
        {{0, 1}, {2, 3}},
        {{0, 2}, {1, 3}},
        {{0, 3}, {1, 2}}
    };

    career.myTeam = nullptr;
    career.syncActiveHumanManager();

    const int profileIndex = career.activeHumanManagerIndex;

    const bool unemployed =
        career.myTeam == nullptr &&
        profileIndex >= 0 &&
        profileIndex < static_cast<int>(career.humanManagers.size()) &&
        career.humanManagers[
            static_cast<size_t>(profileIndex)
        ].teamName.empty();

    expect(
        unemployed,
        "El entrenador ficticio debe estar desempleado."
    );

    if (!unemployed) return;

    const gui_win32::GuiPageModel model =
        gui_win32::buildCalendarModel(state);

    expect(
        model.primary.title == "FixtureListView",
        "El calendario sin club debe mantener la tabla de partidos."
    );

    expect(
        model.primary.columns.size() == 5 &&
        model.primary.columns[2].first == L"Partido" &&
        model.primary.columns[3].first == L"Estadio",
        "El calendario sin club debe mostrar la columna Partido."
    );

    expect(
        model.primary.rows.size() == 5,
        "El filtro Proximos 5 debe mostrar cinco encuentros."
    );

    if (model.primary.rows.size() == 5) {
        expect(
            model.primary.rows[0][2] ==
                "Calendario Laboral 1 vs Calendario Laboral 2",
            "Debe mostrarse el primer encuentro completo."
        );

        expect(
            model.primary.rows[1][2] ==
                "Calendario Laboral 3 vs Calendario Laboral 4",
            "Deben mostrarse partidos de otros clubes."
        );

        expect(
            model.primary.rows[0][4] == "Jornada actual" &&
            model.primary.rows[2][4] == "Programado",
            "Deben distinguirse jornadas actuales y futuras."
        );

        const auto hour = [&](int week,int club) {
            return " " + footballito_calendar::hourLabel(footballito_calendar::kickoff(
                career.currentSeason,week,"Calendario Laboral " + to_string(club)));
        };
        expect(model.primary.rows[0][0] == "J1 Vie 30/01/2026" + hour(1,1) &&
               model.primary.rows[1][0] == "J1 Dom 01/02/2026" + hour(1,3) &&
               model.primary.rows[2][0] == "J2 Jue 05/02/2026" + hour(2,2),
               "El partido del miércoles a mediodía deja solo 66 horas tras el domingo de las 18 y se mueve al jueves.");
        for (const auto& row : model.primary.rows) {
            expect(
                row.size() == 5 &&
                row[0].find("/2026") != string::npos &&
                row[2].find(" vs ") != string::npos &&
                row[3] == "No registrado",
                "Las filas deben incluir fecha, dos clubes y estadio no registrado."
            );
        }
    }

    expect(
        model.summary.content.find("ENTRENADOR SIN CLUB") != string::npos &&
        model.summary.content.find("No hay calendario cargado") == string::npos,
        "El resumen debe reconocer la carrera desempleada."
    );

    expect(
        model.secondary.title == "Situacion competitiva" &&
        model.detail.content.find("CALENDARIO INFORMATIVO") != string::npos,
        "El calendario debe ofrecer contexto informativo sin club."
    );

    state.currentFilter = "Proximos 10";

    const gui_win32::GuiPageModel expanded =
        gui_win32::buildCalendarModel(state);

    expect(
        expanded.primary.rows.size() == 6,
        "Proximos 10 debe mostrar los seis partidos disponibles."
    );

    expect(
        career.myTeam == nullptr &&
        career.humanManagers[
            static_cast<size_t>(profileIndex)
        ].teamName.empty(),
        "Consultar el calendario no debe contratar al entrenador."
    );

    // FOOTBALLITO_CALENDAR_FULL_PHASE_UNEMPLOYED_1454I6
    const auto jornadaBase = career.schedule.front();
    for (int extra = 0; extra < 30; ++extra) {
        career.schedule.push_back(jornadaBase);
    }
    state.currentFilter = "Toda la fase";
    const auto entireUnemployed =
        gui_win32::buildCalendarModel(state);
    expect(entireUnemployed.primary.rows.size() > 24,
           "Toda la fase debe mostrar mas de 24 partidos sin club.");
}

void testBoardModelShowsInstitutionalPressurePanel() {
    gui_win32::AppState state;
    state.currentPage = gui_win32::GuiPage::Board;
    state.currentFilter = "Objetivos";
    state.career.allTeams.push_back(makeTeam("Directiva Club", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 90000));
    state.career.allTeams.push_back(makeTeam("Directiva Rival", "primera division", 72, 4, 4, "Pressing", "Contra-presion", 800000));
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Directiva Club");
    expect(state.career.myTeam != nullptr, "La prueba de directiva necesita club usuario.");
    state.career.currentWeek = 7;
    state.career.boardConfidence = 28;
    state.career.boardWarningWeeks = 4;
    state.career.boardMonthlyObjective = "Entrar al top 3";
    state.career.boardMonthlyTarget = 3;
    state.career.boardMonthlyProgress = 6;
    state.career.boardMonthlyDeadlineWeek = 8;
    state.career.myTeam->jobSecurity = 31;
    state.career.myTeam->debt = 400000;
    for (Player& player : state.career.myTeam->players) player.wage = 30000;

    const gui_win32::GuiPageModel model = gui_win32::buildBoardModel(state);
    string rows;
    for (const auto& row : model.primary.rows) {
        for (const auto& cell : row) rows += cell + "\n";
    }
    string profile;
    for (const auto& row : model.secondary.rows) {
        for (const auto& cell : row) profile += cell + "\n";
    }

    expect(model.summary.content.find("Mandato:") != string::npos &&
               model.summary.content.find("Presion institucional") != string::npos,
           "Directiva debe resumir mandato y presion institucional.");
    expect(rows.find("Presion directiva") != string::npos &&
               rows.find("Mandato") != string::npos &&
               rows.find("Estado objetivo") != string::npos,
           "La tabla de objetivos debe incluir presion, mandato y estado del objetivo.");
    expect(profile.find("Riesgo cargo") != string::npos &&
               profile.find("Riesgo caja") != string::npos,
           "El perfil institucional debe mostrar riesgo del cargo y riesgo financiero.");
    expect(model.detail.content.find("Panel de presion institucional") != string::npos &&
               model.detail.content.find("Recomendacion") != string::npos,
           "El detalle de directiva debe explicar la recomendacion institucional.");
}

void testFinancesModelShowsFairPlayPressure() {
    gui_win32::AppState state;
    state.currentPage = gui_win32::GuiPage::Finances;
    state.currentFilter = "Resumen";
    state.career.allTeams.push_back(makeTeam("Fair Play Club", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 850000));
    state.career.allTeams.push_back(makeTeam("Fair Play Rival", "primera division", 65, 2, 2, "Defensive", "Bloque bajo", 620000));
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Fair Play Club");
    expect(state.career.myTeam != nullptr, "La prueba de fair play necesita club usuario.");

    for (Player& player : state.career.myTeam->players) {
        player.wage = 4000000;
    }

    const gui_win32::GuiPageModel model = gui_win32::buildFinancesModel(state);
    string rows;
    for (const auto& row : model.primary.rows) {
        for (const auto& cell : row) rows += cell + "\n";
    }

    expect(rows.find("Fair play salarial") != string::npos,
           "Finanzas debe mostrar el maximo salarial recomendado por fair play.");
    expect(rows.find("Riesgos fair play") != string::npos,
           "Finanzas debe mostrar cuantas alertas de fair play existen.");
    expect(model.detail.content.find("Alertas fair play") != string::npos,
           "El detalle financiero debe explicar las alertas de fair play.");
}

#endif

void testFairPlaySalaryCapFollowsRevenueLimit() {
    Career career;
    career.allTeams.push_back(makeTeam("Revenue Cap Club", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 850000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Revenue Cap Club");
    expect(career.myTeam != nullptr, "La prueba de salary cap necesita club usuario.");

    Team& team = *career.myTeam;
    team.fanBase = 1;
    team.stadiumLevel = 1;
    for (Player& player : team.players) player.wage = 0;

    economy_fairplay::EconomyFairPlaySystem::initialize(career);
    const long long allowedSalary = economy_fairplay::EconomyFairPlaySystem::getMaxAllowedSalary(team, career);
    const WeeklyFinanceReport finance = finance_system::projectWeeklyReport(team);
    const auto rules = economy_fairplay::EconomyFairPlaySystem::getRulesForDivision(team.division);
    const long long weeklyRevenue = finance.sponsorIncome + finance.matchdayIncome + finance.merchandisingIncome + finance.bonusIncome;
    const long long expectedSalaryCap = std::min(rules.maxSalaryCap, static_cast<long long>(weeklyRevenue * rules.maxSalaryPercentage));
    expect(allowedSalary == expectedSalaryCap,
           "El salary cap debe derivarse de los ingresos semanales reales del sistema financiero.");
    expect(allowedSalary > 0 && allowedSalary < 50000000LL,
           "El escenario debe producir un limite por ingresos inferior al tope fijo de Primera.");

    team.players.front().wage = allowedSalary + 1;
    expect(!economy_fairplay::EconomyFairPlaySystem::checkSalaryCompliance(team, career),
           "El fair play debe rechazar una masa salarial que excede el limite relativo a ingresos.");

    const auto violations = economy_fairplay::EconomyFairPlaySystem::getTeamViolations(team, career);
    const auto salaryViolation = std::find_if(violations.begin(), violations.end(), [](const economy_fairplay::FairPlayViolation& violation) {
        return violation.type == "salary_cap";
    });
    expect(salaryViolation != violations.end(), "Superar el limite relativo debe generar una infraccion salarial.");
    expect(salaryViolation->description.find("exceeded by $1") != string::npos,
           "El exceso salarial debe calcularse contra el limite relativo a ingresos.");
}

#ifdef _WIN32

void testPlayerProfileShowsFmStyleStaffReport() {
    Team team = makeTeam("Ficha Club", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 850000);
    Player& player = team.players.front();
    player.name = "Volante Informe";
    player.position = "MED";
    player.secondaryPositions = {"DEF", "DEL"};
    player.skill = 74;
    player.potential = 86;
    player.attack = 76;
    player.defense = 64;
    player.setPieceSkill = 73;
    player.stamina = 71;
    player.fitness = 58;
    player.fatigueLoad = 66;
    player.leadership = 72;
    player.professionalism = 81;
    player.ambition = 75;
    player.consistency = 48;
    player.bigMatches = 70;
    player.tacticalDiscipline = 53;
    player.discipline = 52;
    player.adaptation = 78;
    player.injuryProneness = 72;
    player.contractWeeks = 10;
    player.value = 510000;
    player.wage = 18000;
    player.releaseClause = 900000;
    player.currentForm = 73;
    player.happiness = 44;
    player.developmentPlan = "Creatividad";
    player.role = "Organizador";
    player.roleDuty = "Apoyo";
    player.individualInstruction = "Pase vertical";
    player.traits = {"Competidor", "Pase riesgoso"};

    const string profile = gui_win32::buildPlayerProfile(team, &player);
    expect(profile.find("Atributos tecnicos") != string::npos,
           "La ficha debe separar atributos tecnicos.");
    expect(profile.find("Radar FM") != string::npos &&
               profile.find("Decision manager") != string::npos &&
               profile.find("Plan 30 dias") != string::npos,
           "La ficha debe sumar radar, decision del manager y plan de corto plazo.");
    expect(profile.find("Atributos mentales") != string::npos,
           "La ficha debe separar atributos mentales.");
    expect(profile.find("Atributos fisicos") != string::npos,
           "La ficha debe separar atributos fisicos.");
    expect(profile.find("Contrato y mercado") != string::npos &&
               profile.find("Valor") != string::npos,
           "La ficha debe mostrar lectura de contrato y mercado.");
    expect(profile.find("Informe del staff") != string::npos &&
               profile.find("Fortalezas") != string::npos &&
               profile.find("Debilidades") != string::npos &&
               profile.find("Recomendacion") != string::npos,
           "La ficha debe incluir informe del staff con fortalezas, debilidades y recomendacion.");
    expect(profile.find("Contrato corto") != string::npos || profile.find("contrato") != string::npos,
           "La recomendacion debe detectar riesgo contractual.");

    gui_win32::AppState state;
    state.currentPage = gui_win32::GuiPage::Squad;
    state.currentFilter = "Todos";
    state.career.allTeams.push_back(team);
    state.career.myTeam = &state.career.allTeams.front();
    const gui_win32::ListPanelModel table = gui_win32::buildPlayerTableModel(state, false);
    string tableDump;
    for (const auto& column : table.columns) tableDump += std::string(column.first.begin(), column.first.end()) + "\n";
    for (const auto& row : table.rows) {
        for (const auto& cell : row) tableDump += cell + "\n";
    }
    expect(tableDump.find("Decision") != string::npos &&
               (tableDump.find("Renovar") != string::npos || tableDump.find("Rotar") != string::npos),
           "La tabla de plantilla debe mostrar una decision manager accionable por jugador.");
}

void testTransferFeedStaysMarketFocusedAcrossFilters() {
    gui_win32::AppState state;
    state.currentPage = gui_win32::GuiPage::Transfers;
    state.career.allTeams.push_back(makeTeam("Mercado Club", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 900000));
    state.career.allTeams.push_back(makeTeam("Mercado Rival", "primera division", 72, 3, 3, "Balanced", "Equilibrado", 720000));
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Mercado Club");
    expect(state.career.myTeam != nullptr, "La prueba del feed de mercado necesita club usuario.");

    state.career.newsFeed.push_back("T4-F8: Resultado de copa sin novedades de mercado.");
    state.career.newsFeed.push_back("T4-F8: Rumor de fichaje por un delantero internacional.");

    state.currentFilter = "Todos";
    const gui_win32::GuiPageModel allModel = gui_win32::buildTransfersModel(state);
    state.currentFilter = "DEF";
    const gui_win32::GuiPageModel defModel = gui_win32::buildTransfersModel(state);

    const string allFeed = joinLines(allModel.feed.lines);
    const string defFeed = joinLines(defModel.feed.lines);
    expect(allFeed.find("fichaje") != string::npos,
           "La vista de mercado debe seguir mostrando noticias de fichajes con el filtro general.");
    expect(allFeed.find("Resultado de copa") == string::npos && defFeed.find("Resultado de copa") == string::npos,
           "El feed de Transfers no debe abrirse a noticias generales por cambiar el filtro de jugadores.");
}

struct SearchSession {
    explicit SearchSession(Career& career) { global_search::PlayerSearchEngine::initialize(&career); }
    ~SearchSession() { global_search::PlayerSearchEngine::initialize(nullptr); }
};

void testTransferSearchTerms() {
    using namespace gui_win32;
    AppState state;
    for (const string club : {"Local", "Audax Italiano", u8"\u00d1ublense", "O'Higgins", "Colo-Colo"}) {
        state.career.allTeams.push_back(makeTeam(club, "primera division", 70, 3, 3, "Balanced", "Equilibrado"));
    }
    auto& teams = state.career.allTeams;
    teams[1].players.front().name = u8"Tom\u00e1s Ahumada";
    teams[2].players.front().name = u8"Tom\u00e1s Mu\u00f1oz";
    teams[3].players.front().name = u8"Jos\u00e9 D\u00edaz";
    teams[4].players.front().name = u8"Marti\u0301n P\u00e9rez";
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Local");
    SearchSession session(state.career);
    setTransferSearchActive(state, true);
    auto search = [&](const string& text) {
        state.globalSearchQuery = text;
        refreshCurrentPage(state);
        return state.currentModel.transferResults->size();
    };
    expect(search("TOMAS") == 2 && search(u8"TOM\u00c1S") == 2,
           "La busqueda debe ignorar mayusculas y tildes sin perder homonimos.");
    expect(search("  ahumada   AUDAX tomas ") == 1 && state.selectedTransferPlayer == u8"Tom\u00e1s Ahumada" &&
               state.selectedTransferClub == "Audax Italiano",
           "Las palabras pueden mezclar club y jugador en cualquier orden y conservar el nombre original.");
    expect(search("nublense munoz") == 1 && state.selectedTransferClub == u8"\u00d1ublense" &&
               search("ohiggins diaz") == 1 && search(u8"Jos\u00e9 O\u2019Higgins") == 1 &&
               search("colo colo martin perez") == 1,
           "La busqueda debe aceptar enes sin tilde, apostrofos, guiones y acentos separados.");
    expect(search("tomas ohiggins") == 0 && search("...") == 0 && search("Local") == 0,
           "Cada palabra debe corresponder al mismo objetivo o a su club y se excluye el equipo propio.");
    setTransferSearchActive(state, true);
    expect(state.globalSearchActive && state.globalSearchQuery.empty() && state.activeTransferPage() == 0 &&
               state.currentModel.transferResults->size() == 72,
           "Limpiar la consulta debe mantener el buscador abierto con todo el mercado.");
}

void testTransferMarketFilters() {
    using namespace gui_win32;
    AppState state;
    auto& career = state.career;
    for (const string club : {"Local", "Norte", "Sur"}) {
        career.allTeams.push_back(makeTeam(club, "primera division", 70, 3, 3, "Balanced", "Equilibrado"));
        for (auto& player : career.allTeams.back().players) {
            player.age = 25;
            player.contractWeeks = 52;
        }
    }
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Local");
    auto& players = career.findTeamByName("Norte")->players;
    players[0].contractWeeks = 20;
    players[1].age = players[2].age = players[3].age = players[4].age = 24;
    players[1].contractWeeks = 18;
    players[2].contractWeeks = 19;
    players[3].contractWeeks = 21;
    players[4].contractWeeks = 19;
    players[4].onLoan = true;
    career.findTeamByName("Sur")->players.front().name = players[2].name;
    const auto& model = state.currentModel;
    auto filter = [&](const string& name) {
        setCurrentPage(state, GuiPage::Transfers, name);
        expect(state.currentFilter == name && state.transferPage == 0, "Debe existir el filtro " + name);
    };
    filter("Shortlist");
    expect(model.transferTargets.empty() && !model.selectedTransferOnShortlist() &&
               model.detail.content.find("pulsa Shortlist") != string::npos,
           "Una shortlist vacia debe indicar como agregar jugadores.");
    expect(shortlistPlayerService(career, "Norte", players[2].name).ok, "Se necesita un jugador en seguimiento.");
    refreshCurrentPage(state);
    expect(model.transferTargets.size() == 1 && model.infoLine == "1 jugador" && model.selectedTransferOnShortlist() &&
               state.selectedTransferClub == "Norte" && model.detail.content.find("19 semanas") != string::npos,
           "La shortlist debe actualizarse y distinguir jugadores del mismo nombre en clubes distintos.");
    setTransferSearchActive(state, true);
    expect(model.transferResults->size() == 35 && model.selectedTransferOnShortlist(),
           "Buscar debe incluir el resto del mercado disponible.");
    stepTransferPlayer(state, 1);
    expect(!model.selectedTransferOnShortlist(), "El indicador de seguimiento debe cambiar con la ficha.");
    setTransferSearchActive(state, false);
    expect(state.currentFilter == "Shortlist" && model.selectedTransferOnShortlist(),
           "Volver a filtros debe recuperar el jugador en seguimiento.");
    filter("Contrato corto");
    expect(model.transferTargets.size() == 3 && model.summary.content.find("20 semanas") != string::npos &&
               all_of(model.transferTargets.begin(), model.transferTargets.end(),
                      [](const auto& item) { return item.contractRunningOut; }),
           "Contrato corto debe respetar el limite del radar y excluir a los cedidos.");
    filter(u8"Posible cesi\u00f3n");
    expect(model.transferTargets.size() == 2 && model.summary.content.find("19 semanas") != string::npos &&
               model.detail.content.find(u8"Posible cesi\u00f3n") != string::npos &&
               all_of(model.transferTargets.begin(), model.transferTargets.end(), [&](const auto& item) {
                   return item.availableForLoan && (item.player == players[2].name || item.player == players[3].name);
               }),
           "Las opciones de cesion deben respetar la edad y el contrato evaluados por el radar.");
}

void testTacticsBoardLayout() {
    using namespace gui_win32;
    AppState state;
    state.career.allTeams.push_back(makeTeam("Local", "primera division", 72, 3, 3, "Balanced", "Equilibrado"));
    auto& team = state.career.allTeams.front();
    state.career.myTeam = &team;
    state.currentPage = GuiPage::Tactics;
    state.dpi = 120;
    for (const char* formation : {"4-4-2", "4-3-3", "5-3-2", "3-4-3"}) {
        team.formation = formation;
        ensureTacticsLineupDraft(state);
        const auto slots = tacticLineupSlots(team.formation);
        state.layout.scrollViewport = state.layout.primaryPanel.body = RECT{110, 125, 950, 495};
        const auto board = tacticsBoardLayout(state);
        expect(board.header.bottom <= board.advice.top && board.advice.bottom <= board.field.top &&
               board.advice.bottom <= board.bench.top, "El consejo debe quedar fuera de los puestos de la cancha");
        for (int i = 0; i < 18; ++i) {
            const RECT& r = board.slots[i];
            const POINT p{(r.left+r.right)/2, (r.top+r.bottom)/2};
            expect(tacticsSlotAt(state,p)==i && !tacticsPlayerAt(state,i).empty() &&
                   PtInRect(i<11 ? &board.field : &board.bench,p), "Cada tarjeta debe tener un único destino visible");
            for (int j = 0; j < i; ++j) {
                RECT overlap{};
                expect(!IntersectRect(&overlap,&r,&board.slots[j]), "Los puestos no deben solaparse");
            }
            if (i>0 && i<11) {
                expect((board.slots[i-1].left==r.left)==(slots[i-1].substr(0,3)==slots[i].substr(0,3)),
                       "El campo debe respetar las líneas de la formación");
            }
        }
        const POINT point{board.slots[0].left+1,board.slots[0].top+1};
        state.layout.scrollViewport.top = point.y+1;
        expect(tacticsSlotAt(state,point)<0, "Un puesto recortado no recibe clics fuera del área visible");
        state.layout.scrollViewport.top = 125;
        state.simulationProgressActive = true;
        expect(tacticsSlotAt(state,point)<0, "La simulación bloquea la edición del once");
        state.simulationProgressActive = false;
    }
}

void testLineupPresetDraft() {
    using namespace gui_win32;
    AppState state;
    auto& career = state.career;
    career.allTeams.push_back(makeTeam("Local", "primera division", 72, 3, 3, "Balanced", "Equilibrado"));
    career.setActiveDivision("primera division");
    auto& team = career.allTeams.front();
    career.myTeam = &team;
    setCurrentPage(state,GuiPage::Tactics);
    expect(saveLineupPreset(state,0) && !state.tacticLineupDraftDirty, "Guardar la convocatoria activa");
    const auto original = state.tacticLineupDraftXI;
    state.selectedPlayerName = original[2];
    assignTacticLineupSlot(state,12);
    const auto rotated = state.tacticLineupDraftXI;
    expect(saveLineupPreset(state,1) && state.tacticLineupDraftDirty && team.preferredXI.empty(),
           "Guardar una rotación no aplica el borrador");
    team.lineupPresets[1].formation = "3-5-2";
    discardTacticsLineup(state);
    expect(loadLineupPreset(state,1) && tacticsFormation(state)=="3-5-2" && team.formation=="4-3-3" &&
           state.tacticLineupDraftXI==rotated && buildTacticsAdvice(state,-1,-1).cards[4].slot=="MED 1",
           "La cancha usa el nuevo dibujo sin cambiar el esquema activo");
    setCurrentPage(state,GuiPage::Squad);
    expect(!loadLineupPreset(state,0) && !saveLineupPreset(state,1),"No editar desde otra pantalla");
    setCurrentPage(state,GuiPage::Tactics);
    expect(tacticsFormation(state)=="3-5-2", "La formación en borrador se conserva al navegar");
    discardTacticsLineup(state);
    expect(tacticsFormation(state)=="4-3-3" && state.tacticLineupDraftXI==original &&
           state.lineupDraftFormation.empty(), "Descartar recupera el once y el esquema anterior");
    expect(loadLineupPreset(state,1), "Recuperar la rotación");
    applyTacticsLineup(state);
    expect(team.formation=="3-5-2" && team.preferredXI==rotated && !state.tacticLineupDraftDirty,
           "Aplicar confirma formación y jugadores juntos");
    state.selectedPlayerName = rotated[1];
    assignTacticLineupSlot(state,18);
    expect(!saveLineupPreset(state,0) && team.lineupPresets[0].starters==original,
           "Guardar una convocatoria incompleta no borra el plan previo");
    state.simulationProgressActive = true;
    expect(!loadLineupPreset(state,0) && !saveLineupPreset(state,1), "No cambiar durante la simulación");
    state.simulationProgressActive = false;
    expect(loadLineupPreset(state,0), "Cargar principal");
    resetCareerNavigation(state);
    expect(state.lineupDraftFormation.empty() && !state.tacticLineupDraftDirty, "No heredar borradores entre carreras");
}

Team& prepareComparisonTeam(Career& career) {
    enterLeagueOpeningDay(career);
    career.allTeams.push_back(makeTeam("Local", "primera division", 72, 3, 3, "Balanced", "Equilibrado"));
    career.allTeams.push_back(makeTeam("Visita", "primera division", 72, 3, 3, "Balanced", "Equilibrado"));
    career.setActiveDivision("primera division");
    career.currentWeek = 1;
    career.cupActive = false;
    career.schedule = {{{0,1}}};
    auto& team = career.allTeams.front();
    career.myTeam = &team;
    auto& main = team.lineupPresets[0];
    main.formation = "4-3-3";
    for (size_t i = 0; i < team.players.size(); ++i) {
        auto& p = team.players[i];
        p.skill = p.attack = p.defense = 70;
        p.fitness = 80;
        p.fatigueLoad = 0;
        (i < 11 ? main.starters : main.bench).push_back(p.name);
    }
    auto& rotation = team.lineupPresets[1];
    rotation = main;
    std::swap(rotation.starters[9],rotation.bench[5]);
    return team;
}

void testOpponentPreview() {
    using namespace gui_win32;
    Career career;
    auto& team = prepareComparisonTeam(career);
    auto& rival = career.allTeams.back();
    career.schedule = {{{1,0}}};
    career.managerStress.energy = 78;
    rival.defensiveLine = 5;
    rival.formation = "4-3-3";
    rival.preferredXI.clear();
    for (int i = 0; i < 11; ++i) rival.preferredXI.push_back(rival.players[i].name);
    for (auto& p : rival.players) {
        p.skill = p.position == "DEF" ? 66 : p.position == "MED" ? 75 : 78;
        p.currentForm = 70;
    }
    rival.players[8].skill = 84;
    rival.players[9].skill = 90;
    rival.players[10].skill = 99;
    rival.players[10].injured = true;
    rival.players[16].skill = 97;
    rival.players[16].matchesSuspended = 2;
    rival.preferredXI[10] = rival.players[17].name;
    const auto saved = team.lineupPresets[0];
    const auto view = buildOpponentPreview(career);
    expect(view.name == rival.name && view.venue == "Visita" && !view.date.empty() &&
           view.formation == "4-3-3" && view.risk >= 0 && view.risk <= 100 && !view.riskLabel.empty(),
           "La previa debe coincidir con la fecha del calendario.");
    expect(view.strengths[0] == 66 && view.strengths[1] == 75 && view.strengths[2] == 84 &&
           view.keyPlayer == rival.players[9].name && view.keyPosition == "DEL" && view.keySkill == 90,
           "El informe debe usar las medias del once probable y excluir bajas.");
    expect(view.plan.instruction == "Juego directo" && view.currentInstruction == "Equilibrado" &&
           team.matchInstruction == view.currentInstruction && team.trainingFocus == view.currentTraining &&
           view.energy == 78 && career.managerStress.energy == 78 && team.lineupPresets[0].starters == saved.starters &&
           view.lineups.recommended == compareLineups(career).recommended,
           "El informe debe conservar la carrera y recoger el consejo de las alineaciones.");
    career.schedule = {{{0,1}}};
    expect(buildOpponentPreview(career).venue == "Local", "Mostrar correctamente la localia.");
}

void testOpponentPreviewMissingData() {
    using namespace gui_win32;
    Career career;
    expect(buildOpponentPreview(career).name.empty(), "Sin club no puede haber una previa.");
    prepareComparisonTeam(career);
    for (auto& player : career.allTeams.back().players) player.matchesSuspended = 1;
    const auto incomplete = buildOpponentPreview(career);
    expect(!incomplete.name.empty() && incomplete.keyPlayer.empty() && !incomplete.strengths[0] &&
           !incomplete.strengths[1] && !incomplete.strengths[2], "No inventar medias ni jugadores para un once vacio.");
    career.schedule.clear();
    const auto bye = buildOpponentPreview(career);
    expect(bye.name.empty() && bye.date.empty() && bye.plan.instruction == "Equilibrado",
           "Una semana sin rival de liga solo debe ofrecer preparacion general.");
}

void testLineupComparisonMetrics() {
    using namespace gui_win32;
    Career career;
    auto& team = prepareComparisonTeam(career);
    auto& p = team.players[9];
    p.skill = 92;
    p.fitness = 58;
    p.attack = 81;
    p.defense = 37;
    team.players[1].fatigueLoad = 58;
    const auto result = compareLineups(career);
    const auto& a = result.sides[0];
    const auto& b = result.sides[1];
    expect(a.ready && b.ready && a.skill == 72 && a.fitness == 78 && a.attack == 71 && a.defense == 67,
           "Los promedios deben usar a los once titulares de Principal.");
    expect(b.skill == 70 && b.fitness == 80 && b.attack == 70 && b.defense == 70 &&
           a.tired == 2 && b.tired == 1 && !a.misplaced && !b.misplaced,
           "El cansancio del suplente no cuenta para Rotacion.");
    team.lineupPresets[1].formation = "5-3-2";
    team.players[5].secondaryPositions.clear();
    team.players[8].secondaryPositions.clear();
    expect(compareLineups(career).sides[1].misplaced == 2, "Revisar el encaje con la formacion guardada.");
    team.players[5].secondaryPositions = {"DEF"};
    team.players[8].secondaryPositions = {"MED"};
    expect(compareLineups(career).sides[1].misplaced == 0, "Respetar las posiciones secundarias de los titulares.");
}

void testLineupComparisonAvailability() {
    using namespace gui_win32;
    Career career;
    expect(compareLineups(career).recommended < 0, "No sugerir alineaciones sin club.");
    auto& team = prepareComparisonTeam(career);
    auto& main = team.lineupPresets[0];
    team.lineupPresets[1] = {};
    auto read = compareLineups(career);
    expect(read.sides[0].ready && !read.sides[1].saved && read.recommended < 0 && !read.reason.empty(),
           "Pedir la segunda alineacion antes de recomendar.");
    team.players[9].injured = true;
    team.players[9].matchesSuspended = 1;
    team.players[11].matchesSuspended = 2;
    main.bench.back() = "Jugador traspasado";
    const auto saved = main;
    team.lineupPresets[1] = main;
    read = compareLineups(career);
    expect(!read.sides[0].ready && read.recommended < 0 && read.sides[0].injured == 1 &&
           read.sides[0].otherAbsences == 2, "Contar cada baja una vez en los 18 incluso sin relevos.");
    for (int i = 0; i < 2; ++i) {
        auto player = team.players[16];
        player.name = "Refuerzo " + std::to_string(i);
        team.players.push_back(player);
    }
    team.players[9].skill = 4;
    read = compareLineups(career);
    expect(read.sides[0].ready && read.sides[0].skill == 70 && read.sides[0].injured == 1 &&
           read.sides[0].otherAbsences == 2 && read.recommended < 0,
           "Comparar con los relevos que se cargaran y mantener las bajas de la lista guardada.");
    expect(main.starters == saved.starters && main.bench == saved.bench && team.preferredXI.empty(),
           "Consultar la comparacion no cambia la convocatoria ni los equipos guardados.");
}

void testLineupComparisonAdvice() {
    using namespace gui_win32;
    Career career;
    auto& team = prepareComparisonTeam(career);
    auto& rival = career.allTeams.back();
    team.players[9].attack = team.players[16].defense = 92;
    team.players[9].defense = team.players[16].attack = 48;
    for (auto& player : rival.players) {
        player.skill = player.position == "DEL" ? 90 : 65;
        player.currentForm = 0;
    }
    auto read = compareLineups(career);
    expect(read.opponent == rival.name && read.recommended == 1 && read.reason.find("defensa") != string::npos,
           "Priorizar la defensa de Rotacion ante un rival de ataque fuerte.");
    for (auto& player : rival.players) player.skill = player.position == "DEF" ? 90 : 65;
    career.schedule = {{{1,0}}};
    expect(compareLineups(career).recommended == 0, "Priorizar el ataque de Principal de visita ante una defensa fuerte.");
    career.schedule.clear();
    read = compareLineups(career);
    expect(read.opponent.empty() && read.recommended < 0, "No inventar un rival ni desempatar equipos equivalentes.");
    team.players[9].fatigueLoad = 60;
    expect(compareLineups(career).recommended == 1, "Preferir al titular descansado.");
    team.players[9].fatigueLoad = 0;
    team.lineupPresets[0].bench.back() = "Exjugador";
    expect(compareLineups(career).recommended == 1, "Desempatar por bajas de la convocatoria original.");
}

void testTacticsBoardAdvice() {
    using namespace gui_win32;
    AppState state;
    state.currentPage = GuiPage::Tactics;
    state.career.allTeams.push_back(makeTeam("Local", "primera division", 72, 3, 3, "Balanced", "Equilibrado"));
    Team& team = state.career.allTeams.front();
    state.career.myTeam = &team;
    auto& players = team.players;
    for (int i = 0; i < 18; ++i) {
        auto& p = players[i];
        p.secondaryPositions.clear();
        p.fitness = 80;
        p.fatigueLoad = 0;
        p.versatility = 50;
        (i < 11 ? state.tacticLineupDraftXI : state.tacticLineupDraftBench).push_back(p.name);
    }
    const auto before = state.tacticLineupDraftXI;
    players[4].fitness = 63;
    players[5].fatigueLoad = 58;
    players[6].fitness = 64;
    players[6].fatigueLoad = 57;
    players[8].position = "DEF";
    players[9].position = "MED";
    players[9].secondaryPositions = {"DEL"};
    auto read = buildTacticsAdvice(state, -1, -1);
    expect(read.starters==11 && read.averageFitness==77 && read.tired==2 &&
           read.cards[4].tired && read.cards[5].tired && !read.cards[6].tired,
           "Los avisos y la media deben usar el estado físico de los titulares");
    expect(read.misplaced==1 && read.cards[8].misplaced && !read.cards[9].misplaced,
           "Una posición secundaria válida no genera alerta");
    expect(read.suggested<0 && !read.swapMisplaced, "Sin selección no se propone un intercambio");
    expect(buildTacticsAdvice(state,0,11).suggested==11 && !buildTacticsAdvice(state,0,11).swapMisplaced,
           "El arquero suplente debe poder cubrir el arco");
    expect(buildTacticsAdvice(state,0,12).swapMisplaced && buildTacticsAdvice(state,12,0).swapMisplaced &&
           buildTacticsAdvice(state,1,0).swapMisplaced, "La comparación debe revisar ambos sentidos del intercambio");
    players[12].skill = 95;
    players[13].skill = 75;
    expect(buildTacticsAdvice(state,4,-1).suggested==12, "Se destaca el mejor relevo compatible");
    players[12].injured = true;
    players[13].matchesSuspended = 1;
    players[14].secondaryPositions = {"DEF"};
    players[14].fatigueLoad = 58;
    players[15].secondaryPositions = {"DEF"};
    players[15].fitness = 63;
    read = buildTacticsAdvice(state,4,-1);
    expect(read.suggested<0 && read.unavailable==2 && read.tired==2,
           "Se excluyen suplentes lesionados, suspendidos o cansados, sin sumarlos a la fatiga del once");
    players[15].fitness = 85;
    expect(buildTacticsAdvice(state,4,-1).suggested==15,
           "El suplente descansado con posición secundaria también puede entrar");
    expect(state.tacticLineupDraftXI==before && team.preferredXI.empty() && !state.tacticLineupDraftDirty,
           "Comparar no cambia ni la convocatoria ni el borrador");
    std::swap(state.tacticLineupDraftXI[4],state.tacticLineupDraftBench[4]);
    read = buildTacticsAdvice(state,4,-1);
    expect(read.suggested<0 && read.tired==1 && read.cards[4].player==&players[15],
           "Los avisos reflejan el borrador aunque aún no se haya aplicado");
    team.formation = "3-5-2";
    expect(buildTacticsAdvice(state,4,-1).cards[4].slot=="MED 1", "Se debe respetar la nueva formación");
    state.tacticLineupDraftXI.clear();
    state.tacticLineupDraftBench.clear();
    read = buildTacticsAdvice(state,0,17);
    expect(read.starters==0 && read.averageFitness==0 && read.suggested<0, "No se sugiere un cambio entre puestos libres");
}

void testTacticsBoardDraft() {
    using namespace gui_win32;
    AppState state;
    auto& career = state.career;
    career.allTeams.push_back(makeTeam("Local", "primera division", 72, 3, 3, "Balanced", "Equilibrado"));
    career.setActiveDivision("primera division");
    auto& team = career.allTeams.front();
    career.myTeam = &team;
    setCurrentPage(state,GuiPage::Tactics);
    const auto xi = state.tacticLineupDraftXI, bench = state.tacticLineupDraftBench;
    expect(xi.size()==11 && bench.size()==7, "Se debe cargar la convocatoria de la carrera");
    state.selectedPlayerName = xi[3];
    assignTacticLineupSlot(state, 12);
    expect(state.tacticLineupDraftDirty && tacticsPlayerAt(state,3)==bench[1] && tacticsPlayerAt(state,12)==xi[3] &&
           team.preferredXI.empty() && team.preferredBench.empty(), "Solo el borrador cambia al intercambiar jugadores");
    state.tacticsPointer.selected = 3;
    setCurrentPage(state,GuiPage::Squad);
    setCurrentPage(state,GuiPage::Tactics);
    expect(state.tacticsPointer.selected<0 && tacticsPlayerAt(state,3)==bench[1], "Navegar conserva solo el borrador");
    discardTacticsLineup(state);
    expect(!state.tacticLineupDraftDirty && state.tacticLineupDraftXI==xi && state.tacticLineupDraftBench==bench,
           "Descartar debe recuperar titulares y suplentes");
    state.selectedPlayerName = xi[4];
    assignTacticLineupSlot(state, 1);
    state.selectedPlayerName = bench[0];
    assignTacticLineupSlot(state, 17);
    applyTacticsLineup(state);
    expect(team.preferredXI==state.tacticLineupDraftXI && team.preferredBench==state.tacticLineupDraftBench &&
           tacticsPlayerAt(state,1)==xi[4] && tacticsPlayerAt(state,17)==bench[0] && !state.tacticLineupDraftDirty,
           "Aplicar debe conservar el orden de ambas listas");
    state.selectedPlayerName = bench[0];
    assignTacticLineupSlot(state,18);
    applyTacticsLineup(state);
    expect(state.tacticLineupDraftDirty && team.preferredBench.size()==7 && tacticsPlayerAt(state,17).empty(),
           "No se puede confirmar con el banco incompleto");
    assignTacticLineupSlot(state,17);
    for (auto& player : team.players) if (player.name==bench[0]) player.matchesSuspended=1;
    assignTacticLineupSlot(state,2);
    expect(tacticsPlayerAt(state,2)==xi[2], "Un suspendido no puede entrar al once");
    resetCareerNavigation(state);
    expect(state.tacticLineupDraftXI.empty() && !state.tacticLineupDraftDirty, "Otra carrera empieza sin borradores");
}

void setupYouthRoster(gui_win32::AppState& state) {
    auto& career = state.career;
    career.currentWeek = 8;
    career.allTeams.push_back(makeTeam("Local", "primera division", 72, 3, 3, "Balanced", "Equilibrado"));
    career.setActiveDivision("primera division");
    career.myTeam = &career.allTeams.front();
    auto& players = career.myTeam->players;
    for (auto& p : players) p.age = 25;
    auto youth = [&](int index, const string& name, int age, int skill, int potential, int matches) {
        auto& p = players[index];
        p.name = name;
        p.age = age;
        p.skill = skill;
        p.potential = potential;
        p.matchesPlayed = matches;
        p.developmentPlan = "Fisico";
    };
    youth(0, "Andrés", 23, 80, 87, 0);
    youth(1, "Pedro", 21, 70, 78, 4);
    youth(2, "Iván", 18, 64, 76, 0);
    youth(3, "Lucas", 24, 75, 91, 0);
    players[3].onLoan = true;
    players[1].weeklyProgress = {{5, 67, 50}, {7, 69, 55}};
    players[2].weeklyProgress = {{7, 65, 54}};
}

void testYouthFiltersAndSummary() {
    using namespace gui_win32;
    AppState state;
    setupYouthRoster(state);
    const auto& view = state.currentModel.youth;
    setCurrentPage(state, GuiPage::Youth, "Todos");
    expect(view.visible == 3 && view.withoutMatches == 2 && view.averagePotential == 80 &&
           view.name == "Andrés", "La cantera incluye hasta 23 años y comienza por el mayor potencial.");
    setCurrentPage(state, GuiPage::Youth, "Sub-21");
    expect(view.visible == 2 && view.averagePotential == 77 && view.name == "Pedro",
           "La selección y las cifras deben pertenecer al grupo visible.");
    setCurrentPage(state, GuiPage::Youth, "Elite");
    expect(view.visible == 1 && view.name == "Pedro" && !view.withoutMatches,
           "Elite incluye al juvenil de 21 con potencial 78.");
    setCurrentPage(state, GuiPage::Youth, "Margen de 8 o más");
    expect(view.visible == 2 && view.withoutMatches == 1, "El margen de ocho puntos es inclusivo.");
    setCurrentPage(state, GuiPage::Youth, "Sin partidos");
    expect(view.visible == 2 && view.withoutMatches == 2 && view.name == "Andrés",
           "Sin partidos excluye a quienes ya han jugado esta temporada.");
    setCurrentPage(state, GuiPage::Youth, "Cedidos");
    expect(!view.visible && !view.averagePotential && view.name.empty() && state.currentModel.secondary.rows.empty() &&
           state.selectedPlayerName.empty() && !selectedPlayerSheet(state),
           "Un cedido de 24 años no debe generar filas ni dejar una ficha anterior.");
    state.career.myTeam->players[1].onLoan = true;
    refreshCurrentPage(state);
    expect(view.visible == 1 && view.name == "Pedro", "Los cedidos juveniles siguen disponibles.");
}

void testYouthProgressAndAdvice() {
    using namespace gui_win32;
    AppState state;
    setupYouthRoster(state);
    auto& players = state.career.myTeam->players;
    players[0].weeklyProgress = {{8, 72, 45}};
    setCurrentPage(state, GuiPage::Youth, "Todos");
    const auto& view = state.currentModel.youth;
    const auto& rows = state.currentModel.secondary.rows;
    expect(!view.baselineWeek && rows.at(0).at(6) == "—", "La semana actual no es una medición anterior.");
    expect(rows.at(1).at(5) == "+8" && rows.at(1).at(6) == "+3" && rows.at(2).at(6) == "-1",
           "El margen futuro y el cambio real de media deben distinguirse.");
    players[1].injured = true;
    setCurrentPage(state, GuiPage::Youth, "Elite");
    expect(view.baselineWeek == 5 && view.skillChange == 3 && view.plan == "Físico" &&
           view.unavailable && view.advice.find("Lesionado") != string::npos,
           "La tarjeta debe usar la primera semana disponible y priorizar el alta médica.");
    players[1].injured = false;
    players[1].matchesSuspended = 1;
    refreshCurrentPage(state);
    expect(view.unavailable && view.advice.find("Sancionado") != string::npos &&
           players[1].developmentPlan == "Fisico" && players[1].weeklyProgress.size() == 2,
           "Revisar al jugador debe respetar el plan y su historial.");
}

void testYouthTableOrdering() {
    using namespace gui_win32;
    AppState state;
    setupYouthRoster(state);
    state.squadSort = {1, true};
    setCurrentPage(state, GuiPage::Youth, "Todos");
    const auto& rows = state.currentModel.secondary.rows;
    NMLISTVIEW click{};
    click.hdr.idFrom = IDC_SQUAD_LIST;
    click.iSubItem = 5;
    handleListColumnClick(state, click);
    expect(rows.at(0).at(0) == "Iván" && rows.at(2).at(0) == "Andrés",
           "Ordenar el margen debe comparar números, incluidos los de dos cifras.");
    click.iSubItem = 6;
    handleListColumnClick(state, click);
    expect(rows.at(0).at(0) == "Pedro" && rows.at(2).at(6) == "—", "La mayor mejora se muestra primero.");
    handleListColumnClick(state, click);
    expect(rows.at(0).at(0) == "Iván" && rows.at(2).at(6) == "—", "Sin historial queda al final en ambos sentidos.");
    click.iSubItem = 7;
    handleListColumnClick(state, click);
    const auto sheet = selectedPlayerSheet(state);
    expect(rows.at(0).at(7) == "4" && sheet && sheet->name == "Andrés" && state.currentModel.youth.name == sheet->name,
           "Ordenar por partidos conserva la selección y su ficha.");
    setCurrentPage(state, GuiPage::Squad, "Todos");
    expect(state.squadSort.column == 1 && state.squadSort.ascending &&
           state.currentModel.secondary.columns.size() == 12 && rows.at(0).at(0) == "Iván",
           "Plantilla conserva su propio orden y sus columnas.");
}

void testPlayerSheetSelection() {
    using namespace gui_win32;
    AppState state;
    Career& career = state.career;
    career.currentSeason = 4;
    career.currentWeek = 8;
    career.allTeams.push_back(makeTeam("Local", "primera division", 72, 3, 3, "Balanced", "Equilibrado"));
    career.allTeams.push_back(makeTeam("Sur", "primera division", 71, 3, 3, "Balanced", "Equilibrado"));
    career.setActiveDivision("primera division");
    career.myTeam = &career.allTeams.front();
    career.myTeam->scoutingChief = 10;
    auto& local = career.myTeam->players[0];
    local.age = 27;
    auto& target = career.allTeams[1].players[0];
    target.name = local.name;
    target.weeklyProgress = {{6,68,48},{7,69,51}};
    target.seasonHistory = {{2,11,4,0,1,1,0,63},{3,14,6,0,1,0,0,66}};
    state.selectedPlayerName = local.name;
    setCurrentPage(state,GuiPage::Squad,"Todos");
    auto sheet = selectedPlayerSheet(state);
    expect(sheet && !sheet->trainingPlan.empty(), "La ficha propia debe indicar el plan individual.");
    expect(sheet && sheet->seasons.size()==1 && sheet->progress.size()==1 && sheet->attributes.size()==7 &&
               sheet->progress.back().skill.label()==to_string(local.skill) && sheet->progress.back().week==8,
           "Una partida antigua debe mostrar solo la medicion actual, sin rellenar huecos.");
    setCurrentPage(state,GuiPage::Youth,"Sub-21");
    sheet = selectedPlayerSheet(state);
    expect(sheet && sheet->age<=21 && sheet->name!=local.name,"La ficha debe pertenecer a un juvenil visible.");
    setCurrentPage(state,GuiPage::Squad,"Lesionados");
    expect(!selectedPlayerSheet(state),"Un filtro sin jugadores no debe abrir la seleccion anterior.");
    setCurrentPage(state,GuiPage::Transfers,"ARQ");
    state.selectedTransferClub = "Sur";
    state.selectedTransferPlayer = target.name;
    updateTransferDetail(state,state.currentModel);
    sheet = selectedPlayerSheet(state);
    expect(sheet && sheet->trainingPlan.empty() && sheet->club=="Sur" && sheet->confidence<82 && sheet->progress.size()==3 &&
               sheet->progress.back().skill.label()==transfer_briefing::scoutingAttributeLabel(target.skill,sheet->confidence) &&
               sheet->attributes.front().second.low<sheet->attributes.front().second.high &&
               sheet->progress.front().form.low<sheet->progress.front().form.high,
           "El mercado debe usar el club correcto y los rangos de scouting en todos los graficos.");
    expect(sheet->seasons.size()==3 && sheet->seasons[0].season==4 && sheet->seasons[1].season==3 &&
           sheet->seasons[2].matches==11 && sheet->seasons[1].skill.low<sheet->seasons[1].skill.high,
           "Ordenar de mas reciente a mas antigua y proteger la media historica.");
    target.onLoan = true;
    expect(!selectedPlayerSheet(state),"No abrir un objetivo que ya no esta disponible.");
}

void testTransferColumnSorting() {
    using namespace gui_win32;
    AppState state;
    auto& career = state.career;
    for (int i=0; i<4; ++i) {
        career.allTeams.push_back(makeTeam("Club " + to_string(i), "primera division", 70-i, 3, 3,
                                           "Balanced", "Equilibrado"));
        for (int j=0; j<18; ++j) {
            auto& p = career.allTeams.back().players[j];
            p.value = (j+1) * 45000LL;
            p.wage = 2000 + j * 3000;
        }
    }
    career.setActiveDivision("primera division");
    career.myTeam = &career.allTeams.front();
    setCurrentPage(state, GuiPage::Transfers, "Todos");
    const auto& model = state.currentModel;
    const auto ranking = model.transferResults;
    expect(ranking && ranking->size() == 54, "Se necesitan tres paginas para verificar el orden global.");
    NMLISTVIEW click{};
    click.hdr.idFrom = IDC_TABLE_LIST;
    auto sortBy = [&](int column) {
        click.iSubItem = column;
        handleListColumnClick(state, click);
    };
    auto check = [&](int column, auto member) {
        changeTransferPage(state, 2);
        for (bool ascending : {true, false}) {
            sortBy(column);
            const auto ordered = model.transferResults;
            expect(state.transferPage == 0 && ordered->size() == ranking->size() &&
                       is_sorted(ordered->begin(), ordered->end(), [&](const auto& a, const auto& b) {
                           return ascending ? a.*member < b.*member : b.*member < a.*member;
                       }), "Debe ordenar el mercado completo en ambos sentidos por columna " + to_string(column));
            changeTransferPage(state, 1);
            expect(model.transferResults == ordered && state.selectedTransferPlayer == ordered->at(20).player &&
                       state.selectedTransferClub == ordered->at(20).club && model.selectedTransferIndex == 20,
                   "La pagina dos y su ficha deben seguir el nuevo orden.");
        }
        sortBy(column);
        expect(model.transferResults == ranking && state.transferSort.column == -1,
               "El tercer clic debe recuperar la prioridad del radar sin recalcular objetivos.");
    };
    check(0,&TransferPreviewItem::player);
    check(1,&TransferPreviewItem::position);
    check(2,&TransferPreviewItem::age);
    check(3,&TransferPreviewItem::skill);
    check(4,&TransferPreviewItem::potential);
    check(5,&TransferPreviewItem::expectedFee);
    check(6,&TransferPreviewItem::expectedWage);
    check(7,&TransferPreviewItem::scoutingConfidence);
    check(8,&TransferPreviewItem::marketLabel);
    check(9,&TransferPreviewItem::expectedRole);
    check(10,&TransferPreviewItem::club);
    sortBy(5);
    changeTransferPage(state, 1);
    const auto remembered = state.selectedTransferPlayer;
    setTransferSearchActive(state,true);
    sortBy(2);
    setTransferSearchActive(state,false);
    expect(state.transferPage == 1 && model.appliedTransferSort.column == 5 &&
               state.selectedTransferPlayer == remembered, "Buscar no debe reemplazar el orden del mercado.");
    state.actionInProgress = true;
    sortBy(2);
    state.actionInProgress = false;
    sortBy(99);
    expect(state.transferPage == 1 && state.transferSort.column == 5, "Ignorar cambios bloqueados o invalidos.");
    resetCareerNavigation(state);
    expect(state.transferSort.column == -1 && state.transferSearchSort.column == -1, "No heredar orden entre carreras.");
}

void testCombinedTransferFiltersAndComparison() {
    using namespace gui_win32;
    AppState state;
    auto& career = state.career;
    for (const string name : {"Local", "Norte", "Sur", "Este"}) {
        career.allTeams.push_back(makeTeam(name, "primera division", 68, 3, 3, "Balanced", "Equilibrado"));
    }
    career.setActiveDivision("primera division");
    career.myTeam = &career.allTeams.front();
    career.myTeam->scoutingChief = 15;
    for (auto& team : career.allTeams) {
        auto& p = team.players[1];
        p.name = u8"Jos\u00e9 Rojas";
        p.position = "DEF";
        p.age = 23;
        p.contractWeeks = 20;
        p.skill = 68;
        p.potential = 75;
    }
    SearchSession session(career);
    setCurrentPage(state, GuiPage::Transfers, "Todos");
    changeTransferPage(state, 2);
    const auto& model = state.currentModel;
    TransferFilters filters{{"DEF","Sub-23","Potencial 75+","Contrato corto",u8"Posible cesi\u00f3n"}, "rojas norte"};
    applyTransferFilters(state,filters);
    expect(state.transferPage == 0 && model.transferTargets.size() == 1 && state.selectedTransferClub == "Norte" &&
               model.summary.content.find("Sub-23") != string::npos, "Combinar club, nombre y varios criterios.");
    expect(model.transferTargets.front().expectedRole.find(u8"Rotaci\u00f3n") == 0 &&
               model.detail.content.find("Rol sugerido: " + promiseLabel(NegotiationPromise::Rotation)) != string::npos,
           "La ficha y la comparacion deben conservar la misma sugerencia de rotacion.");
    toggleTransferReference(state);
    expect(state.currentPlayerPinned(), "Fijar debe identificar al objetivo por nombre y club.");
    filters.query = "rojas sur";
    applyTransferFilters(state,filters);
    expect(!state.currentPlayerPinned() && state.selectedTransferClub == "Sur" &&
               state.selectedTransferPlayer == state.comparisonPlayer.player, "No confundir homonimos de clubes diferentes.");
    setCurrentPage(state,GuiPage::League);
    setCurrentPage(state,GuiPage::Transfers);
    expect(state.currentFilter == kCombinedTransferFilter && state.selectedTransferClub == "Sur" &&
               activeTransferFilters(state).criteria == filters.criteria, "Recuperar la combinacion al volver de Liga.");
    filters.criteria[0] = "MED";
    applyTransferFilters(state,filters);
    expect(model.transferTargets.empty() && model.selectedTransferIndex == -1 && !state.comparisonPlayer.empty(),
           "Un cambio de criterio debe invalidar la cache y conservar el jugador fijado.");
    setTransferSearchActive(state,true);
    changeTransferPage(state,1);
    expect(model.transferResults->size() == 54 && state.comparisonPlayer.club == "Norte",
           "La referencia debe sobrevivir al cambio de pagina en la busqueda global.");
    setTransferSearchActive(state,false);
    const auto original = transferPreviewFor(career,state.comparisonPlayer);
    expect(original && original->contractWeeks == 20 && original->skillLabel.find('-') != string::npos &&
               original->expectedFeeLabel.find('-') != string::npos, "Comparar debe respetar los rangos de scouting.");
    auto& pinned = career.findTeamByName("Norte")->players[1];
    pinned.contractWeeks = 17;
    auto updated = transferPreviewFor(career,state.comparisonPlayer);
    expect(updated && updated->contractWeeks == 17 && !updated->availableForLoan,
           "Comparar debe consultar las condiciones actuales del jugador fijado.");
    pinned.onLoan = true;
    expect(!transferPreviewFor(career,state.comparisonPlayer), "Un cedido ya no debe estar disponible para comparar.");
    toggleTransferReference(state);
    applyTransferFilters(state,{});
    expect(state.comparisonPlayer.empty() && state.currentFilter == "Todos" && model.transferPageCount() == 3,
           "Quitar la referencia y limpiar filtros debe recuperar el mercado.");
    filters.criteria = {"DEF","Sub-23"};
    applyTransferFilters(state,filters);
    toggleTransferReference(state);
    resetCareerNavigation(state);
    expect(state.comparisonPlayer.empty() && state.combinedTransferFilters.criteria.empty() &&
               state.combinedTransferFilters.query.empty(), "La referencia y los criterios son propios de cada carrera.");
}

void testTransferSearchToggle() {
    using namespace gui_win32;
    AppState state;
    for (int i = 0; i < 4; ++i) {
        state.career.allTeams.push_back(makeTeam("Equipo " + to_string(i), "primera division",
                                                72 - i, 3, 3, "Balanced", "Equilibrado"));
    }
    // El nombre del jugador no contiene el del club, para distinguir ambas busquedas.
    state.career.allTeams[1].players.front().name = "Pablo Rojas";
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Equipo 0");
    SearchSession session(state.career);
    setCurrentPage(state, GuiPage::Transfers, "Todos");
    changeTransferPage(state, 2);
    stepTransferPlayer(state, 1);
    const auto player = state.selectedTransferPlayer;
    const auto club = state.selectedTransferClub;
    expect(state.currentModel.selectedTransferIndex == 41 && !player.empty() && !club.empty(),
           "Se necesita una seleccion dentro de la tercera pagina.");

    state.actionInProgress = true;
    setTransferSearchActive(state, true);
    state.actionInProgress = false;
    expect(!state.globalSearchActive && state.activeTransferPage() == 2,
           "Buscar debe esperar a que termine la accion.");
    setTransferSearchActive(state, true);
    expect(state.globalSearchActive && state.activeTransferPage() == 0 && state.transferPage == 2,
           "Buscar debe abrir la primera pagina sin perder la del mercado.");
    changeTransferPage(state, 1);
    state.globalSearchQuery = "equipo 1";
    refreshCurrentPage(state);
    const auto& targets = state.currentModel.transferTargets;
    expect(state.activeTransferPage() == 0 && targets.size() == 18 &&
               all_of(targets.begin(), targets.end(), [](const auto& item) { return item.club == "Equipo 1"; }),
           "Buscar un club debe incluir a todos sus jugadores disponibles y descartar los demas clubes.");
    state.globalSearchQuery = "rojas";
    refreshCurrentPage(state);
    expect(targets.size() == 1 && state.selectedTransferPlayer == "Pablo Rojas" &&
               state.selectedTransferClub == "Equipo 1",
           "Buscar por apellido debe seleccionar al jugador y su club.");
    setCurrentPage(state, GuiPage::League);
    setCurrentPage(state, GuiPage::Transfers);
    expect(state.globalSearchActive && state.globalSearchQuery == "rojas" && targets.size() == 1,
           "Cambiar de pestana debe conservar la busqueda en curso.");
    state.globalSearchQuery = "ZZZ_sin_coincidencias";
    refreshCurrentPage(state);
    expect(targets.empty() && state.selectedTransferPlayer.empty() && state.selectedTransferClub.empty() &&
               state.currentModel.selectedTransferIndex == -1,
           "Sin coincidencias no debe quedar una ficha activa.");
    setTransferSearchActive(state, false);
    expect(!state.globalSearchActive && state.globalSearchQuery.empty() && state.activeTransferPage() == 2 &&
               state.currentModel.selectedTransferIndex == 41 && state.selectedTransferPlayer == player &&
               state.selectedTransferClub == club,
           "Volver a filtros debe recuperar la pagina, el jugador y su club incluso tras una busqueda vacia.");

    setCurrentPage(state, GuiPage::Transfers, "ARQ");
    setCurrentPage(state, GuiPage::League);
    setTransferSearchActive(state, true);
    expect(state.currentPage == GuiPage::Transfers && state.globalSearchActive &&
               state.currentModel.transferResults && state.currentModel.transferResults->size() == 54,
           "La busqueda global desde otra pestana debe incluir todas las posiciones.");
    setTransferSearchActive(state, false);
    expect(state.currentFilter == "ARQ" && !state.currentModel.transferTargets.empty() &&
               state.currentModel.transferTargets.front().position == "ARQ",
           "Cerrar la busqueda debe recuperar el filtro de posicion.");
    setTransferSearchActive(state, true);
    resetCareerNavigation(state);
    expect(!state.globalSearchActive && state.playerBeforeSearch.empty() && state.clubBeforeSearch.empty(),
           "La seleccion previa a la busqueda no debe pasar a otra carrera.");
}

void testTransferPlayerButtons() {
    using namespace gui_win32;
    AppState state;
    state.currentPage = GuiPage::Transfers;
    state.currentFilter = "Todos";
    for (int i = 0; i < 3; ++i) {
        state.career.allTeams.push_back(makeTeam("Equipo " + to_string(i), "primera division",
                                                72 - i, 3, 3, "Balanced", "Equilibrado"));
    }
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Equipo 0");
    state.currentModel = buildTransfersModel(state);
    const auto& model = state.currentModel;
    const auto targets = model.transferResults;
    expect(targets && targets->size() == 36, "Se necesitan dos paginas de jugadores para probar el recorrido.");

    auto check = [&](int index) {
        const auto& target = targets->at(index);
        const auto& row = model.primary.rows.at(index % GuiPageModel::transferPageSize);
        expect(model.transferResults == targets && model.selectedTransferIndex == index &&
                   state.activeTransferPage() == index / GuiPageModel::transferPageSize &&
                   row.at(0) == target.player && row.at(10) == target.club &&
                   state.selectedTransferPlayer == target.player && state.selectedTransferClub == target.club &&
                   model.detail.content.find(target.player) != string::npos,
               "La ficha, el club y la fila deben seguir al jugador al cruzar de pagina en ambas direcciones.");
    };
    stepTransferPlayer(state, -1);
    check(0);
    const int last = static_cast<int>(targets->size()) - 1;
    for (int i = 1; i <= last; ++i) {
        stepTransferPlayer(state, 1);
        check(i);
    }
    stepTransferPlayer(state, 1);
    check(last);
    for (int i = last - 1; i >= 0; --i) {
        stepTransferPlayer(state, -1);
        check(i);
    }
    state.actionInProgress = true;
    stepTransferPlayer(state, 1);
    check(0);
    state.actionInProgress = false;
    state.currentFilter = "ARQ";
    state.currentModel = buildTransfersModel(state);
    expect(model.transferPageCount() == 1 && model.transferTargets.size() > 1,
           "Una lista filtrada de una sola pagina tambien debe permitir avanzar por jugador.");
    stepTransferPlayer(state, 1);
    expect(model.selectedTransferIndex == 1 && state.selectedTransferPlayer == model.transferTargets[1].player,
           "Siguiente debe respetar el filtro de posicion.");
}

void testTransferPagination() {
    using namespace gui_win32;
    AppState state;
    state.currentPage = GuiPage::Transfers;
    state.currentFilter = "Todos";
    for (int i = 0; i < 4; ++i) {
        state.career.allTeams.push_back(makeTeam("Mercado " + to_string(i), "primera division",
                                                70 - i, 3, 3, "Balanced", "Equilibrado", 1500000));
    }
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Mercado 0");
    expect(state.career.myTeam != nullptr, "Se necesita un club comprador.");
    state.currentModel = buildTransfersModel(state);
    auto& model = state.currentModel;
    const auto ranked = model.transferResults;
    expect(ranked && ranked->size() == 54 && model.transferPageCount() == 3,
           "Deben incluirse los 54 jugadores rivales, sin contar el propio club.");
    size_t seen = 0;
    for (int page = 0; page < 3; ++page) {
        changeTransferPage(state, page);
        const size_t expected = page == 2 ? 14 : 20;
        expect(model.transferResults == ranked && model.primary.rows.size() == expected &&
                   model.transferTargets.size() == expected,
               "Al paginar se debe mantener el orden y reutilizar la misma lista.");
        for (const auto& row : model.primary.rows) {
            const auto& player = ranked->at(seen++);
            expect(row.at(0) == player.player && row.at(10) == player.club,
                   "La paginacion debe recorrer todos los objetivos en orden.");
        }
        expect(state.selectedTransferPlayer == model.primary.rows.front().at(0) &&
                   state.selectedTransferClub == model.primary.rows.front().at(10) &&
                   model.detail.content.find(state.selectedTransferPlayer) != string::npos,
               "La ficha de cada pagina debe coincidir con la primera fila seleccionada.");
    }
    changeTransferPage(state, 3);
    expect(seen == ranked->size() && state.transferPage == 2, "No se debe avanzar mas alla de la ultima pagina.");

    SearchSession session(state.career);
    state.globalSearchActive = true;
    state.globalSearchQuery = "Mercado";
    model = buildTransfersModel(state);
    expect(model.transferPageCount() == 3 && state.activeTransferPage() == 0,
           "La busqueda no debe limitarse a las primeras 20 coincidencias sin filtrar.");
    changeTransferPage(state, 1);
    state.globalSearchActive = false;
    model = buildTransfersModel(state);
    expect(state.transferPage == 2 && model.transferTargets.size() == 14,
           "Al salir de la busqueda se debe recuperar la pagina del filtro.");

    int available = 0;
    for (Team& seller : state.career.allTeams) {
        if (&seller == state.career.myTeam) continue;
        for (auto& player : seller.players) player.onLoan = ++available > 40;
    }
    model = buildTransfersModel(state);
    expect(state.transferPage == 1 && model.transferPageCount() == 2 && model.primary.rows.size() == 20,
           "Al quedar 40 jugadores se debe ajustar la pagina sin crear una tercera vacia.");
    for (auto& team : state.career.allTeams) {
        if (&team != state.career.myTeam) for (auto& player : team.players) player.onLoan = true;
    }
    model = buildTransfersModel(state);
    expect(state.transferPage == 0 && model.transferPageCount() == 0 && model.transferTargets.empty() &&
               state.selectedTransferPlayer.empty() && state.selectedTransferClub.empty(),
           "El mercado vacio debe dejar de ofrecer el objetivo anterior.");
    resetCareerNavigation(state);
    expect(state.transferPage == 0 && state.transferSearchPage == 0, "Cada carrera empieza en la primera pagina.");
}

void testTransferTargetsUseSelectablePrimaryList() {
    gui_win32::AppState state;
    state.currentPage = gui_win32::GuiPage::Transfers;
    state.currentFilter = "Todos";
    state.career.currentSeason = 2;
    state.career.currentWeek = 1;
    state.career.managerReputation = 80;
    state.career.allTeams.push_back(makeTeam("Seleccion Local", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 1800000));
    state.career.allTeams.push_back(makeTeam("Seleccion Mercado", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 720000));
    state.career.allTeams.back().addPlayer(makePlayer("Seleccion Mercado_Extra", "MED", 66, 74, 22, 74, 76));
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Seleccion Local");
    expect(state.career.myTeam != nullptr, "La prueba de seleccion de mercado necesita club usuario.");
    state.career.myTeam->scoutingChief = 20;

    const gui_win32::GuiPageModel model = gui_win32::buildTransfersModel(state);
    expect(model.primary.title == "TransferMarketView",
           "Los objetivos comprables/cedibles deben renderizarse en el panel primario conectado a tableList.");
    expect(model.summary.title == "TransferOverview" && model.summary.title != model.secondary.title,
           "El resumen del mercado y el radar del plantel deben tener titulos distintos.");
    expect(model.secondary.title == "TransferSearchPanel",
           "El panel secundario de Fichajes debe quedar para lectura/filtros, no para acciones de compra.");
    expect(!model.primary.rows.empty() && model.primary.rows.front().size() > 10,
           "La tabla de mercado debe exponer Jugador y Club para que Comprar/Pedir cesion identifiquen el objetivo.");
    expect(state.selectedTransferPlayer == model.primary.rows.front()[0] &&
               state.selectedTransferClub == model.primary.rows.front()[10],
           "La seleccion cacheada debe apuntar al mismo jugador/club que la fila seleccionable del mercado.");
    expect(model.primary.rows.front()[3].find("-") != string::npos &&
               model.primary.rows.front()[5].find("-") != string::npos,
           "Con bajo scouting, media y coste deben mostrarse como rangos y no como datos exactos.");
    expect(model.detail.content.find("Riesgo informe") != string::npos &&
               model.detail.content.find("Siguiente paso") != string::npos,
           "El detalle del objetivo debe explicar riesgo de scouting y siguiente accion.");
    expect(model.detail.content.find("MESA DE NEGOCIACION") != string::npos &&
               model.detail.content.find("PERFIL Segura") != string::npos &&
               model.detail.content.find("PERFIL Agresiva") != string::npos,
           "El detalle de mercado debe mostrar una mesa de negociacion con perfiles de oferta.");

    auto cached = model;
    expect(cached.transferTargets.size() > 1, "Se necesitan dos fichas de mercado.");
    state.selectedTransferPlayer = cached.primary.rows[1][0];
    state.selectedTransferClub = cached.primary.rows[1][10];
    gui_win32::updateTransferDetail(state, cached);
    expect(cached.primary.rows == model.primary.rows &&
               cached.detail.content.find(state.selectedTransferPlayer) != string::npos &&
               cached.detail.content != model.detail.content,
           "Cambiar de fila debe actualizar solo la ficha sin alterar el orden del mercado.");
    state.currentFilter = model.primary.rows[1][1] == "ARQ" ? "DEF" : "ARQ";
    const auto filtered = gui_win32::buildTransfersModel(state);
    expect(filtered.primary.rows.front()[1] == state.currentFilter &&
               state.selectedTransferPlayer == filtered.primary.rows.front()[0] &&
               state.selectedTransferClub == filtered.primary.rows.front()[10] &&
               filtered.detail.content.find(state.selectedTransferPlayer) != string::npos,
           "Al filtrar, la ficha debe seguir a la primera fila visible si desaparece el objetivo anterior.");
    for (auto& player : state.career.allTeams.back().players) player.onLoan = true;
    const auto empty = gui_win32::buildTransfersModel(state);
    expect(state.selectedTransferPlayer.empty() && state.selectedTransferClub.empty() &&
               empty.primary.rows.front()[0] == "Sin objetivos" && empty.detail.content.find("Sin objetivos") != string::npos,
           "Una lista vacia no debe conservar el objetivo anterior.");
}

#ifdef _WIN32
// FOOTBALLITO_CAREER_SWITCH_TEST_1454P1B
void testGuiSwitchCareersUpdatesDashboardAndSquad1454P1B() {
    const string firstPath = processScopedTestPath("build-ci/footballito_switch_p1b_first.txt");
    const string secondPath = processScopedTestPath("build-ci/footballito_switch_p1b_second.txt");
    const string firstResolved = resolveProjectPath(firstPath);
    const string secondResolved = resolveProjectPath(secondPath);

    // No sobreescribir ni eliminar archivos previamente existentes.
    for (const string& path : {firstResolved, secondResolved}) {
        expect(!pathExists(path) && !pathExists(path + ".bak") &&
                   !pathExists(path + ".tmp"),
               "La ruta temporal exclusiva de la prueba debe estar libre.");
    }

    struct OwnedTemporaryCareerSaves {
        std::vector<string> paths;
        ~OwnedTemporaryCareerSaves() {
            for (const string& path : paths) {
                std::remove(path.c_str());
                std::remove((path + ".bak").c_str());
                std::remove((path + ".tmp").c_str());
            }
        }
    } cleanup{{firstResolved, secondResolved}};

    const string firstClub = "Club Sintetico Primero P1B";
    const string secondClub = "Club Sintetico Segundo P1B";
    const string firstPlayer = "Jugador Unico Primera P1B";
    const string secondPlayer = "Jugador Unico Segunda P1B";

    const auto saveSynthetic = [&](const string& path,
                                   const string& club,
                                   const string& player,
                                   int season) {
        Career career;
        career.saveFile = path;
        career.managerName = "Entrenador Ficticio P1B";
        career.currentSeason = season;
        career.currentWeek = 3;
        career.allTeams.push_back(makeTeam(club, "primera division", 69, 3, 3,
                                           "Balanced", "Equilibrado", 750000));
        career.allTeams.push_back(makeTeam("Rival de " + club,
                                           "primera division", 62, 3, 3,
                                           "Balanced", "Equilibrado", 390000));
        career.allTeams.front().addPlayer(makePlayer(player, "DEF", 67, 74, 22, 74, 76));
        career.setActiveDivision("primera division");
        career.myTeam = career.findTeamByName(club);
        expect(career.myTeam != nullptr, "La carrera ficticia debe controlar su club.");
        expect(career.saveCareer(), "La carrera ficticia debe guardarse fuera de saves/.");
    };

    saveSynthetic(firstPath, firstClub, firstPlayer, 2);
    saveSynthetic(secondPath, secondClub, secondPlayer, 5);

    // Verificar que las dos fuentes son validas antes de llamar a la interfaz.
    for (const string& path : {firstPath, secondPath}) {
        Career probe;
        probe.saveFile = path;
        expect(probe.loadCareer(), "El archivo ficticio debe cargarse antes de la prueba GUI.");
    }

    gui_win32::AppState state;
    const auto verifyDisplayedCareer = [&](const string& club,
                                           const string& ownPlayer,
                                           const string& otherPlayer,
                                           int season) {
        expect(state.currentPage == gui_win32::GuiPage::Dashboard,
               "Tras cargar debe abrirse el dashboard.");
        expect(state.career.myTeam && state.career.myTeam->name == club,
               "La carrera activa debe corresponder al archivo seleccionado.");
        expect(state.gameSetup.club == club,
               "La cabecera debe sincronizar el club cargado.");
        expect(state.career.currentSeason == season,
               "La temporada debe pertenecer a la carrera actual.");

        bool ownFound = false;
        bool otherFound = false;
        for (const Player& player : state.career.myTeam->players) {
            if (player.name == ownPlayer) ownFound = true;
            if (player.name == otherPlayer) otherFound = true;
        }
        expect(ownFound && !otherFound,
               "La plantilla debe pertenecer solamente a la carrera actual.");

        string displayedClub;
        for (const auto& metric : state.currentModel.metrics) {
            if (metric.label == "Club") displayedClub = metric.value;
        }
        expect(displayedClub == club,
               "El modelo visible del dashboard no puede conservar el club anterior.");
    };

    state.currentPage = gui_win32::GuiPage::Saves;
    state.selectedSavePath = firstPath;
    gui_win32::loadCareer(state);
    verifyDisplayedCareer(firstClub, firstPlayer, secondPlayer, 2);

    state.currentPage = gui_win32::GuiPage::Saves;
    state.selectedSavePath = secondPath;
    gui_win32::loadCareer(state);
    verifyDisplayedCareer(secondClub, secondPlayer, firstPlayer, 5);

    state.currentPage = gui_win32::GuiPage::Saves;
    state.selectedSavePath = firstPath;
    gui_win32::loadCareer(state);
    verifyDisplayedCareer(firstClub, firstPlayer, secondPlayer, 2);
}
#endif
void testDashboardMetricsExposeSquadKpis() {
    gui_win32::AppState state;
    state.currentPage = gui_win32::GuiPage::Dashboard;
    state.currentFilter = "Todo";
    state.career.allTeams.push_back(makeTeam("KPI Club", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 750000));
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("KPI Club");
    expect(state.career.myTeam != nullptr, "La prueba de KPIs necesita un club usuario.");

    Team& team = *state.career.myTeam;
    for (size_t i = 0; i < team.players.size(); ++i) {
        team.players[i].age = 20 + static_cast<int>(i % 7);
        team.players[i].currentForm = 60 + static_cast<int>(i % 11);
    }

    const gui_win32::GuiPageModel model = gui_win32::buildDashboardModel(state);

    auto metricValue = [&](const string& label) {
        for (const auto& metric : model.metrics) {
            if (metric.label == label) return metric.value;
        }
        return string();
    };

    expect(!metricValue("Presupuesto").empty(),
           "El dashboard debe mantener el presupuesto como KPI visual.");
    expect(!metricValue("Edad media").empty(),
           "El dashboard debe exponer la edad media como KPI visual.");
    expect(!metricValue("Forma media").empty(),
           "El dashboard debe exponer la forma media como KPI visual.");
}
void testDashboardActionCueHighlightsHardRisks() {
    gui_win32::AppState state;
    state.currentPage = gui_win32::GuiPage::Dashboard;
    state.currentFilter = "Todo";
    state.career.allTeams.push_back(makeTeam("Riesgo Club", "primera division", 66, 3, 3, "Balanced", "Equilibrado", 90000));
    state.career.allTeams.push_back(makeTeam("Riesgo Rival", "primera division", 70, 3, 3, "Pressing", "Presion alta", 700000));
    state.career.setActiveDivision("primera division");
    state.career.myTeam = state.career.findTeamByName("Riesgo Club");
    expect(state.career.myTeam != nullptr, "La prueba de proximas acciones necesita club usuario.");

    Team& team = *state.career.myTeam;
    state.career.boardConfidence = 38;
    state.career.boardWarningWeeks = 2;
    state.career.schedule = {{{0, 1}}};
    team.budget = 20000;
    team.players[0].injured = true;
    team.players[1].injured = true;
    team.players[2].matchesSuspended = 1;
    team.players[3].fitness = 55;
    team.players[4].fitness = 58;
    team.players[5].contractWeeks = 5;
    team.players[5].wage = 15000;
    state.career.addInboxItem(
        "Cockpit semanal: Directiva al frente | Directiva | Confianza 38/100 | Decision: Entrenar fuerte",
        "Centro semanal");

    const gui_win32::GuiPageModel model = gui_win32::buildDashboardModel(state);
    expect(model.footer.title == "ActionCuePanel",
           "El dashboard debe usar el panel de proximas acciones.");
    expect(!model.footer.rows.empty() &&
               model.footer.rows.front().size() >= 4 &&
               model.footer.rows.front()[2] == "Aplicar decision" &&
               model.footer.rows.front()[3].find("Cierre post-semana") != string::npos,
           "El cierre post-semana debe aparecer como primera accion ejecutable del dashboard.");

    string dump;
    for (const auto& row : model.footer.rows) {
        for (const auto& cell : row) dump += cell + "\n";
    }
    expect(dump.find("jugadores disponibles") != string::npos,
           "Proximas acciones debe avisar cuando la convocatoria queda corta.");
    expect(dump.find("Bajas acumuladas") != string::npos,
           "Proximas acciones debe agrupar lesiones y suspensiones.");
    expect(dump.find("Directiva bajo presion") != string::npos,
           "Proximas acciones debe detectar confianza baja o advertencias.");
    expect(dump.find("contrato") != string::npos,
           "Proximas acciones debe incluir contratos cortos.");

    expect(model.summary.content.find("Riesgos inmediatos") != string::npos,
           "El resumen de Inicio debe explicar los riesgos fuertes de la semana.");
    expect(model.summary.content.find("Cierre post-semana") != string::npos &&
               model.summary.content.find("Decision: Entrenar fuerte") != string::npos,
           "El dashboard debe mostrar el ultimo cierre semanal accionable en el resumen.");
    expect(model.detail.content.find("Cierre post-semana") != string::npos,
           "El panel de detalle debe repetir el cierre semanal junto al ultimo partido.");
}
#endif

void testIgnoredArchivedFoldersConfigSuppressesKnownWarnings() {
    const DataValidationReport report = buildRosterDataValidationReport();
    const string issueDump = joinLines(report.lines);
    expect(issueDump.find("AC Barnechea") == string::npos,
           "Las carpetas historicas ignoradas no deben seguir apareciendo como advertencias activas.");
}

void testTeamsTxtFolderAliasesDoNotTriggerOrphanWarnings() {
    const DataValidationReport report = buildRosterDataValidationReport();
    const string issueDump = joinLines(report.lines);
    expect(issueDump.find("Integridad liga | tercera division a | Futuro |") == string::npos,
           "Las entradas Display|Folder de teams.txt no deben marcar carpetas activas como huerfanas.");
    expect(issueDump.find("Integridad liga | tercera division b | Audax Paipote |") == string::npos,
           "Las entradas con alias de carpeta en teams.txt deben reconocerse en la auditoria.");
    expect(issueDump.find("Integridad liga | tercera division b | Rep?blica Ind. de Hualqui |") == string::npos,
           "Los nombres de carpeta configurados explicitamente en teams.txt deben evitar falsos positivos de integridad.");
}

void testNewCareersUseIndependentSaveFiles() {
    Career catalog;
    catalog.initializeLeague(true);

    string divisionId;
    string teamName;
    for (const auto& division : catalog.divisions) {
        vector<Team*> teams = catalog.getDivisionTeams(division.id);
        if (!teams.empty() && teams.front()) {
            divisionId = division.id;
            teamName = teams.front()->name;
            break;
        }
    }

    expect(!divisionId.empty() && !teamName.empty(),
           "La prueba de saves independientes necesita una division y club validos.");
    if (divisionId.empty() || teamName.empty()) return;

    Career career;
    const string managerName = "Manager Save Isolation";

    ServiceResult firstStart = startCareerService(career, divisionId, teamName, managerName);
    expect(firstStart.ok, "La primera carrera de la prueba debe iniciarse correctamente.");
    if (!firstStart.ok) return;

    const string firstSave = career.saveFile;
    expect(firstSave != "saves/career_save.txt",
           "Una carrera nueva debe recibir un archivo propio y no el save legacy compartido.");
    career.currentWeek = 4;
    expect(career.saveCareer(), "La primera carrera debe guardarse correctamente.");
    expect(pathExists(firstSave), "El primer archivo de carrera debe existir en disco.");

    ServiceResult secondStart = startCareerService(career, divisionId, teamName, managerName);
    expect(secondStart.ok, "La segunda carrera de la prueba debe iniciarse correctamente.");
    if (!secondStart.ok) {
        std::remove(resolveProjectPath(firstSave).c_str());
        std::remove((resolveProjectPath(firstSave) + ".bak").c_str());
        return;
    }

    const string secondSave = career.saveFile;
    expect(secondSave != firstSave,
           "Una nueva carrera no debe reutilizar ni sobrescribir el archivo de la carrera anterior.");
    career.currentWeek = 1;
    expect(career.saveCareer(), "La segunda carrera debe guardarse correctamente.");
    expect(pathExists(secondSave), "El segundo archivo de carrera debe existir en disco.");
    expect(pathExists(firstSave),
           "Guardar la segunda carrera no debe eliminar ni reemplazar el primer archivo.");

    Career firstLoaded;
    firstLoaded.saveFile = firstSave;
    expect(firstLoaded.loadCareer(), "La primera carrera debe seguir siendo cargable.");
    expect(firstLoaded.currentWeek == 4,
           "La primera carrera debe conservar su progreso después de guardar otra distinta.");

    Career secondLoaded;
    secondLoaded.saveFile = secondSave;
    expect(secondLoaded.loadCareer(), "La segunda carrera debe ser cargable desde su propio archivo.");
    expect(secondLoaded.currentWeek == 1,
           "La segunda carrera debe conservar su propio progreso independiente.");

    const string firstResolved = resolveProjectPath(firstSave);
    const string secondResolved = resolveProjectPath(secondSave);
    std::remove(firstResolved.c_str());
    std::remove((firstResolved + ".bak").c_str());
    std::remove(secondResolved.c_str());
    std::remove((secondResolved + ".bak").c_str());
}

void testRecoverBackupIntoIndependentCopy() {
    // FOOTBALLITO_RECOVERY_TEST_1453I
    // Esta prueba utiliza exclusivamente build-ci.
    const string primary =
        processScopedTestPath("build-ci/footballito_recovery_1453I.txt");
    const string absolutePrimary = resolveProjectPath(primary);
    const string absoluteBackup = absolutePrimary + ".bak";

    string stem = pathFilename(primary);
    const size_t extension = stem.find_last_of('.');
    if (extension != string::npos) stem.resize(extension);

    const string first = "build-ci/" + stem + "_recuperada_1.txt";
    const string second = "build-ci/" + stem + "_recuperada_2.txt";

    const vector<string> files = {
        absolutePrimary, absoluteBackup,
        absolutePrimary + ".tmp", absoluteBackup + ".tmp",
        resolveProjectPath(first), resolveProjectPath(second)
    };

    for (const string& path : files) {
        expect(!pathExists(path), "El escenario sintetico debe estar libre.");
    }

    struct Cleanup {
        vector<string> paths;
        ~Cleanup() {
            for (const string& path : paths) {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        }
    } cleanup{files};

    Career career;
    career.currentSeason = 2;
    career.currentWeek = 4;
    career.allTeams.push_back(
        makeTeam("Recuperable FC", "primera division",
                 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(
        makeTeam("Recuperable Rival", "primera division",
                 67, 3, 3, "Balanced", "Equilibrado", 650000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Recuperable FC");
    expect(career.myTeam != nullptr, "Falta el equipo sintetico.");
    career.saveFile = primary;

    expect(career.saveCareer(), "Primer guardado sintetico.");
    career.currentWeek = 5;
    expect(career.saveCareer(), "Segundo guardado sintetico.");

    auto readBytes = [](const string& path) {
        ifstream input(path, ios::binary);
        expect(input.is_open(), "No se pudo leer el archivo de prueba.");
        ostringstream output;
        output << input.rdbuf();
        return output.str();
    };

    const string backupBefore = readBytes(absoluteBackup);

    // FOOTBALLITO_GUI_QA_FIXTURE_1453L
    // Solo generar la muestra cuando se solicite expresamente.
    const char* fixtureRequest =
        std::getenv("FOOTBALLITO_GUI_FIXTURE_1453L");

    if (fixtureRequest && string(fixtureRequest) == "1") {
        const string demoRelative =
            "build-ci/footballito_gui_qa_1453L.txt";
        const string demoPrimary = resolveProjectPath(demoRelative);
        const string demoBackup = demoPrimary + ".bak";

        expect(!pathExists(demoPrimary) && !pathExists(demoBackup),
               "El escenario manual no debe sobrescribir archivos.");

        {
            ofstream output(demoPrimary, ios::binary | ios::trunc);
            expect(output.is_open(), "No se pudo crear el save ficticio.");
            output << "ARCHIVO SINTETICO DANADO 1453L\n";
            output.flush();
            expect(output.good(), "No se pudo escribir el save ficticio.");
        }

        {
            ofstream output(demoBackup, ios::binary | ios::trunc);
            expect(output.is_open(), "No se pudo crear el backup ficticio.");
            output.write(
                backupBefore.data(),
                static_cast<std::streamsize>(backupBefore.size()));
            output.flush();
            expect(output.good(), "No se pudo escribir el backup valido.");
        }

        Career damaged;
        damaged.saveFile = demoRelative;
        expect(!damaged.loadCareer(),
               "La muestra principal debe rechazarse.");

        Career validBackup;
        validBackup.saveFile = demoRelative + ".bak";
        expect(validBackup.loadCareer(),
               "El respaldo sintetico debe poder cargarse.");
        expect(validBackup.currentWeek == 4,
               "El respaldo debe conservar la semana ficticia 4.");
    }

    {
        ofstream damaged(absolutePrimary, ios::binary | ios::trunc);
        expect(damaged.is_open(), "Debe abrirse el archivo ficticio.");
        damaged << "ARCHIVO CORRUPTO DE PRUEBA\n";
        damaged.flush();
        expect(damaged.good(), "Debe completarse la corrupcion ficticia.");
    }

    const string primaryBefore = readBytes(absolutePrimary);
    Career invalid;
    invalid.saveFile = primary;
    expect(!invalid.loadCareer(), "El archivo ficticio corrupto debe rechazarse.");

    string recovered;
    expect(save_manager::recoverBackupCopy(primary, "build-ci", recovered),
           "Debe crear la primera copia del respaldo.");
    expect(std::filesystem::equivalent(
               resolveProjectPath(recovered), resolveProjectPath(first)),
           "La primera copia debe tener nombre unico.");
    expect(readBytes(absolutePrimary) == primaryBefore,
           "No se debe modificar el original danado.");
    expect(readBytes(absoluteBackup) == backupBefore,
           "No se debe modificar el respaldo original.");

    Career restored;
    restored.saveFile = recovered;
    expect(restored.loadCareer(), "La copia debe ser cargable.");
    expect(restored.currentWeek == 4,
           "La copia debe conservar la semana anterior.");

    string secondRecovered;
    expect(save_manager::recoverBackupCopy(primary, "build-ci", secondRecovered),
           "Debe permitirse otra copia independiente.");
    expect(std::filesystem::equivalent(
               resolveProjectPath(secondRecovered), resolveProjectPath(second)),
           "La segunda recuperacion no debe sobrescribir la primera.");
    expect(readBytes(resolveProjectPath(first)) == backupBefore,
           "La primera copia debe permanecer intacta.");

    {
        ofstream invalidBackup(absoluteBackup, ios::binary | ios::trunc);
        expect(invalidBackup.is_open(), "Debe abrirse el backup ficticio.");
        invalidBackup << "BACKUP INVALIDO DE PRUEBA\n";
        invalidBackup.flush();
        expect(invalidBackup.good(), "Debe completarse el fallo ficticio.");
    }

    string rejected;
    expect(!save_manager::recoverBackupCopy(primary, "build-ci", rejected),
           "Un backup invalido no debe recuperarse.");
    expect(rejected.empty(), "No debe devolverse una ruta falsa.");
    expect(readBytes(absolutePrimary) == primaryBefore,
           "El original debe seguir intacto.");
}

void testSaveCareerBackupFailurePreservesPrimary() {
    // FOOTBALLITO_SAFE_SAVE_TEST_1453D
    // Solo usa un archivo sintetico dentro de build-ci.
    const string relativePath =
        processScopedTestPath("build-ci/footballito_save_safety_1453D.txt");
    const string actualPath = resolveProjectPath(relativePath);
    const string backupPath = actualPath + ".bak";

    expect(!pathExists(actualPath) && !pathExists(backupPath),
           "El escenario sintetico debe comenzar sin archivos previos.");

    struct Cleanup {
        string path;
        ~Cleanup() {
            std::error_code ec;
            std::filesystem::remove(path + ".bak.tmp", ec);
            ec.clear();
            std::filesystem::remove(path + ".bak", ec);
            ec.clear();
            std::filesystem::remove(path + ".tmp", ec);
            ec.clear();
            std::filesystem::remove(path, ec);
        }
    } cleanup{actualPath};

    Career career;
    career.currentSeason = 2;
    career.currentWeek = 4;
    career.allTeams.push_back(
        makeTeam("Seguro FC", "primera division",
                 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(
        makeTeam("Seguro Rival", "primera division",
                 66, 2, 2, "Balanced", "Equilibrado", 650000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Seguro FC");
    expect(career.myTeam != nullptr, "Debe existir el club ficticio.");
    career.saveFile = relativePath;

    expect(career.saveCareer(), "El primer guardado debe funcionar.");

    auto readBytes = [&](const string& path) {
        ifstream input(path, ios::binary);
        expect(input.is_open(), "El archivo sintetico debe poder leerse.");
        ostringstream buffer;
        buffer << input.rdbuf();
        return buffer.str();
    };

    const string originalContents = readBytes(actualPath);
    expect(!originalContents.empty(), "El save inicial no debe estar vacio.");

    // Bloquear el destino del backup con un directorio sintetico.
    // Esto debe hacer fallar el segundo guardado sin tocar el principal.
    std::error_code createError;
    const bool directoryCreated =
        std::filesystem::create_directory(backupPath, createError);

    expect(directoryCreated && !createError,
           "Debe poderse preparar el fallo controlado de backup.");

    career.currentWeek = 5;
    expect(!career.saveCareer(),
           "El guardado debe fallar si no puede actualizar el backup.");

    expect(readBytes(actualPath) == originalContents,
           "El save principal debe mantenerse identico tras el fallo.");

    std::error_code removeError;
    const bool directoryRemoved =
        std::filesystem::remove(backupPath, removeError);

    expect(directoryRemoved && !removeError,
           "Debe poder retirarse el bloqueo sintetico.");

    expect(career.saveCareer(),
           "El guardado debe funcionar al retirar el bloqueo.");

    expect(pathExists(backupPath),
           "El guardado exitoso debe crear el backup.");

    Career previous;
    previous.saveFile = relativePath + ".bak";
    expect(previous.loadCareer(),
           "El backup debe ser una carrera realmente recuperable.");
    expect(previous.currentWeek == 4,
           "El backup debe conservar la version previa.");

    Career current;
    current.saveFile = relativePath;
    expect(current.loadCareer(),
           "El guardado nuevo debe poder cargarse.");
    expect(current.currentWeek == 5,
           "El principal debe conservar el progreso nuevo.");
}

void testSaveCareerCreatesBackup() {
    const string savePath = processScopedTestPath("saves/test_backup_save.txt");
    Career career;
    career.currentSeason = 3;
    career.currentWeek = 4;
    career.allTeams.push_back(makeTeam("Backup FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Backup Rival", "primera division", 66, 2, 2, "Balanced", "Equilibrado", 620000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Backup FC");
    expect(career.myTeam != nullptr, "La prueba de backup necesita club usuario.");
    career.saveFile = savePath;

    expect(career.saveCareer(), "El primer guardado debe completarse.");
    career.currentWeek = 5;
    expect(career.saveCareer(), "El segundo guardado debe completarse.");
    expect(pathExists(savePath + ".bak"),
           "El segundo guardado debe dejar un backup del save previo.");

    std::remove(savePath.c_str());
    std::remove((savePath + ".bak").c_str());
}

void testSaveCareerCreatesNestedDirectory() {
    const string saveDir = processScopedTestPath("saves/runtime_nested");
    const string savePath = saveDir + "/test_nested_save.txt";
    std::remove(savePath.c_str());
    std::remove((savePath + ".bak").c_str());

    Career career;
    career.currentSeason = 4;
    career.currentWeek = 9;
    career.allTeams.push_back(makeTeam("Nested FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Nested Rival", "primera division", 66, 2, 2, "Balanced", "Equilibrado", 620000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Nested FC");
    expect(career.myTeam != nullptr, "La prueba de directorio anidado necesita club usuario.");
    career.saveFile = savePath;

    expect(career.saveCareer(), "Guardar carrera debe crear tambien la carpeta del save si no existe.");
    expect(pathExists(savePath), "El save anidado debe quedar creado en disco.");

    Career loaded;
    loaded.saveFile = savePath;
    expect(loaded.loadCareer(), "La carga debe funcionar tambien desde el nuevo directorio anidado.");
    expect(loaded.myTeam != nullptr && loaded.myTeam->name == "Nested FC",
           "El save anidado debe restaurar correctamente el club controlado.");

    std::remove(savePath.c_str());
    std::remove((savePath + ".bak").c_str());
}

void testSaveCareerOverwriteDoesNotKeepTrailingBlocks() {
    const string savePath = processScopedTestPath("saves/test_overwrite_structure_save.txt");
    const string resolvedSavePath = resolveProjectPath(savePath);
    std::remove(resolvedSavePath.c_str());
    std::remove((resolvedSavePath + ".bak").c_str());

    Career large;
    large.currentSeason = 2;
    large.currentWeek = 6;
    large.allTeams.push_back(makeTeam("Grande FC", "primera division", 72, 3, 3, "Balanced", "Equilibrado", 900000));
    large.allTeams.push_back(makeTeam("Grande Rival", "primera division", 69, 3, 3, "Balanced", "Equilibrado", 820000));
    large.allTeams.push_back(makeTeam("Grande Tercero", "primera division", 67, 2, 2, "Balanced", "Equilibrado", 760000));
    large.setActiveDivision("primera division");
    large.myTeam = large.findTeamByName("Grande FC");
    expect(large.myTeam != nullptr, "La prueba de overwrite necesita club usuario en el save grande.");
    large.saveFile = savePath;
    expect(large.saveCareer(), "El save grande debe escribirse correctamente.");

    Career compact;
    compact.currentSeason = 3;
    compact.currentWeek = 2;
    compact.allTeams.push_back(makeTeam("Compacto FC", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 700000));
    compact.allTeams.push_back(makeTeam("Compacto Rival", "primera division", 66, 2, 2, "Balanced", "Equilibrado", 620000));
    compact.setActiveDivision("primera division");
    compact.myTeam = compact.findTeamByName("Compacto FC");
    expect(compact.myTeam != nullptr, "La prueba de overwrite necesita club usuario en el save compacto.");
    compact.saveFile = savePath;
    expect(compact.saveCareer(), "El save compacto debe sobrescribir el archivo previo.");

    vector<string> lines;
    expect(readTextFileLines(savePath, lines), "La prueba de overwrite necesita leer el save resultante.");

    int declaredTeams = -1;
    int declaredPlayers = 0;
    for (const string& line : lines) {
        if (line.rfind("TEAMS ", 0) == 0) declaredTeams = stoi(trim(line.substr(6)));
        if (line.rfind("PLAYERS ", 0) == 0) declaredPlayers += stoi(trim(line.substr(8)));
    }

    expect(declaredTeams == 2, "El save compacto debe declarar exactamente dos equipos.");
    expect(countLinesStartingWith(lines, "TEAM ") == declaredTeams,
           "El archivo final no debe conservar bloques TEAM sobrantes.");
    expect(countLinesStartingWith(lines, "ENDTEAM") == declaredTeams,
           "El archivo final no debe conservar cierres ENDTEAM sobrantes.");
    expect(countLinesStartingWith(lines, "PLAYER ") == declaredPlayers,
           "El archivo final no debe conservar lineas PLAYER sobrantes tras sobrescribir.");

    std::remove(resolvedSavePath.c_str());
    std::remove((resolvedSavePath + ".bak").c_str());
}

void testAppServiceReportsAreSeparatedFromMainOrchestrator() {
    const string reportsPath =
        resolveProjectPath("src/career/app_services_reports.cpp");

    expect(pathExists(reportsPath),
           "Los wrappers de reportes de app_services deben vivir en app_services_reports.cpp.");
}

void testAppServiceScoutingIsSeparatedFromMainOrchestrator() {
    const string scoutingPath =
        resolveProjectPath("src/career/app_services_scouting.cpp");

    expect(pathExists(scoutingPath),
           "Los servicios de scouting de app_services deben vivir en app_services_scouting.cpp.");
}

void testAppServiceTransfersAreSeparatedFromMainOrchestrator() {
    const string transfersPath =
        resolveProjectPath("src/career/app_services_transfers.cpp");

    expect(pathExists(transfersPath),
           "Los servicios de transferencias de app_services deben vivir en app_services_transfers.cpp.");
}
void testAppServiceClubIsSeparatedFromMainOrchestrator() {
    const string clubPath =
        resolveProjectPath("src/career/app_services_club.cpp");

    expect(pathExists(clubPath),
           "Los servicios de club y staff de app_services deben vivir en app_services_club.cpp.");
}

void testAppServiceManagerIsSeparatedFromMainOrchestrator() {
    const string managerPath =
        resolveProjectPath("src/career/app_services_manager.cpp");

    expect(pathExists(managerPath),
           "Los servicios de interaccion del manager de app_services deben vivir en app_services_manager.cpp.");
}
void testAppServiceWeeklyIsSeparatedFromMainOrchestrator() {
    const string weeklyPath =
        resolveProjectPath("src/career/app_services_weekly.cpp");

    expect(pathExists(weeklyPath),
           "Los servicios del centro semanal de app_services deben vivir en app_services_weekly.cpp.");
}

void testAppServiceCareerIsSeparatedFromMainOrchestrator() {
    const string careerPath =
        resolveProjectPath("src/career/app_services_career.cpp");

    expect(pathExists(careerPath),
           "Los servicios del ciclo de carrera de app_services deben vivir en app_services_career.cpp.");
}

void testGuiActionsRegisterCriticalEvents() {
    const string guiActionsPath = resolveProjectPath("src/gui/gui_actions.cpp");
    ifstream input(guiActionsPath, ios::binary);
    expect(input.is_open(), "La prueba de eventos criticos necesita leer gui_actions.cpp.");

    ostringstream buffer;
    buffer << input.rdbuf();
    const string source = buffer.str();

    expect(source.find("EventNotificationSystem::recordEvent") != string::npos,
           "gui_actions.cpp debe registrar eventos mediante EventNotificationSystem.");
    expect(source.find("recordCriticalGuiServiceEvent(result, title)") != string::npos,
           "Los ServiceResult fallidos de la GUI deben pasar por el registro de eventos criticos.");
    expect(source.find("Auditoria con fallas") != string::npos,
           "La auditoria fallida debe registrar una alerta critica desde la GUI.");
}
void testGuiKeyboardShortcutsAreIntegrated() {
    const string guiPath = resolveProjectPath("src/gui/gui.cpp");
    const string managementPath = resolveProjectPath("src/gui/gui_view_management.cpp");
    const string commonPath = resolveProjectPath("src/gui/gui_view_common.cpp");

    ifstream guiInput(guiPath, ios::binary);
    ifstream managementInput(managementPath, ios::binary);
    ifstream commonInput(commonPath, ios::binary);
    expect(guiInput.is_open() && managementInput.is_open() && commonInput.is_open(),
           "La prueba de atajos necesita leer los archivos principales de la GUI.");

    ostringstream guiBuffer;
    ostringstream managementBuffer;
    ostringstream commonBuffer;
    guiBuffer << guiInput.rdbuf();
    managementBuffer << managementInput.rdbuf();
    commonBuffer << commonInput.rdbuf();

    const string guiSource = guiBuffer.str();
    const string managementSource = managementBuffer.str();
    const string commonSource = commonBuffer.str();

    ifstream runtimeInput(resolveProjectPath("src/gui/gui_runtime.cpp"), ios::binary);
    ostringstream runtimeBuffer;
    runtimeBuffer << runtimeInput.rdbuf();
    const string runtimeSource = runtimeBuffer.str();
    expect(guiSource.find("setTransferSearchActive(state, true)") != string::npos &&
               guiSource.find("setTransferSearchActive(state, false)") != string::npos &&
               guiSource.find("setTransferSearchActive(*state, !state->globalSearchActive)") != string::npos,
           "Ctrl+F, Escape y el boton de Fichajes deben compartir la apertura y el cierre del buscador.");
    expect(runtimeSource.find("SetFocus(active ? state.globalSearchEdit : state.window)") != string::npos,
           "Al abrir la busqueda se debe enfocar el campo y al cerrarla devolver el foco a la ventana.");
    expect(guiSource.find("if (key == 'S')") != string::npos &&
               guiSource.find("runScoutingAction(state)") != string::npos,
           "El atajo S debe ejecutar scouting.");
    expect(guiSource.find("if (key == 'V')") != string::npos &&
               guiSource.find("runSellAction(state)") != string::npos,
           "El atajo V debe ejecutar la venta.");
    expect(guiSource.find("isEditControlFocused()") != string::npos,
           "Los atajos simples deben respetar los controles de edicion.");
    expect(managementSource.find("activeTransferFilters(state)") != string::npos &&
               managementSource.find("buildTransferTargets(state.career, strategy, filters)") != string::npos &&
               commonSource.find("state.globalSearchActive) return {{}, state.globalSearchQuery}") != string::npos,
           "La vista de fichajes debe enviar la consulta global al buscador.");
    expect(commonSource.find("PlayerSearchEngine::search(searchQuery)") != string::npos,
           "La lista de fichajes debe usar PlayerSearchEngine para la busqueda global.");
}
void testGuiPlayerContextMenuIsIntegrated() {
    const string guiPath = resolveProjectPath("src/gui/gui.cpp");
    const string runtimePath = resolveProjectPath("src/gui/gui_runtime.cpp");
    const string actionsPath = resolveProjectPath("src/gui/gui_actions.cpp");

    ifstream guiInput(guiPath, ios::binary);
    ifstream runtimeInput(runtimePath, ios::binary);
    ifstream actionsInput(actionsPath, ios::binary);
    expect(guiInput.is_open() && runtimeInput.is_open() && actionsInput.is_open(),
           "La prueba del menu contextual necesita leer los archivos principales de la GUI.");

    ostringstream guiBuffer;
    ostringstream runtimeBuffer;
    ostringstream actionsBuffer;
    guiBuffer << guiInput.rdbuf();
    runtimeBuffer << runtimeInput.rdbuf();
    actionsBuffer << actionsInput.rdbuf();

    const string guiSource = guiBuffer.str();
    const string runtimeSource = runtimeBuffer.str();
    const string actionsSource = actionsBuffer.str();

    expect(guiSource.find("NM_RCLICK") != string::npos &&
               guiSource.find("handlePlayerContextMenu(*state") != string::npos,
           "Las listas de jugadores deben manejar clic derecho mediante un handler dedicado.");
    expect(runtimeSource.find("playerContextMenuProc") != string::npos &&
               runtimeSource.find("CreateWindowExW") != string::npos &&
               runtimeSource.find("drawRoundedPanel") != string::npos,
           "El menu contextual debe usar un popup personalizado con el estilo visual del juego.");
    expect(runtimeSource.find("CreatePopupMenu") == string::npos &&
               runtimeSource.find("TrackPopupMenu") == string::npos,
           "El menu contextual no debe depender del menu nativo clasico de Windows.");
    expect(runtimeSource.find("ListView_SetItemState") != string::npos,
           "El clic derecho debe seleccionar primero la fila sobre la que se hizo clic.");
    expect(runtimeSource.find("runBuyAction(state)") != string::npos &&
               runtimeSource.find("runSellAction(state)") != string::npos &&
               runtimeSource.find("runRenewAction(state)") != string::npos &&
               runtimeSource.find("runShortlistAction(state)") != string::npos,
           "El menu contextual debe reutilizar las acciones reales ya existentes.");

    const size_t targetStart = actionsSource.find("bool selectedTransferTarget(");
    const size_t targetEnd = actionsSource.find("bool selectedManagedPlayerName(", targetStart);
    expect(targetStart != string::npos && targetEnd != string::npos,
           "Las acciones de mercado deben compartir la validacion del objetivo.");
    const string selection = actionsSource.substr(targetStart, targetEnd - targetStart);
    expect(selection.find("selectedListViewRow(state.tableList)") != string::npos &&
               selection.find("listViewText(state.tableList, row, 0)") != string::npos &&
               selection.find("listViewText(state.tableList, row, 10)") != string::npos &&
               selection.find("playerName == state.selectedTransferPlayer") != string::npos &&
               selection.find("sellerTeamName == state.selectedTransferClub") != string::npos,
           "El objetivo debe coincidir con el jugador y el club de la fila visible.");
    for (const string action : {"runShortlistAction", "runBuyAction", "runLoanAction", "runPreContractAction"}) {
        const size_t start = actionsSource.find("void " + action + "(");
        const size_t end = actionsSource.find("\n}", start);
        expect(start != string::npos && end != string::npos &&
                   actionsSource.substr(start, end - start).find("selectedTransferTarget(state,") != string::npos,
               action + " debe validar la seleccion real del mercado.");
    }
}
void testProjectPathsResolveFromNestedWorkingDirectory() {
    const string probeRoot = processScopedTestPath("saves/runtime_cwd_probe");
    const string probeDir = resolveProjectPath(joinPath(probeRoot, "nested"));
    expect(ensureDirectory(probeDir), "La prueba de cwd necesita crear un directorio de trabajo anidado.");

    const string probeSettingsPath = joinPath(probeRoot, "settings_probe.cfg");
    const string resolvedProbeSettingsPath = resolveProjectPath(probeSettingsPath);
    std::remove(resolvedProbeSettingsPath.c_str());

    {
        ScopedCurrentDirectory cwd(probeDir);
        expect(cwd.valid, "La prueba de rutas necesita cambiar el directorio actual.");

        vector<string> lines;
        expect(readTextFileLines("data/configs/league_registry.csv", lines) && lines.size() > 1,
               "La lectura de configs debe seguir funcionando fuera de la raiz del repo.");

        GameSettings saved;
        saved.volume = 25;
        saved.menuThemeId = "path-probe";
        expect(game_settings::saveToDisk(saved, probeSettingsPath),
               "Los settings deben poder guardarse con cwd anidado.");

        GameSettings loaded;
        loaded.volume = 70;
        loaded.menuThemeId = "default";
        expect(game_settings::loadFromDisk(loaded, probeSettingsPath),
               "Los settings deben poder cargarse con cwd anidado.");
        expect(loaded.volume == 25 && loaded.menuThemeId == "path-probe",
               "La persistencia de settings debe resolverse contra la raiz del proyecto.");

        Career career;
        career.initializeLeague(true);
        expect(!career.divisions.empty(),
               "La carga de divisiones no debe depender del directorio de trabajo.");
    }

    std::remove(resolvedProbeSettingsPath.c_str());
}

void testCareerRuntimeScopeRestoresContext() {
    g_runtimeMessagesA.clear();
    g_runtimeMessagesB.clear();

    const LiveMatchStateCallback liveMatchProbe =
        +[](const std::string&,
            const std::string&,
            const match_engine::InteractiveMatchState&) {};

    const LiveMatchDecisionCallback liveMatchDecisionProbe =
        +[](const match_engine::InteractiveMatchState&) {
            return match_engine::ManagerDecision{};
        };

    const CareerRuntimeContext previous = currentCareerRuntimeContext();
    setUiMessageCallback(collectRuntimeMessageA);
    setIdleCallback(idleRuntimeProbe);
    setLiveMatchStateCallback(nullptr);
    setLiveMatchDecisionCallback(nullptr);
    setWeekSimulationPresentation(WeekSimulationPresentation::Compact);

    CareerRuntimeContext scoped = currentCareerRuntimeContext();
    scoped.uiMessage = collectRuntimeMessageB;
    scoped.idle = nullptr;
    scoped.liveMatchState = liveMatchProbe;
    scoped.liveMatchDecision = liveMatchDecisionProbe;
    scoped.presentation = WeekSimulationPresentation::Detailed;

    {
        ScopedCareerRuntimeContext runtimeScope(scoped);
        expect(uiMessageCallback() == collectRuntimeMessageB,
               "El contexto de runtime activo debe exponer el callback de UI scoped.");
        expect(idleCallback() == nullptr,
               "El scope debe poder anular callbacks temporales sin tocar el default externo.");
        expect(liveMatchStateCallback() == liveMatchProbe,
               "El scope debe exponer el callback temporal de partido en vivo.");
        expect(liveMatchDecisionCallback() == liveMatchDecisionProbe,
               "El scope debe exponer el callback temporal de decisiones del partido.");
        expect(weekSimulationPresentation() == WeekSimulationPresentation::Detailed,
               "La presentacion scoped debe sobreescribir la del runtime base.");
        emitUiMessage("scope");
    }

    expect(uiMessageCallback() == collectRuntimeMessageA,
           "Al salir del scope debe restaurarse el callback de UI previo.");
    expect(idleCallback() == idleRuntimeProbe,
           "Al salir del scope debe restaurarse el idle callback previo.");
    expect(liveMatchStateCallback() == nullptr,
           "Al salir del scope debe restaurarse el callback previo de partido en vivo.");
    expect(liveMatchDecisionCallback() == nullptr,
           "Al salir del scope debe restaurarse el callback previo de decisiones del partido.");
    expect(weekSimulationPresentation() == WeekSimulationPresentation::Compact,
           "La presentacion previa debe restaurarse tras destruir el scope.");

    emitUiMessage("default");
    expect(g_runtimeMessagesB.size() == 1 && g_runtimeMessagesB[0] == "scope",
           "El mensaje scoped debe ir solo al colector temporal.");
    expect(g_runtimeMessagesA.size() == 1 && g_runtimeMessagesA[0] == "default",
           "El callback base debe volver a recibir mensajes tras cerrar el scope.");

    setUiMessageCallback(previous.uiMessage);
    setIdleCallback(previous.idle);
    setLiveMatchStateCallback(previous.liveMatchState);
    setLiveMatchDecisionCallback(previous.liveMatchDecision);
    setIncomingOfferDecisionCallback(previous.incomingOfferDecision);
    setContractRenewalDecisionCallback(previous.contractRenewalDecision);
    setManagerJobSelectionCallback(previous.managerJobSelection);
    setWeekSimulationPresentation(previous.presentation);
}

bool renewSelectedContractForRegression(const Career&, const Team&,
                                        const Player& player, long long, int, long long) {
    return player.name == "Renovacion Prueba";
}

void testWeeklyContractRegressionBaseline() {
    Career career;
    career.allTeams.push_back(makeTeam("Contratos Local", "primera division", 70, 3, 3,
                                      "Balanced", "Equilibrado", 10000000));
    career.allTeams.push_back(makeTeam("Contratos Rival", "primera division", 68, 3, 3,
                                      "Balanced", "Equilibrado", 10000000));
    career.setActiveDivision("primera division");
    career.schedule.assign(2, vector<pair<int, int>>{});
    career.myTeam = career.findTeamByName("Contratos Local");
    Team* rival = career.findTeamByName("Contratos Rival");
    career.managerName = "Manager Contratos";
    career.currentSeason = 1;
    career.currentWeek = 1;

    expect(career.myTeam != nullptr && rival != nullptr,
           "La prueba contractual necesita ambos equipos.");

    for (auto& team : career.allTeams) {
        for (auto& player : team.players) {
            player.contractWeeks = 104;
            player.wantsToLeave = false;
        }
    }

    career.myTeam->players.pop_back();

    Player renewed = makePlayer("Renovacion Prueba", "MED", 75, 82, 25, 78, 80);
    renewed.contractWeeks = 1;
    renewed.wage = 10000;
    career.myTeam->addPlayer(renewed);

    Player departing = makePlayer("Salida Prueba", "DEL", 68, 75, 27, 76, 78);
    departing.contractWeeks = 1;
    departing.wage = 10000;
    career.myTeam->addPlayer(departing);

    Player rivalDeparting = makePlayer("Salida Rival Prueba", "DEF", 67, 74, 28, 75, 77);
    rivalDeparting.contractWeeks = 1;
    rival->addPlayer(rivalDeparting);
    rival->budget = 0;

    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.contractRenewalDecision = renewSelectedContractForRegression;
    runtime.presentation = WeekSimulationPresentation::Compact;

    setRandomSeed(29);
    {
        ScopedCareerRuntimeContext runtimeScope(runtime);
        simulateCareerWeek(career);
    }
    resetRandomSeed();

    const auto containsPlayer = [](const Team& team, const string& name) {
        return any_of(team.players.begin(), team.players.end(),
                      [&](const Player& player) { return player.name == name; });
    };

    expect(containsPlayer(*career.myTeam, "Renovacion Prueba"),
           "El jugador que acepta renovar debe permanecer en el club.");
    expect(!containsPlayer(*career.myTeam, "Salida Prueba"),
           "El jugador que rechaza renovar debe abandonar el club.");
    expect(!containsPlayer(*rival, "Salida Rival Prueba"),
           "El rival sin presupuesto debe perder al jugador cuyo contrato vence.");

    const auto renewedIt = find_if(
        career.myTeam->players.begin(), career.myTeam->players.end(),
        [](const Player& player) { return player.name == "Renovacion Prueba"; });
    expect(renewedIt != career.myTeam->players.end() && renewedIt->contractWeeks > 1,
           "La renovacion debe asignar un nuevo plazo contractual.");
}
void testWeeklyPhysicalStateRegressionBaseline() {
    Career career;
    // Evaluar siete días completos. La primera jornada de enero solo dura tres.
    career.currentDate={2026,2,2};
    career.currentDay=1;
    career.allTeams.push_back(makeTeam("Fisico Local", "primera division", 70, 3, 3,
                                      "Balanced", "Equilibrado", 5000000));
    career.allTeams.push_back(makeTeam("Fisico Rival", "primera division", 68, 3, 3,
                                      "Balanced", "Equilibrado", 5000000));
    career.setActiveDivision("primera division");
    career.schedule.assign(2, vector<pair<int, int>>{});
    career.myTeam = career.findTeamByName("Fisico Local");
    Team* rival = career.findTeamByName("Fisico Rival");
    career.managerName = "Manager Fisico";
    career.currentSeason = 1;
    career.currentWeek = 1;
    career.cupActive = false;

    expect(career.myTeam != nullptr && rival != nullptr,
           "La prueba fisica necesita dos equipos.");

    for (auto& team : career.allTeams) {
        team.trainingFocus = "Recuperacion";
        for (auto& player : team.players) {
            player.contractWeeks = 104;
            player.wantsToLeave = false;
        }

        team.players[0].matchesSuspended = 2;

        team.players[1].injured = true;
        team.players[1].injuryWeeks = 10;
        team.players[1].injuryType = "Distension";
        team.players[1].age = 27;

        team.players[2].stamina = 85;
        team.players[2].fitness = 30;
        team.players[2].fatigueLoad = 80;
    }

    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.presentation = WeekSimulationPresentation::Compact;

    setRandomSeed(23);
    {
        ScopedCareerRuntimeContext runtimeScope(runtime);
        simulateCareerWeek(career);
    }
    resetRandomSeed();

    for (const Team* team : {career.myTeam, rival}) {
        expect(team->players[0].matchesSuspended == 1,
               "La suspension previa debe descontarse una sola vez.");
        expect(team->players[1].injured &&
                   team->players[1].injuryWeeks > 0 &&
                   team->players[1].injuryWeeks < 10,
               "La lesion prolongada debe avanzar hacia su recuperacion.");
        expect(team->players[2].fitness > 30,
               "La condicion fisica debe mejorar durante la semana.");
        expect(team->players[2].fatigueLoad < 80,
               "La recuperacion semanal debe reducir la fatiga.");
    }

    for (const Team* team : {career.myTeam, rival}) {
        expect(team->players[0].matchesSuspended == 1,
               "Regresion fisica: la suspension debe quedar en 1.");
        expect(team->players[1].injuryWeeks == 7,
               "Regresion fisica: la lesion debe quedar en 7 semanas.");
        expect(team->players[2].fitness == 44,
               "Regresion fisica: la condicion fisica debe quedar en 44.");
        expect(team->players[2].fatigueLoad == 58,
               "Regresion fisica: la fatiga debe quedar en 58.");
    }
    std::cout << "[PHYSICAL_BASELINE] local: suspension "
              << career.myTeam->players[0].matchesSuspended
              << ", lesion " << career.myTeam->players[1].injuryWeeks
              << ", fitness " << career.myTeam->players[2].fitness
              << ", fatiga " << career.myTeam->players[2].fatigueLoad
              << " | rival: suspension " << rival->players[0].matchesSuspended
              << ", lesion " << rival->players[1].injuryWeeks
              << ", fitness " << rival->players[2].fitness
              << ", fatiga " << rival->players[2].fatigueLoad << '\n';
}
void testBackgroundDivisionWeekRegressionBaseline() {
    setRandomSeed(31);
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 4;
    // Esta referencia con semilla fija simula toda la jornada pendiente el domingo.
    // Así conserva el orden del calendario de Primera B.
    career.currentDate = {2026, 2, 22};
    career.currentDay = 7;
    career.cupActive = false;

    career.divisions.push_back({"primera division", "data/LigaChilena/primera division", "Primera Division"});
    career.divisions.push_back({"primera b", "data/LigaChilena/primera b", "Primera B"});

    for (int i = 0; i < 4; ++i) {
        career.allTeams.push_back(makeTeam(
            "Principal " + to_string(i), "primera division",
            70 - i, 3, 3, "Balanced", "Equilibrado", 5000000));
    }
    for (int i = 0; i < 4; ++i) {
        career.allTeams.push_back(makeTeam(
            "Secundario " + to_string(i), "primera b",
            65 - i, 3, 3, "Balanced", "Equilibrado", 4000000));
    }

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Principal 0");

    expect(career.myTeam != nullptr, "La prueba necesita un club de usuario.");
    expect(career.schedule.size() >= 4, "La liga principal necesita al menos cuatro fechas.");
    expect(career.getDivisionTeams("primera b").size() == 4,
           "La division secundaria debe contener cuatro clubes.");

    for (auto& team : career.allTeams) {
        for (auto& player : team.players) {
            player.contractWeeks = 104;
            player.wantsToLeave = false;
        }
    }

    setRandomSeed(31);
    {
        CareerRuntimeContext runtime = currentCareerRuntimeContext();
        runtime.presentation = WeekSimulationPresentation::Compact;
        ScopedCareerRuntimeContext scope(runtime);
        simulateCareerWeek(career);
    }
    resetRandomSeed();

    for (int i = 0; i < 4; ++i) {
        const Team* team = career.findTeamByName("Secundario " + to_string(i));
        expect(team != nullptr, "No debe desaparecer un club secundario.");

        const int played = team->wins + team->draws + team->losses;
        expect(played == 1,
               "Cada club secundario debe disputar exactamente un partido semanal.");
    }

    bool hasBackgroundHeadline = false;
    for (const auto& news : career.newsFeed) {
        if (news.find("[Mundo]") != string::npos &&
            news.find("Primera B") != string::npos &&
            news.find(" pts") != string::npos) {
            hasBackgroundHeadline = true;
            break;
        }
    }
    expect(hasBackgroundHeadline,
           "La cuarta semana debe generar un titular de Primera B.");

    const char* expectedFormations[] = {"3-5-2", "5-3-2", "3-4-3", "4-4-2"};
    for (int i = 0; i < 4; ++i) {
        const Team* team = career.findTeamByName("Secundario " + to_string(i));
        expect(team->formation == expectedFormations[i],
               "Los clubes de otras divisiones tambien deben adaptar sus esquemas.");
        expect(team->wins == 0 && team->draws == 1 &&
                   team->losses == 0 && team->points == 1,
               "Regresion secundaria: deben conservarse los resultados y puntos originales.");
    }
    std::cout << "[BACKGROUND_BASELINE]";
    for (int i = 0; i < 4; ++i) {
        const Team* team = career.findTeamByName("Secundario " + to_string(i));
        std::cout << " | " << team->name
                  << ": " << team->wins << "V "
                  << team->draws << "E "
                  << team->losses << "D "
                  << team->points << "pts";
    }
    std::cout << '\n';
}
void testRestCalendarLeagueAndCup() {
    using namespace footballito_calendar;
    Career c;
    prepareDistributedLeagueWeek(c);
    const auto fixture=c.schedule[1][4];
    c.myTeam=c.getActiveTeamAt(fixture.first);
    c.syncActiveHumanManager();
    Team* visitor=c.getActiveTeamAt(fixture.second);
    Team* rival=c.getDivisionTeams("primera b").front();
    c.cups.national=true;
    c.cupActive=true;
    c.cupRound=0;
    c.cupRemainingTeams={c.myTeam->name,rival->name};
    expect(leagueWeekday(1,2,4,7)==1 && season_cup::draw(c,0),"Cruce nominal de lunes y copa pendiente.");
    const int rescheduled=pendingWeekday(c,2,4);
    const int rest=(rescheduled-3)*1440+kickoff(1,2,c.myTeam->name)-cupKickoff;
    expect(rest>=minimumRest && rescheduled<=7 && !canPlayManagedMatchToday(c),
           "La liga se debe mover a un horario seguro para los dos clubes.");
    auto next=nextManagedFixture(c);
    expect(next.cup && next.opponent==rival && fixtureDateLabel(c,next)=="Mié 04/02/2026 20:30",
           "La primera fecha de Copa Chile es el miércoles después del estreno de liga.");
    CareerRuntimeContext runtime=currentCareerRuntimeContext();
    runtime.presentation=WeekSimulationPresentation::Compact;
    ScopedCareerRuntimeContext scope(runtime);
    expect(simulateCareerDayService(c).ok && simulateCareerDayService(c).ok &&
           string(advanceButtonLabel(c))=="Jugar copa" && !canPlayManagedLeagueMatchToday(c),
           "El miércoles se ofrece la copa una sola vez.");
    expect(playScheduledCareerMatchService(c).ok && c.currentDate.day==4 && !canPlayManagedMatchToday(c) &&
           !leagueResult(c,2,*c.myTeam,*visitor) && pendingWeekday(c,2,4)==rescheduled,
           "Disputar la copa no adelanta el día ni cambia la nueva fecha de liga.");
    ostringstream bytes;
    expect(save_serialization::serializeCareer(bytes,c),"Guardar después del miércoles.");
    istringstream data(bytes.str());
    Career loaded;
    expect(save_serialization::deserializeCareer(data,loaded) && loaded.myTeam &&
           pendingWeekday(loaded,2,4)==rescheduled && !season_cup::today(loaded),
           "La reprogramación se mantiene al cargar y la copa no se repite.");
    simulateCareerWeek(loaded);
    int cups=0,league=0;
    for (const auto& m:loaded.worldMatchHistory) {
        if (m.homeTeam!=loaded.myTeam->name && m.awayTeam!=loaded.myTeam->name) continue;
        if (m.competition=="Copa Chile") ++cups;
        if (m.competition=="Liga") {
            ++league;
            expect(m.playedDate==to_string(1+rescheduled)+"/2/2026","Fecha real de liga reprogramada.");
        }
    }
    expect(cups==1 && league==1,"Un partido por competición al combinar avance diario y semanal.");
}

void testRestAcrossWeeksAndRotations() {
    using namespace footballito_calendar;
    Career c;
    prepareDistributedLeagueWeek(c);
    auto* host=c.getActiveTeamAt(c.schedule[1][4].first);
    auto* away=c.getActiveTeamAt(c.schedule[1][4].second);
    WorldMatchRecord previous;
    previous.season=1; previous.week=1; previous.playedDate="1/2/2026";
    previous.competition="Liga"; previous.homeTeam="Domingo"; previous.awayTeam=away->name;
    for (int i=0;i<100 && kickoff(1,1,previous.homeTeam)!=1230;++i)
        previous.homeTeam="Domingo "+to_string(i);
    expect(matchTime(previous)==1230,"El partido anterior comienza a las 20:30.");
    c.worldMatchHistory.push_back(previous);
    const int day=pendingWeekday(c,2,4);
    expect(day*1440+kickoff(1,2,host->name)-1230>=minimumRest &&
           (day-1)*1440+kickoff(1,2,host->name)-1230<minimumRest,
           "Tras una visita el domingo de noche se elige el primer día con 72 horas de margen.");
    expect(pendingWeekday(c,2,5)==leagueWeekday(1,2,5,7),"Los clubes sin conflicto conservan su fecha.");
    c.currentDate={2026,2,4};
    away->rotationPolicy="Titulares";
    c.myTeam->rotationPolicy="Titulares";
    {
        MatchRotation cpu(c,*away,cupKickoff),human(c,*c.myTeam,cupKickoff);
        expect(away->rotationPolicy=="Rotacion" && c.myTeam->rotationPolicy=="Titulares",
               "La IA rota en una semana corta y el usuario conserva su elección.");
    }
    expect(away->rotationPolicy=="Titulares","La rotación temporal no se guarda como política permanente.");
}

void testGradualRestRecovery() {
    using namespace footballito_calendar;
    Career c;
    prepareDistributedLeagueWeek(c);
    auto& p=c.myTeam->players.front();
    p.stamina=90; p.fitness=25; p.fatigueLoad=66;
    c.myTeam->trainingFocus="Recuperacion";
    const auto advance=[&](int n){while(n-->0) expect(advanceDay(c),"Avanzar día de recuperación.");};
    advance(3);
    const int afterThree=p.fitness, fatigue=p.fatigueLoad;
    expect(afterThree>25 && fatigue<66 && c.currentDate.day==5,"Hay recuperación antes del cierre semanal.");
    advance(4);
    expect(p.fitness>afterThree && p.fitness<=p.stamina && p.fatigueLoad<fatigue,
           "Una semana de descanso recupera más que tres días y respeta la resistencia.");
}

void testNationalCupDrawAndSave() {
    Career c;
    c.initializeLeague(true);
    c.setActiveDivision("primera division");
    c.myTeam=c.getActiveTeamAt(0);
    c.managerName="Copa Chile 2026";
    c.currentWeek=1;
    c.currentSeason=1;
    c.currentDate={2026,1,1};
    c.initializeSeasonCup();
    expect(c.cups.national && c.cupRemainingTeams.size()==32 && season_cup::pairs(c)==16,
           "La Copa Chile reúne los 32 clubes de Primera y Primera B.");
    set<string> entrants(c.cupRemainingTeams.begin(),c.cupRemainingTeams.end());
    expect(entrants.size()==32 && !season_cup::scheduled(c),
           "Participantes únicos y sin partidos durante la pretemporada.");
    const auto groupGames=season_cup::nationalFixtures(c,1);
    expect(groupGames.size()==16 && groupGames.front().first=="San Marcos de Arica" &&
           groupGames.front().second=="Club Deportes Iquique",
           "La primera jornada conserva los ocho grupos oficiales.");
    expect(!season_cup::draw(c,0),"La Copa Chile actual no usa sorteo de cruces.");
    ostringstream encoded;
    expect(save_serialization::serializeCareer(encoded,c),"Guardar la fase de grupos.");
    Career loaded;
    istringstream input(encoded.str());
    expect(save_serialization::deserializeCareer(input,loaded) && loaded.myTeam &&
           loaded.cups.national && loaded.cupRemainingTeams==c.cupRemainingTeams &&
           season_cup::nationalFixtures(loaded,1)==groupGames,
           "La fase de grupos se conserva al cargar.");
    loaded.currentDate={2026,2,4};
    loaded.currentWeek=2;
    expect(season_cup::nextWeek(loaded)==2 && season_cup::today(loaded),
           "La primera fecha se juega el miércoles posterior al inicio de liga.");
    loaded.myTeam=loaded.findTeamByName("San Marcos de Arica");
    expect(season_cup::opponentToday(loaded)==loaded.findTeamByName("Club Deportes Iquique"),
           "El rival de grupo coincide con la programación.");
}

void testNationalCupShortCalendar() {
    Career c;
    c.initializeLeague(true);
    c.setActiveDivision("tercera division b");
    c.myTeam=c.getActiveTeamAt(0);
    c.managerName="Copa";
    c.currentSeason=1;
    c.currentWeek=1;
    c.currentDate={2026,2,4};
    c.initializeSeasonCup();
    CareerRuntimeContext runtime=currentCareerRuntimeContext();
    runtime.presentation=WeekSimulationPresentation::Compact;
    ScopedCareerRuntimeContext scope(runtime);
    int played=0;
    for (int round=1;round<=13;++round) {
        const int target=round;
        footballito_calendar::Date date;
        expect(footballito_calendar::projectedLeagueMatchDate(c.currentDate,c.currentWeek,target,date,3),
               "La siguiente eliminatoria tiene un miércoles disponible.");
        c.currentDate=date;
        c.currentWeek=target;
        expect(c.cups.national && season_cup::scheduled(c),
               "Cada ronda debe tener fecha en la temporada corta r="+to_string(round)+
               " target="+to_string(target)+" week="+to_string(c.currentWeek)+
               " played="+to_string(c.cups.playedWeek)+" date="+to_string(c.currentDate.day));
        played+=season_cup::pairs(c);
        CareerService(c).simulateSeasonCupRound();
        CareerService(c).simulateSeasonCupRound();
        expect(c.cupRound==round && c.cups.playedWeek==target &&
               season_cup::results(c).size()==static_cast<size_t>(played),
               "Cada jornada de Copa Chile se disputa una sola vez r="+to_string(round)+
               " cupRound="+to_string(c.cupRound)+" resultados="+to_string(season_cup::results(c).size())+
               " esperados="+to_string(played));
    }
    expect(played==125 && !c.cupActive && !c.cupChampion.empty() && c.cups.honours.size()==1 &&
           c.cups.honours.front().competition=="Copa Chile","Final y premiación de Copa Chile.");
    for (const Team& t:c.allTeams)
        expect(!t.points && !t.goalsFor && !t.goalsAgainst && !t.wins && !t.losses && !t.draws,
               "La copa no cambia la tabla de liga.");
    ostringstream data;
    expect(save_serialization::serializeCareer(data,c),"Guardar copa finalizada.");
    Career loaded;
    istringstream saved(data.str());
    expect(save_serialization::deserializeCareer(saved,loaded) && !loaded.cupActive &&
           loaded.cupChampion==c.cupChampion && loaded.cups.honours.size()==1 &&
           loaded.cups.honours.front().detail==c.cups.honours.front().detail,
           "Cargar una copa finalizada conserva el campeón y la ceremonia sin reiniciarla.");
}

void testNationalCupDatesDoNotCollideWithLeague() {
    using namespace footballito_calendar;
    Career c;
    c.initializeLeague(true);
    c.setActiveDivision("primera division");
    c.myTeam=c.getActiveTeamAt(0);
    c.managerName="Copa Chile fechas";
    c.currentSeason=1;
    c.currentWeek=1;
    c.currentDate={2026,1,1};
    c.initializeSeasonCup();
    CareerRuntimeContext runtime=currentCareerRuntimeContext();
    runtime.presentation=WeekSimulationPresentation::Compact;
    ScopedCareerRuntimeContext scope(runtime);
    const set<int> nationalWeeks{2,3,4,5,6,7,9,10,11,12,13,14,16};
    for (const int week:c.cups.league.weeks)
        expect(!nationalWeeks.count(week),"La Copa de la Liga no debe compartir semana con la Copa de Chile: "+to_string(week));
    int checked=0;
    for (int round=1;round<=13;++round) {
        const int week=season_cup::nextWeek(c);
        expect(week>0 && week<=static_cast<int>(c.schedule.size()),
               "Cada jornada de Copa Chile debe tener una semana valida.");
        Date cupDate=leagueStart;
        const int offset=7*(week-1)+3-dayOfWeek(leagueStart);
        for (int day=0;day<offset;++day) expect(advanceOneDay(cupDate),"Fecha de copa valida.");
        c.currentWeek=week;
        c.currentDate=cupDate;
        const auto& leagueRound=c.schedule[static_cast<size_t>(week-1)];
        for (size_t i=0;i<leagueRound.size();++i) {
            auto* home=c.getActiveTeamAt(leagueRound[i].first);
            auto* away=c.getActiveTeamAt(leagueRound[i].second);
            if (!home || !away || (!season_cup::inRound(c,home) && !season_cup::inRound(c,away))) continue;
            const int leagueDay=pendingWeekday(c,week,i);
            expect(leagueDay!=3,"Liga y Copa Chile no pueden jugarse el mismo miercoles.");
            const int leagueKickoff=kickoff(c.currentSeason,week,home->name);
            expect((leagueDay-3)*1440+leagueKickoff-cupKickoff>=minimumRest,
                   "La reprogramacion debe conservar 72 horas de descanso.");
            ++checked;
        }
        CareerService(c).simulateSeasonCupRound();
    }
    expect(checked>0,"La verificacion debe revisar partidos de liga de los clubes de Copa Chile.");
    expect(!c.cupActive && !c.cupChampion.empty(),"La verificacion debe completar la Copa Chile.");
}

void prepareDomesticSeason(Career& c) {
    c.initializeLeague(true);
    c.setActiveDivision("primera division");
    c.myTeam=c.findTeamByName("Huachipato FC");
    c.managerName="Copas";
    c.currentWeek=1;
    c.currentSeason=1;
    c.currentDate={2026,1,1};
    c.resetSeason();
    expect(c.myTeam && c.cups.league.seeds.size()==16,"Los 16 equipos de Primera tienen Copa de la Liga.");
}

void testSupercupAndDouble() {
    for (bool repeated:{false,true}) {
        Career c;
        prepareDomesticSeason(c);
        c.currentWeek=30;
        c.currentDate={2026,8,23};
        c.cupActive=false;
        c.cupChampion="CD Cobreloa";
        auto* second=c.findTeamByName("Coquimbo Unido");
        c.cups.league.champion=repeated?second->name:"CD Palestino";
        c.cups.league.finalists={c.cups.league.champion,"CD Cobresal"};
        season_cup::finishSeason(c,c.myTeam,second);
        season_cup::finishSeason(c,c.myTeam,second);
        const auto& s=c.cups.super;
        expect(s.year==2027 && s.clubs[0]==c.myTeam->name && s.clubs[1]==second->name &&
               s.clubs[2]=="CD Cobreloa" && s.clubs[3]==(repeated?"CD Cobresal":"CD Palestino") &&
               set<string>(s.clubs.begin(),s.clubs.end()).size()==4,
               "Entra el campeón de Copa de la Liga, o el finalista si ya está clasificado.");
        expect(c.worldMatchHistory.empty() && !s.played && c.currentDate.month==8 &&
               domestic::superMatch(c,1).january==19 && domestic::superMatch(c,2).january==20 &&
               domestic::superMatch(c,3).january==24 && domestic::venue(c)=="Francisco Sánchez Rumoroso",
               "El cierre solo define clasificados para enero de la siguiente temporada.");
    }
}

void testSupercupJanuaryLive() {
    using namespace footballito_calendar;
    Career c;
    prepareDomesticSeason(c);
    static bool live=false;
    live=false;
    CareerRuntimeContext runtime=currentCareerRuntimeContext();
    runtime.presentation=WeekSimulationPresentation::MatchCenter;
    runtime.liveMatchState=[](const string& home,const string& away,const match_engine::InteractiveMatchState& match){
        if (match.minute==90 && home=="Huachipato FC" && away=="CD Universidad Católica") live=true;
    };
    runtime.liveMatchDecision=[](const match_engine::InteractiveMatchState&){return match_engine::ManagerDecision{};};
    ScopedCareerRuntimeContext scope(runtime);
    expect(friendlySchedule(c)==array<int,3>{10,14,17},"Se adelantan los amistosos de Primera.");
    c.currentDate={2026,1,20};
    const auto next=nextManagedFixture(c);
    expect(next.superDay==20 && next.neutral && fixtureDateLabel(c,next).find("19:00")!=string::npos &&
           string(advanceButtonLabel(c))=="Jugar Supercopa","Se puede dirigir la semifinal en enero.");
    expect(playScheduledCareerMatchService(c).ok && live && !playScheduledCareerMatchService(c).ok &&
           c.cups.super.played==1 && c.lastMatchCenter.competitionLabel==domestic::superName &&
           c.worldMatchHistory.back().stadiumName=="Sausalito","Partido en vivo sin repetir la semifinal.");
    ostringstream encoded;
    expect(save_serialization::serializeCareer(encoded,c),"Guardar el primer finalista.");
    Career loaded;
    istringstream input(encoded.str());
    const bool loadedSuper=save_serialization::deserializeCareer(input,loaded);
    expect(loadedSuper && domestic::state(c)==domestic::state(loaded),
           "Se conserva la semifinal al cargar. estado="+to_string(domestic::state(c).size())+
           "/"+to_string(domestic::state(loaded).size())+
           " carga="+to_string(loadedSuper)+" equipos="+to_string(loaded.cupRemainingTeams.size())+
           " semanas="+to_string(c.cups.league.weeks[0])+","+to_string(c.cups.league.weeks[1])+","+
           to_string(c.cups.league.weeks[2])+","+to_string(c.cups.league.weeks[3]));
    loaded.currentDate.day=21;
    domestic::playToday(loaded);
    expect(loaded.worldMatchHistory.back().homeTeam=="Coquimbo Unido" &&
           loaded.worldMatchHistory.back().awayTeam=="Deportes Limache","Segundo cruce de 2026.");
    loaded.currentDate.day=25;
    domestic::playToday(loaded);
    domestic::playToday(loaded);
    expect(loaded.worldMatchHistory.size()==3 && loaded.worldMatchHistory.back().groupLabel=="Final" &&
           loaded.cups.honours.size()==1 && loaded.cups.honours.front().competition==domestic::superName &&
           !loaded.myTeam->points && loaded.cupRound==0,"Solo tres partidos y un trofeo, sin alterar liga ni Copa Chile.");
}

void testLeagueCupSeason() {
    using namespace footballito_calendar;
    Career c;
    prepareDomesticSeason(c);
    CareerRuntimeContext runtime=currentCareerRuntimeContext();
    runtime.presentation=WeekSimulationPresentation::Compact;
    ScopedCareerRuntimeContext scope(runtime);
    const auto& l=c.cups.league;
    set<pair<string,string>> fixtures;
    for (int round=1;round<=9;++round) {
        int week=l.weeks[round-1];
        expect(week>=8 && (round==1 || week>l.weeks[round-2]),
               "Cada fecha tiene su miércoles libre.");
        Date date;
        expect(projectedLeagueMatchDate(leagueStart,1,week,date,3),"Miércoles de Copa de la Liga.");
        c.currentDate=date;
        c.currentWeek=week;
        const auto games=domestic::leagueMatches(c,round);
        expect(games.size()==(round<=6?8u:round<=8?2u:1u),"Cantidad de cruces por fase.");
        if (round<=6) {
            expect(domestic::opponentToday(c) && canPlayManagedMatchToday(c),"El usuario puede disputar su grupo.");
            for (const auto& m:games) fixtures.emplace(m.home,m.away);
        }
        domestic::playToday(c);
        domestic::playToday(c);
        expect(l.played==round && c.worldMatchHistory.back().neutralVenue==(round==9),
               "Se juega una vez y solo la final tiene sede neutral.");
        if (round==6) {
            expect(fixtures.size()==48,"Se juegan tres idas y tres vueltas por club.");
            for (const auto& m:fixtures) expect(fixtures.count({m.second,m.first}),"Ida y vuelta contra cada rival.");
            for (int g=0;g<4;++g) {
                const auto rows=domestic::table(c,g);
                expect(rows.size()==4 && rows[0].points>=rows[3].points,"Tabla independiente por grupo.");
                for (const auto& row:rows) expect(row.games==6,"Seis encuentros por equipo.");
            }
        }
        if (round==7) {
            ostringstream encoded;
            expect(save_serialization::serializeCareer(encoded,c),"Guardar las idas y las tarjetas.");
            istringstream input(encoded.str());
            Career loaded;
            expect(save_serialization::deserializeCareer(input,loaded) && domestic::state(c)==domestic::state(loaded) &&
                   domestic::leagueMatches(loaded,8).front().home==games.front().away,
                   "Se mantienen los cruces y las localías al cargar la semifinal.");
        }
        if (round==8) expect(c.worldMatchHistory.back().verdict.find("Global")==0,"Se decide por el global.");
    }
    expect(c.worldMatchHistory.size()==53 && !l.champion.empty() && c.cups.honours.size()==1 &&
           c.cups.honours.front().club==l.champion && !c.cupRound && c.cupRemainingTeams.size()==32,
           "Campeón de Copa de la Liga y Copa Chile independiente.");
    for (const auto& team:c.allTeams)
        expect(!team.points && !team.wins && !team.goalsFor,"La Copa de la Liga no toca la tabla de Primera.");
}

void testNationalCupLiveAndSuspensions() {
    Career c;
    for (string club:{"A","B","C","D"})
        c.allTeams.push_back(makeTeam(club,club<"C"?"primera division":"primera b",
                                      70,3,3,"Balanced","Equilibrado",5000000));
    c.setActiveDivision("primera division");
    c.myTeam=c.findTeamByName("A");
    c.currentWeek=1;
    c.currentDate={2026,2,1};
    c.currentSeason=1;
    c.cups.national=true;
    c.cupActive=true;
    c.cupRemainingTeams={"A","C"};
    auto& absent=c.findTeamByName("C")->players.back();
    absent.matchesSuspended=2;
    CareerService service(c);
    service.simulateBackgroundDivisionWeek("primera b",7,false);
    service.simulateBackgroundDivisionWeek("primera b",7,false);
    expect(absent.matchesSuspended==1,"Un partido de fondo descuenta exactamente una sanción.");
    static bool live;
    live=false;
    CareerRuntimeContext runtime=currentCareerRuntimeContext();
    runtime.presentation=WeekSimulationPresentation::MatchCenter;
    runtime.liveMatchState=[](const string& home,const string& away,const match_engine::InteractiveMatchState& match) {
        if (match.minute==90 && home=="A" && away=="C") live=true;
    };
    runtime.liveMatchDecision=[](const match_engine::InteractiveMatchState&){return match_engine::ManagerDecision{};};
    ScopedCareerRuntimeContext scope(runtime);
    service.simulateSeasonCupRound();
    expect(live && absent.matchesSuspended==0 && c.lastMatchCenter.competitionLabel=="Copa Chile" &&
           c.worldMatchHistory.back().neutralVenue && !c.cupActive,
           "El usuario dirige la final en sede neutral y se descuenta la segunda sanción.");
}

void testSeasonCupDoubleForfeitHasNoChampion() {
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 1;
    career.managerName = "Manager Incomparecencias";

    career.allTeams.push_back(makeTeam(
        "Copa Local Ausente",
        "primera division",
        70, 3, 3,
        "Balanced", "Equilibrado", 5000000
    ));

    career.allTeams.push_back(makeTeam(
        "Copa Visita Ausente",
        "primera division",
        68, 3, 3,
        "Balanced", "Equilibrado", 5000000
    ));

    career.setActiveDivision("primera division");

    career.myTeam = career.findTeamByName(
        "Copa Local Ausente"
    );

    expect(career.myTeam != nullptr,
           "Debe existir el equipo controlado.");

    career.schedule.assign(
        2, vector<pair<int, int>>{}
    );

    career.cupActive = true;
    career.cupRound = 0;
    career.cupChampion.clear();

    career.cupRemainingTeams = {
        "Copa Local Ausente",
        "Copa Visita Ausente"
    };

    for (auto& team : career.allTeams) {
        for (size_t i = 0; i < team.players.size(); ++i) {
            Player& player = team.players[i];

            player.contractWeeks = 104;
            player.wantsToLeave = false;
            player.matchesSuspended = 0;
            player.injured = i >= 6;
            player.injuryWeeks = i >= 6 ? 52 : 0;
        }

        expect(team.getStartingXIIndices().size() == 6,
               "Ambos equipos deben tener solo seis disponibles.");
    }

    CareerRuntimeContext runtime =
        currentCareerRuntimeContext();

    runtime.presentation =
        WeekSimulationPresentation::Compact;

    {
        ScopedCareerRuntimeContext scope(runtime);
        simulateCareerWeek(career);
    }

    expect(!career.cupActive,
           "La copa debe finalizar sin equipos habilitados.");

    expect(career.cupRemainingTeams.empty(),
           "Una doble incomparecencia debe eliminar a ambos.");

    expect(career.cupChampion.empty(),
           "No debe inventarse un campeon.");

    expect(career.cupRound == 1,
           "Debe quedar registrada la ronda de copa.");

    expect(
        career.lastMatchAnalysis.find(
            "Doble incomparecencia"
        ) != string::npos,
        "El informe debe identificar la doble incomparecencia."
    );
}

void testSeasonCupRegressionBaseline() {
    setRandomSeed(41);
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 1;
    career.managerName = "Manager Copa";

    career.allTeams.push_back(makeTeam(
        "Copa Local", "primera division", 70, 3, 3,
        "Balanced", "Equilibrado", 5000000));
    career.allTeams.push_back(makeTeam(
        "Copa Visita", "primera division", 68, 3, 3,
        "Balanced", "Equilibrado", 5000000));

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Copa Local");

    expect(career.myTeam != nullptr,
           "La regresion de copa necesita un equipo de usuario.");

    career.schedule.assign(2, vector<pair<int, int>>{});
    career.cupActive = true;
    career.cupRound = 0;
    career.cupRemainingTeams = {"Copa Local", "Copa Visita"};

    for (auto& team : career.allTeams) {
        for (auto& player : team.players) {
            player.contractWeeks = 104;
            player.wantsToLeave = false;
        }
    }

    auto leagueSnapshot = [](const Team& team) {
        return vector<int>{
            team.points,
            team.goalsFor,
            team.goalsAgainst,
            team.awayGoals,
            team.wins,
            team.draws,
            team.losses,
            team.yellowCards,
            team.redCards,
            static_cast<int>(team.headToHead.size())
        };
    };

    vector<vector<int>> tableBefore;
    for (const auto& team : career.allTeams) {
        tableBefore.push_back(leagueSnapshot(team));
    }

    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.presentation = WeekSimulationPresentation::Compact;

    setRandomSeed(41);
    {
        ScopedCareerRuntimeContext scope(runtime);
        simulateCareerWeek(career);
    }
    resetRandomSeed();

    expect(!career.cupActive,
           "La final de copa debe cerrar el torneo.");
    expect(career.cupRound == 1,
           "Una final entre dos equipos debe completar una ronda.");
    expect(career.cupRemainingTeams.size() == 1,
           "La copa debe conservar solamente al campeon.");
    expect(career.cupChampion == career.cupRemainingTeams.front(),
           "El campeon debe coincidir con el ganador registrado.");
    expect(career.cupChampion == "Copa Local" ||
               career.cupChampion == "Copa Visita",
           "El campeon debe ser uno de los equipos participantes.");

    for (size_t i = 0; i < career.allTeams.size(); ++i) {
        expect(leagueSnapshot(career.allTeams[i]) == tableBefore[i],
               "Los partidos de copa no deben modificar las estadisticas de liga.");
    }

    const auto rivalIt = career.rivalAIMap.find("Copa Visita");
    expect(rivalIt != career.rivalAIMap.end(),
           "La copa debe registrar la memoria del rival del usuario.");

    const auto& memories = rivalIt->second.memoryBank;
    const auto memoryIt = find_if(
        memories.begin(), memories.end(),
        [](const RivalMemory& memory) {
            return memory.opponentName == "Copa Local";
        });

    expect(memoryIt != memories.end(),
           "La memoria de copa debe identificar al usuario.");
    expect(memoryIt->matchesPlayed == 1,
           "La memoria rival debe registrar un partido de copa.");

    cout << "[CUP_BASELINE] ronda=" << career.cupRound
         << " | campeon=" << career.cupChampion
         << " | liga=intacta"
         << " | memoria=" << memoryIt->matchesPlayed
         << '\n';
}
void testActiveDivisionMatchRegressionBaseline() {
    setRandomSeed(41);
    Career career;
    career.currentSeason = 2;
    career.currentWeek = 1;
    career.cupActive = false;
    career.managerName = "Manager Partidos";

    for (int i = 0; i < 4; ++i) {
        career.allTeams.push_back(makeTeam(
            "Partido Club " + to_string(i),
            "primera division",
            70 - i, 3, 3, "Balanced", "Equilibrado", 5000000));
    }

    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Partido Club 0");

    expect(career.myTeam != nullptr,
           "La regresion de partidos necesita un club de usuario.");

    career.schedule.assign(
        2, vector<pair<int, int>>{{0, 1}, {2, 3}});

    for (auto& team : career.allTeams) {
        for (auto& player : team.players) {
            player.contractWeeks = 104;
            player.wantsToLeave = false;
        }
    }

    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.presentation = WeekSimulationPresentation::Compact;

    setRandomSeed(41);
    {
        ScopedCareerRuntimeContext scope(runtime);
        simulateCareerWeek(career);
    }
    resetRandomSeed();

    for (int i = 0; i < 4; ++i) {
        const Team* team = career.findTeamByName(
            "Partido Club " + to_string(i));
        expect(team != nullptr,
               "No debe desaparecer un equipo de la division activa.");
        expect(team->wins + team->draws + team->losses == 1,
               "Cada equipo activo debe disputar exactamente un partido.");
    }

    const auto rivalIt = career.rivalAIMap.find("Partido Club 1");
    expect(rivalIt != career.rivalAIMap.end(),
           "El partido del usuario debe crear memoria de su rival.");

    const auto& memories = rivalIt->second.memoryBank;
    const auto memoryIt = find_if(
        memories.begin(), memories.end(),
        [](const RivalMemory& memory) {
            return memory.opponentName == "Partido Club 0";
        });

    expect(memoryIt != memories.end(),
           "La memoria rival debe identificar al equipo del usuario.");
    expect(memoryIt->matchesPlayed == 1,
           "La IA rival debe registrar un enfrentamiento.");


    // Con la semilla 41 solo el usuario conserva el 4-3-3 inicial.
    const char* expectedFormations[] = {"4-3-3", "3-5-2", "5-3-2", "3-4-3"};
    for (int i = 0; i < 4; ++i) {
        const Team* team = career.findTeamByName(
            "Partido Club " + to_string(i));
        expect(team->formation == expectedFormations[i],
               "Regresion liga activa: los clubes deben disputar la fecha con sus propios esquemas.");
        // Con el banco inicial fijo y sin reingresos tras lesión, los dos
        // encuentros de la semilla 41 acaban sin goles.
        expect(team->wins == 0 && team->draws == 1 && team->losses == 0 &&
                   team->points == 1 && team->goalsFor == 0 && team->goalsAgainst == 0,
               "Regresion liga activa: deben conservarse resultados, puntos y goles.");
    }
    std::cout << "[ACTIVE_MATCH_BASELINE]";
    for (int i = 0; i < 4; ++i) {
        const Team* team = career.findTeamByName(
            "Partido Club " + to_string(i));
        std::cout << " | " << team->name
                  << ": " << team->wins << "V "
                  << team->draws << "E "
                  << team->losses << "D "
                  << team->points << "pts "
                  << team->goalsFor << "GF "
                  << team->goalsAgainst << "GC";
    }
    std::cout << " | memoria=" << memoryIt->matchesPlayed << '\n';
}
void testWeeklyFinanceRegressionBaseline() {
    Career career;
    enterLeagueOpeningDay(career);
    career.allTeams.push_back(makeTeam("Finanzas Base FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 5000000));
    career.allTeams.push_back(makeTeam("Finanzas Rival", "primera division", 68, 3, 3, "Balanced", "Equilibrado", 5000000));
    career.setActiveDivision("primera division");
    career.schedule.assign(2, vector<pair<int, int>>{});
    career.myTeam = career.findTeamByName("Finanzas Base FC");
    career.managerName = "Manager Finanzas";
    career.currentSeason = 1;
    career.currentWeek = 1;
    expect(career.myTeam != nullptr, "La prueba financiera necesita un club activo.");

    for (auto& player : career.myTeam->players) {
        player.wage = 10000;
        player.contractWeeks = 104;
        player.wantsToLeave = false;
    }

    g_runtimeMessagesA.clear();
    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.uiMessage = collectRuntimeMessageA;
    runtime.presentation = WeekSimulationPresentation::Compact;

    setRandomSeed(17);
    {
        ScopedCareerRuntimeContext runtimeScope(runtime);
        simulateCareerWeek(career);
    }
    resetRandomSeed();

    const auto isFinanceMessage = [](const string& message) {
        return message.find("Finanzas semanales: +") == 0;
    };
    const auto financeIt = std::find_if(g_runtimeMessagesA.begin(), g_runtimeMessagesA.end(), isFinanceMessage);
    expect(financeIt != g_runtimeMessagesA.end(), "La semana debe emitir su resumen financiero.");
    expect(std::count_if(g_runtimeMessagesA.begin(), g_runtimeMessagesA.end(), isFinanceMessage) == 1,
           "La semana debe emitir un unico resumen financiero.");

    expect(financeIt->find("Finanzas semanales: +141779") == 0,
           "Los ingresos semanales deben conservar el valor de referencia.");
    expect(financeIt->find("/ -153000 salarios") != string::npos,
           "Los salarios semanales deben conservar el valor de referencia.");
    expect(financeIt->find("= -14971 | deuda 0") != string::npos,
           "El balance neto y la deuda deben conservar sus valores.");
    expect(career.myTeam->budget == 4985029LL && career.myTeam->debt == 0,
           "El presupuesto y la deuda finales deben mantenerse tras la simulacion.");
    std::cout << "[FINANCE_BASELINE] " << *financeIt
              << " | presupuesto final " << career.myTeam->budget
              << " | deuda final " << career.myTeam->debt << '\n';
}
void testSeasonServiceForwardsRuntimeMessages() {
    g_runtimeMessagesA.clear();

    Career career;
    enterLeagueOpeningDay(career);
    career.allTeams.push_back(makeTeam("Forward Club", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Forward Rival", "primera division", 66, 2, 2, "Defensive", "Bloque bajo", 620000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Forward Club");
    career.managerName = "Manager Forward";
    career.currentSeason = 1;
    career.currentWeek = 1;
    expect(career.myTeam != nullptr, "La prueba de forwarding necesita club usuario.");
    expect(!career.schedule.empty(), "La prueba de forwarding necesita calendario.");

    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.uiMessage = collectRuntimeMessageA;
    runtime.presentation = WeekSimulationPresentation::Compact;

    ServiceResult result;
    {
        ScopedCareerRuntimeContext runtimeScope(runtime);
        result = simulateCareerWeekService(career, idleRuntimeProbe);
    }

    const string resultMessages = joinLines(result.messages);
    const string forwardedMessages = joinLines(g_runtimeMessagesA);
    expect(result.ok, "La simulacion semanal de prueba debe completarse.");
    expect(resultMessages.find("Simulando semana") != string::npos,
           "SeasonService debe conservar los mensajes emitidos por la simulacion.");
    expect(forwardedMessages.find("Simulando semana") != string::npos,
           "SeasonService debe reenviar los mensajes al callback runtime activo.");
}

void testPostWeekSimulationAddsActionableDigest() {
    Career career;
    enterLeagueOpeningDay(career);
    career.allTeams.push_back(makeTeam("Digest FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("Digest Rival", "primera division", 68, 4, 3, "Pressing", "Presion alta", 620000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Digest FC");
    career.managerName = "Manager Digest";
    career.currentSeason = 1;
    career.currentWeek = 1;
    career.boardConfidence = 36;
    career.boardMonthlyObjective = "Entrar al top 3";
    career.boardMonthlyTarget = 3;
    career.boardMonthlyProgress = 5;
    expect(career.myTeam != nullptr, "El digest post-semana necesita club usuario.");
    expect(!career.schedule.empty(), "El digest post-semana necesita calendario.");

    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.presentation = WeekSimulationPresentation::Compact;

    ServiceResult result;
    {
        ScopedCareerRuntimeContext runtimeScope(runtime);
        result = simulateCareerWeekService(career, idleRuntimeProbe);
    }

    const string messages = joinLines(result.messages);
    const string inbox = joinLines(career.managerInbox);
    expect(result.ok, "La simulacion semanal con digest debe completarse.");
    expect(messages.find("Post-semana: Cockpit semanal:") != string::npos,
           "La simulacion debe cerrar con un resumen post-semana accionable.");
    expect(messages.find("Decision sugerida:") != string::npos,
           "El digest debe incluir una decision semanal sugerida.");
    expect(messages.find("Siguiente accion:") != string::npos,
           "El digest debe indicar el siguiente paso dentro del juego.");
    expect(inbox.find("[Centro semanal]") != string::npos,
           "El digest debe quedar tambien en el centro del manager.");
    expect(consumeLatestWeeklyDigestService(career),
           "El digest post-semana debe poder consumirse al aplicar la decision sugerida.");
    expect(joinLines(career.managerInbox).find("[Centro semanal]") == string::npos,
           "El digest post-semana consumido no debe seguir apareciendo como pendiente.");
}

void testHumanManagerProfilesPersistAcrossSaveSerialization() {
    Career career;
    career.allTeams.push_back(makeTeam("Control Uno", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 800000));
    career.allTeams.push_back(makeTeam("Control Dos", "primera division", 68, 2, 3, "Balanced", "Equilibrado", 720000));
    career.allTeams.push_back(makeTeam("CPU Club", "primera division", 66, 2, 2, "Defensive", "Bloque bajo", 640000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Control Uno");
    expect(career.myTeam != nullptr, "La prueba multijugador necesita un club inicial.");

    career.managerName = "Manager Uno";
    career.managerReputation = 67;
    career.clearHumanManagers();
    expect(career.addHumanManager("Manager Uno", "Control Uno", 67, true),
           "Debe poder registrarse el primer manager humano.");
    expect(career.addHumanManager("Manager Dos", "Control Dos", 59, false),
           "Debe poder registrarse un segundo manager humano sin desplazar al primero.");
    expect(career.humanManagerCount() == 2,
           "El estado de carrera debe conservar los dos perfiles humanos registrados.");
    expect(career.switchActiveHumanManager(1),
           "Debe poder activarse el segundo manager humano.");
    expect(career.myTeam != nullptr && career.myTeam->name == "Control Dos" &&
               career.managerName == "Manager Dos",
           "Cambiar de manager activo debe sincronizar el club controlado y la vista legacy.");

    stringstream saved;
    expect(save_serialization::serializeCareer(saved, career),
           "La serializacion debe aceptar carreras con multiples managers humanos.");

    Career loaded;
    stringstream input(saved.str());
    expect(save_serialization::deserializeCareer(input, loaded),
           "La deserializacion debe restaurar carreras con multiples managers humanos.");
    expect(loaded.humanManagerCount() == 2,
           "Los perfiles humanos deben persistir a traves del save.");
    expect(loaded.switchActiveHumanManager(0),
           "Tras cargar, debe poder volver a activarse el primer manager.");
    expect(loaded.myTeam != nullptr && loaded.myTeam->name == "Control Uno" &&
               loaded.managerName == "Manager Uno",
           "La carga debe restaurar el primer manager y su club.");
    expect(loaded.switchActiveHumanManager(1),
           "Tras cargar, debe poder activarse el segundo manager.");
    expect(loaded.myTeam != nullptr && loaded.myTeam->name == "Control Dos" &&
               loaded.managerName == "Manager Dos",
           "La carga debe restaurar correctamente el segundo manager humano.");
    expect(loaded.findTeamByName("Control Uno") != nullptr &&
               loaded.isHumanControlledTeam(*loaded.findTeamByName("Control Uno")),
           "La carrera cargada debe reconocer clubes humanos aunque no sean el slot activo.");
}

void testWeeklyDashboardReportHighlightsHumanManagersAndAgenda() {
    Career career;
    career.allTeams.push_back(makeTeam("Dashboard FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 820000));
    career.allTeams.push_back(makeTeam("Dashboard B", "primera division", 67, 2, 2, "Defensive", "Bloque bajo", 690000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Dashboard FC");
    expect(career.myTeam != nullptr, "La prueba de dashboard necesita un club controlado.");

    career.managerName = "Manager Principal";
    career.managerReputation = 64;
    career.clearHumanManagers();
    expect(career.addHumanManager("Manager Principal", "Dashboard FC", 64, true),
           "El dashboard necesita un manager principal.");
    expect(career.addHumanManager("Manager Secundario", "Dashboard B", 58, false),
           "El dashboard debe reflejar tambien managers humanos secundarios.");

    career.currentSeason = 2;
    career.currentWeek = 6;
    career.boardConfidence = 48;
    career.boardMonthlyObjective = "Entrar al top 3";
    career.boardMonthlyTarget = 3;
    career.boardMonthlyProgress = 2;
    career.managerInbox.push_back("[Directiva] Necesitas una reaccion competitiva.");
    career.scoutInbox.push_back("Seguimiento activo sobre un volante mixto.");
    career.myTeam->players[0].injured = true;

    const CareerReport report = buildWeeklyDashboardReport(career);
    const vector<string> lines = formatCareerReportLines(report);
    const string dump = joinLines(lines);

    expect(report.title == "Dashboard Semanal",
           "El nuevo dashboard semanal debe exponerse como reporte estructurado.");
    expect(dump.find("Managers humanos: 2 | activo Manager Principal") != string::npos,
           "El dashboard debe informar cuando la carrera tiene mas de un manager humano.");
    expect(dump.find("Cockpit: Cockpit semanal:") != string::npos,
           "El dashboard debe exponer un headline de cockpit semanal reutilizable por UI.");
    expect(dump.find("Cockpit semanal:") != string::npos,
           "El dashboard debe incluir prioridades semanales agrupadas.");
    expect(dump.find("KPIs accionables:") != string::npos,
           "El dashboard debe resumir KPIs accionables para la semana.");
    expect(dump.find("Acciones sugeridas:") != string::npos,
           "El dashboard debe incluir recomendaciones accionables.");
    expect(dump.find("Centro del manager:") != string::npos,
           "El dashboard debe integrar el centro del manager en la misma vista.");
    expect(dump.find("Ayuda contextual:") != string::npos,
           "El dashboard debe incluir guias contextuales para la siguiente decision.");
}

void testWeeklyFocusSnapshotPrioritizesUrgentClubState() {
    Career career;
    career.allTeams.push_back(makeTeam("Focus FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 90000));
    career.allTeams.push_back(makeTeam("Rival Focus", "primera division", 71, 3, 3, "Pressing", "Presion alta", 620000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Focus FC");
    expect(career.myTeam != nullptr, "La prueba de cockpit semanal necesita un club controlado.");

    career.currentSeason = 1;
    career.currentWeek = 2;
    career.boardConfidence = 34;
    career.boardMonthlyObjective = "Entrar al top 3";
    career.boardMonthlyTarget = 3;
    career.boardMonthlyProgress = 5;
    career.boardYouthTarget = 2;
    career.schedule = {{{0, 1}}};

    career.myTeam->debt = 550000;
    career.myTeam->sponsorWeekly = 25000;
    career.myTeam->budget = 70000;
    career.myTeam->morale = 44;
    career.myTeam->players[0].injured = true;
    career.myTeam->players[1].contractWeeks = 6;
    career.myTeam->players[2].fatigueLoad = 72;
    career.myTeam->players[2].fitness = 58;
    career.myTeam->players[3].fatigueLoad = 68;
    career.myTeam->players[3].fitness = 59;
    career.myTeam->players[4].happiness = 35;
    career.myTeam->players[5].age = 19;
    career.myTeam->players[5].potential = career.myTeam->players[5].skill + 10;

    const auto snapshot = weekly_focus_service::buildWeeklyFocusSnapshot(career, 4, 5, 4);
    const string priorities = joinLines(snapshot.priorityLines);
    const string tips = joinLines(snapshot.tutorialLines);

    expect(snapshot.headline.find("Cockpit semanal:") != string::npos,
           "El servicio de cockpit debe producir un headline reusable por CLI y GUI.");
    expect(priorities.find("Directiva |") != string::npos,
           "Cuando la confianza cae, la directiva debe aparecer como foco prioritario.");
    expect(priorities.find("Fisico |") != string::npos || priorities.find("Vestuario |") != string::npos,
           "El cockpit debe detectar urgencias fisicas o de clima interno.");
    expect(priorities.find("Caja |") != string::npos,
           "La caja comprometida debe emerger como prioridad semanal.");
    expect(tips.find("scouting activo") != string::npos || tips.find("mercado") != string::npos,
           "La ayuda contextual debe ensenar el siguiente paso, no solo describir el estado.");
}

void testWeeklyDecisionServiceAppliesActionableConsequences() {
    Career career;
    career.allTeams.push_back(makeTeam("Decision FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("Decision Rival", "primera division", 68, 4, 3, "Pressing", "Contra-presion", 700000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Decision FC");
    expect(career.myTeam != nullptr, "La decision semanal necesita un club controlado.");

    career.currentWeek = 3;
    career.schedule = {{{0, 1}}};
    career.managerStress = initializeManagerStress();
    career.managerStress.stressLevel = 84;
    career.managerStress.energy = 24;
    career.infrastructure.levels.trainingGround = 3;
    career.infrastructure.levels.youthAcademy = 3;
    career.infrastructure.levels.medical = 4;
    career.infrastructure.levels.stadium = 3;
    career.infrastructure.levels.facilities = 3;
    career.myTeam->players[0].fatigueLoad = 75;
    career.myTeam->players[0].fitness = 52;
    career.myTeam->players[1].age = 19;
    career.myTeam->players[1].potential = career.myTeam->players[1].skill + 10;

    const vector<string> options = buildWeeklyDecisionOptions(career);
    expect(!options.empty() && options.front().find("Auto") != string::npos,
           "El centro semanal debe exponer una recomendacion automatica.");

    const int stressBefore = career.managerStress.stressLevel;
    ServiceResult rest = applyWeeklyDecisionService(career, WeeklyDecision::ManagerRest);
    expect(rest.ok, "El descanso del manager debe aplicarse como decision semanal.");
    expect(career.managerStress.stressLevel < stressBefore,
           "El descanso del manager debe reducir el estres.");
    expect(career.myTeam->trainingFocus == "Recuperacion",
           "El descanso del manager debe dejar un microciclo conservador.");

    career.boardMonthlyObjective = "Rotar jugadores y cuidar cargas en 4 semanas";
    career.boardMonthlyObjectiveType = BoardObjectiveType::Recovery;
    career.boardMonthlyTarget = 1;
    career.boardMonthlyProgress = 0;
    career.boardMonthlyDeadlineWeek = career.currentWeek + 4;
    const int fatigueBefore = career.myTeam->players[0].fatigueLoad;
    ServiceResult recovery = applyWeeklyDecisionService(career, WeeklyDecision::Recovery);
    expect(recovery.ok, "La recuperacion debe aplicarse como decision semanal.");
    expect(career.myTeam->players[0].fatigueLoad < fatigueBefore,
           "La decision de recuperacion debe bajar carga de fatiga.");
    expect(career.boardMonthlyProgress == 1,
           "La recuperacion debe completar el objetivo mensual de rotacion.");

    ServiceResult repeatedRecovery =
        applyWeeklyDecisionService(career, WeeklyDecision::Recovery);
    expect(repeatedRecovery.ok && career.boardMonthlyProgress == 1,
           "Repetir recuperacion no debe acumular progreso adicional.");

    career.boardConfidence = 50;
    career.boardMonthlyDeadlineWeek = career.currentWeek;
    career.updateDynamicObjectiveStatus();
    expect(career.boardConfidence == 54,
           "Cumplir el objetivo de rotacion debe aumentar la confianza.");

    career.boardMonthlyObjective = "Rotar jugadores y cuidar cargas en 4 semanas";
    career.boardMonthlyObjectiveType = BoardObjectiveType::Recovery;
    career.boardMonthlyTarget = 1;
    career.boardMonthlyProgress = 0;
    career.boardMonthlyDeadlineWeek = career.currentWeek;
    career.boardConfidence = 50;
    career.updateDynamicObjectiveStatus();
    expect(career.boardConfidence == 46,
           "Incumplir el objetivo de rotacion debe reducir la confianza.");

    ServiceResult youth = applyWeeklyDecisionService(career, WeeklyDecision::YouthPathway);
    expect(youth.ok, "El impulso juvenil debe aplicarse como decision semanal.");
    expect(!career.myTeam->players[1].developmentPlan.empty(),
           "El impulso juvenil debe asignar un plan individual al proyecto joven.");
}

void testDebtAndInfrastructureConsequencesAreEnforced() {
    Career career;
    career.allTeams.push_back(makeTeam("Debt FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 900000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Debt FC");
    expect(career.myTeam != nullptr, "La prueba de deuda necesita un club controlado.");

    career.myTeam->debt = 9000000;
    career.myTeam->budget = 700000;
    career.myTeam->sponsorWeekly = 15000;
    career.debtStatus = calculateDebtStatus(career.myTeam->budget, career.myTeam->debt, career.myTeam->sponsorWeekly);
    applyFinancialSanctions(career.debtStatus);

    ServiceResult blockedUpgrade = upgradeClubService(career, ClubUpgrade::Stadium);
    expect(!blockedUpgrade.ok,
           "La deuda grave debe bloquear inversiones de infraestructura.");

    ServiceResult control = applyWeeklyDecisionService(career, WeeklyDecision::FinancialControl);
    expect(control.ok, "El control financiero debe poder aplicarse aun con deuda alta.");
    expect(career.myTeam->transferPolicy == "Vender antes de comprar",
           "El control financiero debe cambiar la politica de mercado.");
}

void testMatchCenterRecommendationsFeedWeeklyDecisionLoop() {
    Career career;
    career.lastMatchAnalysis = "Liga: derrota de prueba.";
    career.lastMatchCenter.opponentName = "Rival Claro";
    career.lastMatchCenter.competitionLabel = "Liga";
    career.lastMatchCenter.venueLabel = "Visita";
    career.lastMatchCenter.myGoals = 0;
    career.lastMatchCenter.oppGoals = 2;
    career.lastMatchCenter.myShots = 5;
    career.lastMatchCenter.oppShots = 14;
    career.lastMatchCenter.myShotsOnTarget = 1;
    career.lastMatchCenter.oppShotsOnTarget = 6;
    career.lastMatchCenter.myExpectedGoalsTenths = 6;
    career.lastMatchCenter.oppExpectedGoalsTenths = 18;
    career.lastMatchCenter.myPossession = 42;
    career.lastMatchCenter.oppPossession = 58;

    const MatchCenterView view = match_center_service::buildLastMatchCenter(career, 2, 2);
    const string recommendations = joinLines(view.recommendationLines);
    expect(recommendations.find("Decision semanal sugerida") != string::npos,
           "El match center debe cerrar el feedback post-partido con una decision semanal sugerida.");
}

void testAutoWeeklyDecisionUsesMatchCenterContext() {
    Career career;
    career.allTeams.push_back(makeTeam("Auto Match FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam("Auto Match Rival", "primera division", 68, 4, 3, "Pressing", "Presion alta", 700000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Auto Match FC");
    expect(career.myTeam != nullptr, "La decision automatica necesita un club controlado.");
    career.managerStress = initializeManagerStress();
    career.managerStress.stressLevel = 20;
    career.managerStress.energy = 82;
    career.schedule = {{{0, 1}}};

    career.lastMatchCenter.opponentName = "Auto Match Rival";
    career.lastMatchCenter.myGoals = 0;
    career.lastMatchCenter.oppGoals = 1;
    career.lastMatchCenter.myShots = 5;
    career.lastMatchCenter.oppShots = 9;
    career.lastMatchCenter.myShotsOnTarget = 1;
    career.lastMatchCenter.oppShotsOnTarget = 3;
    career.lastMatchCenter.myExpectedGoalsTenths = 7;
    career.lastMatchCenter.oppExpectedGoalsTenths = 11;

    const vector<string> attackOptions = buildWeeklyDecisionOptions(career);
    expect(!attackOptions.empty() && attackOptions.front().find("Entrenar fuerte") != string::npos,
           "Si el ultimo partido tuvo ataque plano, el staff automatico debe pedir entrenamiento fuerte.");
    ServiceResult attackPlan = applyWeeklyDecisionService(career, WeeklyDecision::Auto);
    expect(attackPlan.ok, "La decision automatica basada en match center debe aplicarse.");
    expect(career.myTeam->trainingFocus == "Ataque",
           "Un partido con poca produccion debe orientar el microciclo hacia Ataque.");

    career.lastMatchCenter.myGoals = 1;
    career.lastMatchCenter.oppGoals = 1;
    career.lastMatchCenter.myShots = 11;
    career.lastMatchCenter.oppShots = 18;
    career.lastMatchCenter.myShotsOnTarget = 4;
    career.lastMatchCenter.oppShotsOnTarget = 8;
    career.lastMatchCenter.myExpectedGoalsTenths = 15;
    career.lastMatchCenter.oppExpectedGoalsTenths = 19;
    career.managerStress.energy = 82;

    ServiceResult defensivePlan = applyWeeklyDecisionService(career, WeeklyDecision::Auto);
    expect(defensivePlan.ok, "La decision automatica defensiva debe aplicarse.");
    expect(career.myTeam->trainingFocus == "Defensa",
           "Si el rival genero demasiado peligro, el auto-staff debe orientar el trabajo hacia Defensa.");
}

void testLocalizationSupportsMultipleLanguages() {
    Localization& loc = Localization::getInstance();
    loc.setLanguage(Localization::Language::Spanish);
    expect(loc.getText("menu_continue") == "Continuar", "Debe retornar texto en espaÃƒÂ±ol.");
    loc.setLanguage(Localization::Language::English);
    expect(loc.getText("menu_continue") == "Continue", "Debe retornar texto en inglÃƒÂ©s.");
    loc.setLanguage(Localization::Language::Portuguese);
    expect(loc.getText("menu_continue") == "Continuar", "Debe retornar texto en portuguÃƒÂ©s.");
    loc.setLanguage(Localization::Language::French);
    expect(loc.getText("menu_continue") == "Continuer", "Debe retornar texto en francÃƒÂ©s.");
    expect(loc.getText("unknown_key") == "unknown_key", "Debe retornar la clave si no existe traducciÃƒÂ³n.");
}

// FOOTBALLITO_INCOMING_OFFER_TESTS_1454Q14H93_BEGIN
// Escenarios de carrera ficticia: ninguna partida en disco se carga ni se guarda.
int g_incomingOfferBudgetMode1454H93 = 0;
int g_incomingOfferBudgetCalls1454H93 = 0;
long long g_incomingOfferObserved1454H93 = 0;
long long g_incomingOfferMaximum1454H93 = 0;
Team* g_incomingOfferBuyerToDrain1454H93 = nullptr;

IncomingOfferDecision incomingOfferBudgetDecision1454H93(
    const Career&, const Player&, const Team&, long long offer, long long maximum) {
    ++g_incomingOfferBudgetCalls1454H93;
    g_incomingOfferObserved1454H93 = offer;
    g_incomingOfferMaximum1454H93 = maximum;
    IncomingOfferDecision decision;
    decision.action = 3;
    switch (g_incomingOfferBudgetMode1454H93) {
        case 1:
            decision.action = 1;
            break;
        case 2:
            decision.action = 2;
            decision.counterOffer = 0;
            break;
        case 3:
            decision.action = 2;
            decision.counterOffer = offer;
            break;
        case 4:
            decision.action = 2;
            decision.counterOffer = offer + 1;
            break;
        case 5:
            decision.action = 1;
            if (g_incomingOfferBuyerToDrain1454H93) {
                g_incomingOfferBuyerToDrain1454H93->budget = offer - 1;
            }
            break;
        default:
            break;
    }
    return decision;
}

void configureIncomingOfferCareer1454H93(Career& career, long long buyerBudget) {
    career.allTeams.push_back(makeTeam(
        "Vendedor H93", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 2000000));
    career.allTeams.push_back(makeTeam(
        "Comprador H93", "primera division", 70, 3, 3, "Balanced", "Equilibrado", buyerBudget));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Vendedor H93");
    career.managerName = "QA H93";
    career.currentSeason = 1;
    career.currentWeek = 1;
    expect(career.myTeam != nullptr, "H93 necesita club vendedor.");
    career.myTeam->addPlayer(makePlayer("Objetivo H93", "MED", 70, 80, 24, 74, 78));
    for (auto& player : career.myTeam->players) {
        const bool isTarget = player.name == "Objetivo H93";
        player.injured = !isTarget;
        player.wantsToLeave = isTarget;
        player.contractWeeks = 104;
    }
    expect(career.myTeam->players.size() == 19, "H93 necesita exactamente 19 jugadores.");
}

struct IncomingOfferResetRandom1454H93 {
    ~IncomingOfferResetRandom1454H93() { resetRandomSeed(); }
};

void runIncomingOfferCase1454H93(Career& career, unsigned int seed, int mode) {
    g_incomingOfferBudgetMode1454H93 = mode;
    g_incomingOfferBudgetCalls1454H93 = 0;
    g_incomingOfferObserved1454H93 = 0;
    g_incomingOfferMaximum1454H93 = 0;
    g_incomingOfferBuyerToDrain1454H93 = career.findTeamByName("Comprador H93");
    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.incomingOfferDecision = incomingOfferBudgetDecision1454H93;
    runtime.presentation = WeekSimulationPresentation::Compact;
    setRandomSeed(seed);
    IncomingOfferResetRandom1454H93 randomGuard;
    {
        ScopedCareerRuntimeContext runtimeGuard(runtime);
        CareerService(career).processIncomingOffers();
    }
    g_incomingOfferBuyerToDrain1454H93 = nullptr;
}

struct IncomingOfferSeed1454H93 {
    unsigned int seed = 0;
    long long offer = 0;
    long long maximum = 0;
};

IncomingOfferSeed1454H93 findIncomingOfferSeed1454H93() {
    for (unsigned int seed = 1; seed <= 400; ++seed) {
        Career career;
        configureIncomingOfferCareer1454H93(career, 50000000);
        const long long threshold = career.myTeam->players.back().value * 9 / 10;
        runIncomingOfferCase1454H93(career, seed, 0);
        if (g_incomingOfferBudgetCalls1454H93 == 1 &&
            g_incomingOfferObserved1454H93 > threshold + 1 &&
            g_incomingOfferMaximum1454H93 > g_incomingOfferObserved1454H93 + 1) {
            IncomingOfferSeed1454H93 found;
            found.seed = seed;
            found.offer = g_incomingOfferObserved1454H93;
            found.maximum = g_incomingOfferMaximum1454H93;
            return found;
        }
    }
    throw runtime_error("H93 no encontro semilla reproducible para las ofertas.");
}

void expectIncomingOfferUnmoved1454H93(Career& career,
                                      long long sellerBudget,
                                      long long buyerBudget) {
    Team* seller = career.findTeamByName("Vendedor H93");
    Team* buyer = career.findTeamByName("Comprador H93");
    expect(seller != nullptr && buyer != nullptr, "H93 necesita los dos clubes.");
    expect(seller->budget == sellerBudget && buyer->budget == buyerBudget,
           "Una oferta rechazada no debe transferir dinero.");
    expect(seller->players.size() == 19 && buyer->players.size() == 18,
           "Una oferta rechazada no debe mover jugadores.");
    expect(any_of(seller->players.begin(), seller->players.end(),
                  [](const Player& p) { return p.name == "Objetivo H93"; }),
           "El vendedor debe conservar al futbolista rechazado.");
}

void testIncomingOfferAcceptFunded1454H93() {
    const auto setup = findIncomingOfferSeed1454H93();
    Career career;
    configureIncomingOfferCareer1454H93(career, 50000000);
    Team* seller = career.findTeamByName("Vendedor H93");
    Team* buyer = career.findTeamByName("Comprador H93");
    const long long oldSellerBudget = seller->budget;
    const long long oldBuyerBudget = buyer->budget;
    runIncomingOfferCase1454H93(career, setup.seed, 1);
    expect(g_incomingOfferBudgetCalls1454H93 == 1 && g_incomingOfferObserved1454H93 == setup.offer,
           "Debe presentarse exactamente la oferta financiable prevista.");
    expect(seller->budget == oldSellerBudget + setup.offer &&
           buyer->budget == oldBuyerBudget - setup.offer,
           "La venta valida debe liquidarse por el importe exacto.");
    expect(seller->players.size() == 18 && buyer->players.size() == 19,
           "La venta valida debe mover exactamente un jugador.");
}

void testIncomingOfferRejectUnfunded1454H93() {
    const auto setup = findIncomingOfferSeed1454H93();
    Career career;
    configureIncomingOfferCareer1454H93(career, setup.offer - 1);
    Team* seller = career.findTeamByName("Vendedor H93");
    Team* buyer = career.findTeamByName("Comprador H93");
    expect(buyer->budget >= career.myTeam->players.back().value * 9 / 10,
           "El comprador debe superar el filtro antiguo para probar el nuevo.");
    const long long sellerBudget = seller->budget;
    const long long buyerBudget = buyer->budget;
    runIncomingOfferCase1454H93(career, setup.seed, 1);
    expect(g_incomingOfferBudgetCalls1454H93 == 0,
           "Una oferta sin fondos no debe llegar al callback.");
    expectIncomingOfferUnmoved1454H93(career, sellerBudget, buyerBudget);
}

void testIncomingOfferRecheckBudget1454H93() {
    const auto setup = findIncomingOfferSeed1454H93();
    Career career;
    configureIncomingOfferCareer1454H93(career, 50000000);
    const long long sellerBudget = career.myTeam->budget;
    runIncomingOfferCase1454H93(career, setup.seed, 5);
    expect(g_incomingOfferBudgetCalls1454H93 == 1 && g_incomingOfferObserved1454H93 == setup.offer,
           "La oferta financiable debe alcanzar la decision del usuario.");
    expectIncomingOfferUnmoved1454H93(career, sellerBudget, setup.offer - 1);
}

void testIncomingOfferRejectBadCounter1454H93() {
    const auto setup = findIncomingOfferSeed1454H93();
    for (int mode : {2, 3}) {
        Career career;
        configureIncomingOfferCareer1454H93(career, 50000000);
        const long long sellerBudget = career.myTeam->budget;
        const long long buyerBudget = career.findTeamByName("Comprador H93")->budget;
        runIncomingOfferCase1454H93(career, setup.seed, mode);
        expect(g_incomingOfferBudgetCalls1454H93 == 1,
               "La contraoferta de prueba debe llegar al motor.");
        expectIncomingOfferUnmoved1454H93(career, sellerBudget, buyerBudget);
    }
}

void testIncomingOfferAcceptGoodCounter1454H93() {
    const auto setup = findIncomingOfferSeed1454H93();
    Career career;
    configureIncomingOfferCareer1454H93(career, 50000000);
    Team* seller = career.findTeamByName("Vendedor H93");
    Team* buyer = career.findTeamByName("Comprador H93");
    const long long oldSellerBudget = seller->budget;
    const long long oldBuyerBudget = buyer->budget;
    runIncomingOfferCase1454H93(career, setup.seed, 4);
    const long long counter = setup.offer + 1;
    expect(g_incomingOfferBudgetCalls1454H93 == 1 && g_incomingOfferMaximum1454H93 >= counter,
           "La contraoferta de prueba debe ser financiable y legal.");
    expect(seller->budget == oldSellerBudget + counter &&
           buyer->budget == oldBuyerBudget - counter,
           "La contraoferta aceptada debe liquidarse por el importe exacto.");
    expect(seller->players.size() == 18 && buyer->players.size() == 19,
           "La contraoferta aceptada debe mover exactamente un jugador.");
}
// FOOTBALLITO_INCOMING_OFFER_TESTS_1454Q14H93_END

void testWeeklyTransferRecordsNotification() {
    bool transferRecorded = false;

    for (unsigned int seed = 1; seed <= 250 && !transferRecorded; ++seed) {
        Career career;
        career.allTeams.push_back(
            makeTeam("Notificaciones FC", "primera division", 72, 3, 3, "Balanced", "Equilibrado", 2000000));
        career.allTeams.push_back(
            makeTeam("Comprador Eventos", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 50000000));
        career.setActiveDivision("primera division");
        career.schedule.assign(2, vector<pair<int, int>>{});
        career.myTeam = career.findTeamByName("Notificaciones FC");
        career.managerName = "Manager Eventos";
        career.currentSeason = 1;
        career.currentWeek = 1;

        expect(career.myTeam != nullptr,
               "La prueba de notificaciones de transferencia necesita club usuario.");

        career.myTeam->addPlayer(
            makePlayer("Transferible Test", "MED", 70, 80, 24, 74, 78));

        for (auto& player : career.myTeam->players) {
            player.wantsToLeave = true;
            player.injured = false;
            player.contractWeeks = 104;
        }

        CareerRuntimeContext runtime = currentCareerRuntimeContext();
        runtime.incomingOfferDecision = acceptIncomingOffer;
        runtime.presentation = WeekSimulationPresentation::Compact;

        setRandomSeed(seed);
        {
            ScopedCareerRuntimeContext runtimeScope(runtime);
            simulateCareerWeek(career);
        }
        resetRandomSeed();

        const auto events = career_events::EventNotificationSystem::getAllEvents();
        transferRecorded = any_of(events.begin(), events.end(), [](const career_events::GameEvent& event) {
            return event.type == career_events::EventType::TransferCompleted &&
                   event.title == "Transferencia completada" &&
                   event.message.find("fue vendido a") != string::npos;
        });
    }

    resetRandomSeed();
    expect(transferRecorded,
           "Una transferencia aceptada durante la semana debe registrar una notificacion TransferCompleted.");
}
void testStartCareerRejectsUnknownClubWithoutMutatingExistingCareer() {
    Career catalog;
    catalog.initializeLeague(true);

    string validDivision;
    for (const auto& division : catalog.divisions) {
        catalog.setActiveDivision(division.id);
        if (catalog.getActiveTeamCount() > 0) {
            validDivision = division.id;
            break;
        }
    }

    expect(!validDivision.empty(),
           "La prueba de nueva carrera necesita al menos una division configurada.");

    Career career;
    career.allTeams.push_back(
        makeTeam("Carrera Protegida FC",
                 "primera division",
                 70,
                 3,
                 3,
                 "Balanced",
                 "Equilibrado",
                 2500000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Carrera Protegida FC");
    career.managerName = "Manager Original";
    career.currentSeason = 4;
    career.currentWeek = 11;
    career.newsFeed.push_back("Estado anterior protegido.");

    expect(career.myTeam != nullptr,
           "La prueba necesita una carrera activa previa.");

    ServiceResult result = startCareerService(
        career,
        validDivision,
        "__CLUB_INEXISTENTE_NUEVA_CARRERA__",
        "Manager Nuevo");

    expect(!result.ok,
           "Un club inexistente debe rechazar el inicio de carrera.");
    expect(career.myTeam != nullptr &&
               career.myTeam->name == "Carrera Protegida FC",
           "Un inicio fallido no debe reemplazar el club de la carrera activa.");
    expect(career.managerName == "Manager Original",
           "Un inicio fallido no debe reemplazar el manager activo.");
    expect(career.currentSeason == 4 && career.currentWeek == 11,
           "Un inicio fallido no debe reiniciar temporada ni semana.");
    expect(career.newsFeed.size() == 1 &&
               career.newsFeed.front() == "Estado anterior protegido.",
           "Un inicio fallido no debe borrar el estado de la carrera previa.");
}

void testStartCareerUsesExactRequestedClubAndRebuildsLinks() {
    Career catalog;
    catalog.initializeLeague(true);

    string validDivision;
    string validTeam;

    for (const auto& division : catalog.divisions) {
        catalog.setActiveDivision(division.id);
        if (catalog.getActiveTeamCount() > 0) {
            Team* team = catalog.getActiveTeamAt(0);
            if (team) {
                validDivision = division.id;
                validTeam = team->name;
                break;
            }
        }
    }

    expect(!validDivision.empty() && !validTeam.empty(),
           "La prueba de nueva carrera necesita un club configurado.");

    Career career;
    ServiceResult result =
        startCareerService(career, validDivision, validTeam, "Manager Exacto");

    expect(result.ok,
           "Una division y club validos deben iniciar la carrera.");
    expect(footballito_calendar::isPreseason(career) && career.currentDate.day == 1 && career.currentDay == 4,
           "La carrera creada desde la interfaz debe abrir el jueves 1 de enero.");
    expect(career.myTeam != nullptr,
           "La nueva carrera debe reconstruir el puntero al club usuario.");
    expect(career.myTeam->name == validTeam,
           "La nueva carrera debe usar exactamente el club solicitado.");
    expect(career.managerName == "Manager Exacto",
           "La nueva carrera debe conservar el nombre del manager solicitado.");
    expect(career.currentSeason == 1 && career.currentWeek == 1,
           "La nueva carrera debe comenzar en temporada 1, semana 1.");
    expect(career.getTeamIdFor(career.myTeam) != kInvalidTeamId,
           "El club usuario debe apuntar a un equipo perteneciente a allTeams.");
    expect(career.hasSyncedActiveTeamIds(),
           "Los enlaces de equipos activos deben quedar sincronizados tras el commit.");
}
void testNewCareerNavigationGuardsShortcutsAndKeepsFrontendAudioScope() {
    const string guiPath = resolveProjectPath("src/gui/gui.cpp");
    const string audioPath = resolveProjectPath("src/gui/gui_audio.cpp");

    ifstream guiInput(guiPath, ios::binary);
    ifstream audioInput(audioPath, ios::binary);

    expect(guiInput.is_open() && audioInput.is_open(),
           "La prueba de navegacion de Nueva carrera necesita leer GUI y audio.");

    ostringstream guiBuffer;
    ostringstream audioBuffer;
    guiBuffer << guiInput.rdbuf();
    audioBuffer << audioInput.rdbuf();

    const string guiSource = guiBuffer.str();
    const string audioSource = audioBuffer.str();

    const size_t shortcutStart = guiSource.find("bool handleCareerShortcut");
    const size_t shortcutEnd = guiSource.find("void cycleDisplayMode", shortcutStart);

    expect(shortcutStart != string::npos &&
               shortcutEnd != string::npos &&
               guiSource.substr(shortcutStart, shortcutEnd - shortcutStart)
                       .find("state.currentPage == GuiPage::NewCareer") != string::npos,
           "Nueva carrera debe bloquear los atajos propios de una carrera activa.");

    expect(guiSource.find(
               "if (state->currentPage == GuiPage::NewCareer && wParam == VK_ESCAPE)") !=
               string::npos &&
               guiSource.find("openFrontendMenu(*state);") != string::npos,
           "Escape desde Nueva carrera debe volver al menu principal.");

    expect(audioSource.find(
               "isFrontMenuPage(state.currentPage) || state.currentPage == GuiPage::NewCareer") !=
               string::npos,
           "Nueva carrera debe pertenecer al alcance de audio del frontend.");
}
// FOOTBALLITO_CONTAINER_V1_REGRESSION_1454Q14H102
void testFootballitoV1ContainerRejectsCorruption1454Q14H102() {
    const std::string payload = "CARRERA FICTICIA V19\nSEMANA 4\n";
    std::ostringstream encoded(std::ios::out | std::ios::binary);
    expect(footballito_save_container::write(encoded, payload),
           "El contenedor V1 debe aceptar el contenido valido de prueba.");
    const std::string original = encoded.str();
    const std::size_t beginPayload = original.find("\n\n");
    expect(beginPayload != std::string::npos && beginPayload + 2 < original.size(),
           "La cabecera V1 debe terminar en una linea vacia.");

    auto readValid = [&](const std::string& bytes) {
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        std::string decoded;
        return footballito_save_container::read(input, decoded) && decoded == payload;
    };
    auto reject = [&](const std::string& bytes, const char* message) {
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        std::string decoded;
        expect(!footballito_save_container::read(input, decoded), message);
    };

    expect(readValid(original), "El contenedor V1 valido debe cargarse sin perdida.");
    std::string changed = original;
    changed[beginPayload + 2] = changed[beginPayload + 2] == 'X' ? 'Y' : 'X';
    reject(changed, "Un byte del contenido cambiado debe invalidar SHA256.");

    changed = original.substr(0, original.size() - 1);
    reject(changed, "Un archivo V1 truncado debe ser rechazado.");
    changed = original + "X";
    reject(changed, "Un archivo V1 con bytes sobrantes debe ser rechazado.");

    changed = original;
    changed.replace(0, std::string("FOOTBALLITO 1").size(), "FOOTBALLITO 2");
    reject(changed, "Una version V1 no reconocida debe rechazarse.");

    const std::size_t lengthStart = original.find("LENGTH ");
    expect(lengthStart != std::string::npos, "La cabecera debe contener LENGTH.");
    const std::size_t lengthEnd = original.find('\n', lengthStart);
    expect(lengthEnd != std::string::npos, "La cabecera LENGTH debe terminar en salto.");
    changed = original;
    changed.replace(lengthStart, lengthEnd - lengthStart, "LENGTH 999999999999999");
    reject(changed, "Una longitud desmesurada debe rechazarse sin reservarla.");
    changed = original;
    changed.replace(lengthStart, lengthEnd - lengthStart, "LENGTH 0");
    reject(changed, "Una longitud cero debe rechazarse.");

    const std::size_t hashStart = original.find("SHA256 ");
    expect(hashStart != std::string::npos, "La cabecera debe contener SHA256.");
    changed = original;
    changed[hashStart + 7] = 'G';
    reject(changed, "Una huella SHA256 malformada debe rechazarse.");

    std::ostringstream empty;
    expect(!footballito_save_container::write(empty, ""),
           "El contenedor no debe escribir un contenido vacio.");
}

void testFootballitoV1DiskLoadRejectsCorruption1454Q14H102() {
    const std::string valid = processScopedTestPath("build-ci/footballito_v1_valid_1454Q14H102.footballito");
    const std::string damaged = processScopedTestPath("build-ci/footballito_v1_damaged_1454Q14H102.footballito");
    const std::string absoluteValid = resolveProjectPath(valid);
    const std::string absoluteDamaged = resolveProjectPath(damaged);
    const std::vector<std::string> paths = {
        absoluteValid, absoluteValid + ".tmp", absoluteValid + ".bak",
        absoluteValid + ".bak.tmp", absoluteDamaged,
        absoluteDamaged + ".tmp", absoluteDamaged + ".bak"
    };
    for (const auto& path : paths) expect(!pathExists(path), "La prueba V1 requiere rutas ficticias libres.");
    struct Cleanup {
        std::vector<std::string> paths;
        ~Cleanup() {
            for (const auto& path : paths) {
                std::error_code ec;
                std::filesystem::remove(path, ec);
            }
        }
    } cleanup{paths};

    Career career;
    career.currentSeason = 2;
    career.currentWeek = 4;
    career.allTeams.push_back(makeTeam("V1 Valido FC", "primera division", 71, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("V1 Rival FC", "primera division", 67, 3, 3, "Balanced", "Equilibrado", 650000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("V1 Valido FC");
    expect(career.myTeam != nullptr, "La carrera V1 ficticia necesita club usuario.");
    career.saveFile = valid;
    expect(career.saveCareer(), "El guardado ficticio V1 debe completarse.");

    auto bytesOf = [](const std::string& path) {
        std::ifstream input(path, std::ios::binary);
        expect(input.is_open(), "No se puede leer la ruta ficticia V1.");
        std::ostringstream out;
        out << input.rdbuf();
        return out.str();
    };
    const std::string original = bytesOf(absoluteValid);
    expect(original.rfind("FOOTBALLITO 1\n", 0) == 0,
           "El archivo .footballito debe comenzar con la cabecera V1.");

    Career loaded;
    loaded.saveFile = valid;
    expect(loaded.loadCareer() && loaded.currentWeek == 4,
           "Una carrera ficticia .footballito valida debe poder cargarse.");

    const std::size_t payloadStart = original.find("\n\n");
    expect(payloadStart != std::string::npos && payloadStart + 2 < original.size(),
           "La prueba de corrupcion necesita contenido V1.");
    std::string corrupt = original;
    corrupt[payloadStart + 2] = corrupt[payloadStart + 2] == 'X' ? 'Y' : 'X';
    {
        std::ofstream output(absoluteDamaged, std::ios::binary | std::ios::trunc);
        expect(output.is_open(), "No se puede crear el archivo ficticio alterado.");
        output.write(corrupt.data(), static_cast<std::streamsize>(corrupt.size()));
        output.close();
        expect(output.good(), "El fixture ficticio corrupto debe quedar escrito.");
    }
    Career rejected;
    rejected.currentWeek = 77;
    rejected.saveFile = damaged;
    expect(!rejected.loadCareer(), "La carga real debe rechazar un archivo .footballito alterado.");
    expect(rejected.currentWeek == 77, "La carga fallida no debe modificar la carrera activa.");
    expect(bytesOf(absoluteValid) == original, "El save V1 valido debe conservarse byte por byte.");
}

void testFootballitoV1BackupFailurePreservesPrimary1454Q14H102() {
    const std::string relative = processScopedTestPath("build-ci/footballito_v1_backup_1454Q14H102.footballito");
    const std::string absolute = resolveProjectPath(relative);
    const std::string backup = absolute + ".bak";
    const std::vector<std::string> paths = {
        absolute, absolute + ".tmp", backup, backup + ".tmp"
    };
    for (const auto& path : paths) expect(!pathExists(path), "La prueba de respaldo V1 requiere rutas libres.");
    struct Cleanup {
        std::vector<std::string> paths;
        ~Cleanup() {
            for (const auto& path : paths) {
                std::error_code ec;
                std::filesystem::remove(path, ec);
            }
        }
    } cleanup{paths};

    Career career;
    career.currentSeason = 3;
    career.currentWeek = 4;
    career.allTeams.push_back(makeTeam("V1 Respaldo FC", "primera division", 70, 3, 3, "Balanced", "Equilibrado", 700000));
    career.allTeams.push_back(makeTeam("V1 Respaldo Rival", "primera division", 66, 3, 3, "Balanced", "Equilibrado", 650000));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("V1 Respaldo FC");
    expect(career.myTeam != nullptr, "La prueba V1 de respaldo necesita club usuario.");
    career.saveFile = relative;
    expect(career.saveCareer(), "El primer guardado .footballito debe funcionar.");

    auto readBytes = [](const std::string& path) {
        std::ifstream input(path, std::ios::binary);
        expect(input.is_open(), "El archivo ficticio debe ser legible.");
        std::ostringstream out;
        out << input.rdbuf();
        return out.str();
    };
    const std::string original = readBytes(absolute);
    expect(original.rfind("FOOTBALLITO 1\n", 0) == 0, "El respaldo debe operar sobre un contenedor V1 real.");

    std::error_code ec;
    expect(std::filesystem::create_directory(backup, ec) && !ec,
           "No fue posible crear el bloqueo ficticio de respaldo V1.");
    career.currentWeek = 5;
    expect(!career.saveCareer(), "Debe fallar el guardado V1 cuando el respaldo esta bloqueado.");
    expect(readBytes(absolute) == original,
           "El save principal V1 debe permanecer identico ante fallo de respaldo.");
    expect(!pathExists(absolute + ".tmp"),
           "El guardado fallido no debe dejar un temporal principal V1.");

    ec.clear();
    expect(std::filesystem::remove(backup, ec) && !ec,
           "Debe retirarse el bloqueo ficticio de respaldo.");
    expect(career.saveCareer(), "El siguiente guardado V1 debe funcionar sin el bloqueo.");
    Career previous;
    previous.saveFile = relative + ".bak";
    expect(previous.loadCareer() && previous.currentWeek == 4,
           "El backup .footballito.bak debe cargar la version anterior.");
    Career current;
    current.saveFile = relative;
    expect(current.loadCareer() && current.currentWeek == 5,
           "El save V1 principal debe contener el nuevo progreso.");
}

// FOOTBALLITO_TRANSFER_PURCHASE_PERSISTENCE_1454Q14H114
void testTransferPurchaseV1DiskRoundTrip1454Q14H114() {
    const std::string relative = processScopedTestPath(
        "build-ci/footballito_transfer_purchase_1454Q14H114.footballito");
    const std::string absolute = resolveProjectPath(relative);
    const std::vector<std::string> paths = {
        absolute, absolute + ".tmp", absolute + ".bak", absolute + ".bak.tmp"
    };
    for (const auto& path : paths) {
        expect(!pathExists(path), "La prueba de compra V1 requiere rutas ficticias libres.");
    }
    struct Cleanup {
        std::vector<std::string> paths;
        ~Cleanup() {
            for (const auto& path : paths) {
                std::error_code ec;
                std::filesystem::remove(path, ec);
            }
        }
    } cleanup{paths};

    Career career;
    career.currentSeason = 2;
    career.currentWeek = 1;
    career.managerReputation = 95;
    career.allTeams.push_back(makeTeam(
        "Mercado Local", "primera division", 72, 3, 3,
        "Balanced", "Equilibrado", 8000000));
    career.allTeams.push_back(makeTeam(
        "Mercado Vendedor", "primera b", 68, 3, 3,
        "Balanced", "Equilibrado", 900000));
    career.allTeams.push_back(makeTeam(
        "Mercado Destino", "primera b", 64, 2, 3,
        "Balanced", "Equilibrado", 800000));
    career.allTeams[0].sponsorWeekly = 140000;
    career.allTeams[0].fanBase = 80;
    career.allTeams[0].trainingFacilityLevel = 5;
    career.allTeams[0].youthFacilityLevel = 5;
    career.allTeams[0].assistantCoach = 84;
    career.allTeams[0].performanceAnalyst = 84;
    career.allTeams[1].fanBase = 12;
    career.allTeams[1].trainingFacilityLevel = 1;
    career.allTeams[1].youthFacilityLevel = 1;
    career.allTeams[1].sponsorWeekly = 35000;
    career.allTeams[1].players[0].wantsToLeave = true;
    career.allTeams[1].players[0].ambition = 35;
    career.allTeams[1].players[0].professionalism = 80;
    career.allTeams[1].players[0].adaptation = 80;
    ensureTeamIdentity(career.allTeams[0]);
    ensureTeamIdentity(career.allTeams[1]);
    career.allTeams[1].addPlayer(makePlayer(
        "Mercado Vendedor_Extra1", "MED", 66, 74, 22, 74, 76));
    career.allTeams[1].addPlayer(makePlayer(
        "Mercado Vendedor_Extra2", "DEL", 65, 73, 23, 72, 75));
    career.setActiveDivision("primera division");
    career.myTeam = career.findTeamByName("Mercado Local");
    Team* seller = career.findTeamByName("Mercado Vendedor");
    expect(career.myTeam != nullptr && seller != nullptr,
           "Se requieren comprador y vendedor ficticios.");
    expect(seller->players.size() > 18,
           "El vendedor ficticio debe cumplir la plantilla minima.");

    career.saveFile = relative;
    expect(career.saveCareer(),
           "El guardado V1 previo a la compra debe completarse.");
    const std::string playerName = "Mercado Vendedor_P1";
    const long long buyerBefore = career.myTeam->budget;
    const long long sellerBefore = seller->budget;
    ServiceResult purchase = buyTransferTargetService(
        career, "Mercado Vendedor", playerName,
        NegotiationProfile::Safe, NegotiationPromise::Starter);
    expect(purchase.ok, "Debe poder comprarse el jugador ficticio: " +
                        joinLines(purchase.messages));
    expect(career.myTeam->budget < buyerBefore && seller->budget > sellerBefore,
           "El fichaje debe cobrar al comprador y pagar al vendedor.");
    const long long buyerAfter = career.myTeam->budget;
    const long long sellerAfter = seller->budget;
    const auto found = std::find_if(
        career.myTeam->players.begin(), career.myTeam->players.end(),
        [&](const Player& candidate) { return candidate.name == playerName; });
    expect(found != career.myTeam->players.end(),
           "El futbolista comprado debe figurar en el equipo comprador.");
    const Player signedPlayer = *found;

    const ServiceResult saved = saveCareerService(career);
    expect(saved.ok && pathExists(absolute),
           "El servicio real debe guardar el fichaje en disco.");
    {
        std::ifstream file(absolute, std::ios::binary);
        std::string header;
        expect(file.is_open() && static_cast<bool>(std::getline(file, header)) &&
                   header == "FOOTBALLITO 1",
               "El guardado del fichaje debe utilizar el contenedor V1.");
    }
    expect(pathExists(absolute + ".bak"),
           "La compra guardada debe preservar el estado anterior en .bak.");

    Career loaded;
    loaded.saveFile = relative;
    expect(loaded.loadCareer(),
           "La carrera ficticia V1 con el fichaje debe volver a cargar.");
    Team* loadedBuyer = loaded.findTeamByName("Mercado Local");
    Team* loadedSeller = loaded.findTeamByName("Mercado Vendedor");
    expect(loadedBuyer != nullptr && loadedSeller != nullptr &&
               loaded.myTeam == loadedBuyer,
           "La carga debe restaurar los clubes y el manager activo.");
    expect(loadedBuyer->budget == buyerAfter && loadedSeller->budget == sellerAfter,
           "Los presupuestos deben permanecer iguales despues de cargar.");
    const auto countPlayer = [&](const Team* team) {
        return std::count_if(team->players.begin(), team->players.end(),
            [&](const Player& candidate) { return candidate.name == playerName; });
    };
    expect(countPlayer(loadedBuyer) == 1 && countPlayer(loadedSeller) == 0,
           "El jugador debe aparecer exactamente una vez y no regresar al vendedor.");
    const auto loadedSigned = std::find_if(
        loadedBuyer->players.begin(), loadedBuyer->players.end(),
        [&](const Player& candidate) { return candidate.name == playerName; });
    expect(loadedSigned != loadedBuyer->players.end() &&
               loadedSigned->wage == signedPlayer.wage &&
               loadedSigned->contractWeeks == signedPlayer.contractWeeks &&
               loadedSigned->releaseClause == signedPlayer.releaseClause &&
               loadedSigned->promisedPosition == signedPlayer.promisedPosition &&
               !loadedSigned->onLoan,
           "El contrato y la propiedad del jugador deben persistir.");

    ServiceResult repeated = buyTransferTargetService(
        loaded, "Mercado Vendedor", playerName,
        NegotiationProfile::Safe, NegotiationPromise::Starter);
    expect(!repeated.ok &&
               loadedBuyer->budget == buyerAfter &&
               loadedSeller->budget == sellerAfter &&
               countPlayer(loadedBuyer) == 1 && countPlayer(loadedSeller) == 0,
           "Una compra repetida tras cargar debe rechazarse sin cargos duplicados.");
}

}  // namespace

int main() {
    const vector<pair<string, void (*)()>> tests = {
        {"match_center_state", runMatchCenterTests},
        {"team_ai_momentum", runTeamAiMomentumTests},
        {"validation_suite", testValidationSuiteReflectsRosterAudit},
        {"validation_suite_concurrency", testValidationSuiteSupportsConcurrentRuns},
        {"loaded_player_profiles", testLoadedPlayersHaveBoundedProfileMetrics},
        {"match_engine_structure", testMatchSimulationProducesStructuredPhases},
        {"dangerous_attacks_counting", testDangerousAttacksAreCountedOncePerThreateningSequence},
        {"interactive_match_decision_points", testInteractiveMatchInvokesManagerAtDecisionPoints},
        {"interactive_match_energy", testMatchEnergyHistory},
        {"matchday_results", testMatchdayResults},
        {"club_management_press", testClubPress},
        {"club_management_cup_press", testClubCupPress},
        {"club_management_promises", testClubPromises},
        {"club_management_stadium", testClubStadium},
        {"club_management_awards", testClubAwards},
        {"club_management_history_coach", testClubHistoryAndCoach},
        {"club_management_persistence", testClubPersistence},
        {"live_kickoffs", testLiveKickoffs},
        {"match_replay_lineups", testMatchReplayLineups},
        {"match_replay_controls", testMatchReplayControls},
        {"match_replay_keeper", testMatchReplayKeeper},
        {"live_added_time", testLiveAllowance},
        {"live_team_talks", testLiveTalks},
        {"live_weather", testLiveWeather},
        {"live_minutes", testLiveMinutes},
        {"matchday_orders", testMatchdayOrders},
        {"matchday_assistant", testMatchdayAssistant},
        {"matchday_limits", testMatchdayLimits},
        {"cpu_formation_variety", testCpuFormationVariety},
        {"interactive_match_formation", testLiveFormationDecision},
        {"interactive_match_shot_identity", testLiveShotIdentity},
        {"interactive_match_tactical_change", testInteractiveMatchAppliesHumanTacticalChange},
        {"interactive_match_instruction_change", testInteractiveMatchAppliesHumanInstructionChange},
        {"interactive_match_combined_adjustment", testInteractiveMatchAppliesCombinedHumanAdjustments},
        {"interactive_match_recent_events_order", testInteractiveMatchRecentEventsAreChronological},
        {"interactive_match_ai_substitution_visible", testInteractiveMatchExposesAiSubstitutionToMatchCenter},
        {"interactive_match_manual_substitution", testInteractiveMatchAppliesManualSubstitution},
        {"interactive_match_invalid_substitution", testInteractiveMatchRejectsInvalidSubstitution},
        {"interactive_match_five_substitutions", testInteractiveMatchAllowsFiveManualSubstitutions},
        {"interactive_match_rejects_reentry", testInteractiveMatchRejectsPlayerReentry},
        {"interactive_match_career_context", testInteractiveMatchSupportsCareerContext},
        {"match_player_advanced_stats", testPlayerAdvancedStatsAreAccumulated},
        {"match_player_ratings_potm", testPlayerOfTheMatchMatchesHighestFinalRating},
        {"tactical_fatigue", testHighPressRaisesPhaseFatigue},
        {"low_block_chance_quality", testLowBlockSuppressesChanceQuality},
        {"competition_rules_csv", testCompetitionRulesLoadFromCsv},
        {"runtime_load_validation", testRuntimeValidationFlagsBrokenLoadedSquad},
        {"startup_data_validation", testStartupValidationSummaryExposesExternalAudit},
        {"competition_group_table", testCompetitionGroupTableScopesActiveGroup},
        {"team_id_repository", testTeamRepositoryResolvesStableIds},
        {"career_service_wrapper", testCareerServiceWrapperProducesGameplayOutputs},
        {"new_career_invalid_club_preserves_state", testStartCareerRejectsUnknownClubWithoutMutatingExistingCareer},
        {"new_career_exact_club", testStartCareerUsesExactRequestedClubAndRebuildsLinks},
        {"game_settings_cycle", testGameSettingsCycleAndDifficultyImpact},
        {"game_settings_persistence", testGameSettingsPersistenceAndFrontendScope},
        {"transfer_appeal_refresh", testTransferAppealRefreshesWithSquadAndWeek},
        {"transfer_affordability", testTransferEvaluationPenalizesUnaffordableDeals},
        {"transfer_shortlist", testTransferShortlistRewardsScoutedNeed},
        {"squad_sale_candidates", testSquadPlannerFlagsUnusedSeniorSaleCandidates},
        {"transfer_negotiation", testTransferNegotiationBuildsStructuredDeal},
        {"season_transition", testSeasonTransitionAdvancesCareerWithoutUiDependencies},
        {"lineup_preset_roundtrip", testLineupPresetRoundTrip},
        {"lineup_preset_replacements", testLineupPresetReplacements},
        {"player_identity_imports", testPlayerIdentityImports},
        {"player_club_trail", testPlayerClubTrail},
        {"match_specialists", testMatchSpecialists},
        {"natural_flanks", testNaturalFlanksAndManualLineup},
        {"player_history_roundtrip", testPlayerHistoryRoundTrip},
                                {"simulated_week_save_load_roundtrip", testSimulatedLeagueWeekRoundTripPreservesResults},
{"full_season_simulated_five_divisions", testFullSeasonSimulatedFiveDivisions},
{"five_division_consecutive_seasons", testFiveDivisionConsecutiveSeasonsPreserveStructure},
{"five_consecutive_season_transitions", testFiveConsecutiveSeasonTransitionsPreserveCareer},
{"unemployed_season_transition", testUnemployedCareerSurvivesSeasonEnd},
        {"season_transition_standings", testSeasonTransitionPromotesByStandingsNotSquadValue},
        {"segunda_tercera_a_promotion_sync", testSegundaUsesTerceraAChampionAndPlayoffWinner},
        {"segunda_tercera_a_relegation_sync", testSegundaTerceraARelegationConsistency},
        {"tercera_a_b_transition_consistency", testTerceraATerceraBTransitionConsistency},
        {"primera_b_promotion_sync", testPrimeraBPromotionAppearsInPrimeraNextSeason},
        {"primera_b_active_full_promotion_sync", testPrimeraBActiveCareerPromotesChampionAndLiguillaWinner},
        {"primera_full_promotion_relegation_sync", testPrimeraAndPrimeraBFullPromotionRelegationSync},
        {"season_service", testSeasonServiceReturnsStructuredWeekResult},
        {"opponent_report", testOpponentReportExplainsNextFixture},
        {"match_analysis_store", testMatchAnalysisStoreProducesStructuredCareerData},
        {"match_center_service", testMatchCenterServiceBuildsStructuredView},
        {"dressing_room_service", testDressingRoomServiceFlagsPromiseAndFatigueRisk},
        {"dressing_room_tension", testDressingRoomSnapshotTracksSocialTension},
        {"scouting_confidence", testScoutingConfidenceReflectsStaffQuality},
        {"world_state_seed", testWorldStateSeedsPromisesAndRecords},
        {"world_state_promises", testWeeklyWorldStateResolvesMinutesPromise},
        {"season_promise_carryover", testSeasonTransitionResolvesCarryoverPromises},
        {"training_microcycle", testWeeklyTrainingScheduleAdaptsToCongestion},
        {"individual_training_advice", testIndividualTrainingOptionsAndAdvice},
        {"individual_training_selection_reload", testIndividualTrainingSelectionAndReload},
        {"individual_training_weekly_impact", testIndividualTrainingWeeklyImpact},
        {"team_meeting", testTeamMeetingImprovesMorale},
        {"player_instruction_service", testPlayerInstructionServiceCyclesInstruction},
        {"inbox_medical_decision", testInboxDecisionPrioritizesRecovery},
        {"inbox_weekly_digest_decision", testInboxDecisionConsumesWeeklyDigest},
        {"staff_review", testStaffReviewImprovesWeakestArea},
        {"scouting_assignments", testScoutingAssignmentShowsInReport},
        {"role_duty_snapshot", testRoleDutyShapesMatchSnapshot},
        {"club_world_metadata", testTeamIdentitySeedsWorldMetadata},
        {"club_prestige_divisions", testClubPrestigeUsesCanonicalTerceraDivisionIds},
        {"manager_inbox", testManagerInboxTracksNewsAndScouting},
        {"configured_world_data", testConfiguredWorldDataLoads},
        {"localization_support", testLocalizationSupportsMultipleLanguages},
        {"league_registry_data", testLeagueRegistryLoadsConfiguredData},
        {"analytics_inbox_blocks", testAnalyticsAndInboxServicesProduceUsefulBlocks},
        {"manager_hub_digest", testManagerHubDigestCombinesStaffAndAgenda},
        {"manager_advice", testManagerAdviceHighlightsUrgentActions},
        {"suggested_board_objective", testSuggestedBoardObjectiveReasonMatchesSituation},
        {"career_storylines_fixture_context", testCareerStorylinesAddChileanFixtureContext},
        {"transfer_briefing", testTransferBriefingBuildsActionableMarketView},
        {"scouting_briefing_uncertainty", testScoutingBriefingMasksUncertainAttributes},
        {"transfer_window_rules", testTransferWindowBlocksImmediateDeals},
        {"transfer_buy_and_loans", testTransferServicesMoveBoughtAndLoanedPlayers},
        {"transfer_sale_precontract", testTransferSaleAndPreContract},
        {"weekly_transfer_notification", testWeeklyTransferRecordsNotification},
        {"incoming_offer_accept_funded", testIncomingOfferAcceptFunded1454H93},
        {"incoming_offer_reject_unfunded", testIncomingOfferRejectUnfunded1454H93},
        {"incoming_offer_recheck_budget", testIncomingOfferRecheckBudget1454H93},
        {"incoming_offer_reject_bad_counter", testIncomingOfferRejectBadCounter1454H93},
        {"incoming_offer_accept_good_counter", testIncomingOfferAcceptGoodCounter1454H93},
        {"market_pulse_window", testMarketPulseReflectsClosedWindow},
        {"career_runtime_scope", testCareerRuntimeScopeRestoresContext},
        {"season_service_runtime_forwarding", testSeasonServiceForwardsRuntimeMessages},
        {"weekly_finance_regression", testWeeklyFinanceRegressionBaseline},
        {"weekly_contract_regression", testWeeklyContractRegressionBaseline},
        {"weekly_physical_regression", testWeeklyPhysicalStateRegressionBaseline},
        {"background_division_regression", testBackgroundDivisionWeekRegressionBaseline},
        {"rest_calendar_cup", testRestCalendarLeagueAndCup},
        {"rest_across_weeks", testRestAcrossWeeksAndRotations},
        {"rest_daily_recovery", testGradualRestRecovery},
        {"national_cup_draw_save", testNationalCupDrawAndSave},
        {"national_cup_short_calendar", testNationalCupShortCalendar},
        {"national_cup_dates_no_collision", testNationalCupDatesDoNotCollideWithLeague},
        {"supercup_double", testSupercupAndDouble},
        {"supercup_january_live", testSupercupJanuaryLive},
        {"league_cup_season", testLeagueCupSeason},
        {"national_cup_live_bans", testNationalCupLiveAndSuspensions},
        {"season_cup_double_forfeit", testSeasonCupDoubleForfeitHasNoChampion},
        {"season_cup_regression", testSeasonCupRegressionBaseline},
        {"active_match_regression", testActiveDivisionMatchRegressionBaseline},
        {"post_week_action_digest", testPostWeekSimulationAddsActionableDigest},
        {"human_manager_persistence", testHumanManagerProfilesPersistAcrossSaveSerialization},
        {"weekly_dashboard_report", testWeeklyDashboardReportHighlightsHumanManagersAndAgenda},
        {"weekly_focus_snapshot", testWeeklyFocusSnapshotPrioritizesUrgentClubState},
        {"weekly_decision_service", testWeeklyDecisionServiceAppliesActionableConsequences},
        {"debt_infrastructure_consequences", testDebtAndInfrastructureConsequencesAreEnforced},
        {"match_center_weekly_decision_loop", testMatchCenterRecommendationsFeedWeeklyDecisionLoop},
        {"auto_weekly_decision_match_context", testAutoWeeklyDecisionUsesMatchCenterContext},
        {"ai_club_style_transfer_limits", testAiClubStyleTransferLimitsApplied},
        {"ai_human_tactics_unchanged", testAiHumanTeamTacticsRemainUnchanged},
        {"match_administrative_analysis", testAdministrativeMatchAnalysisIsNotDraw},
        {"match_insufficient_players", testInsufficientPlayersAdministrativeResults},
        {"ai_starting_xi_availability", testStartingXiNeverSelectsUnavailablePlayers},
        {"ai_difficulty_tactics", testCpuTacticsRespectGameDifficulty},
        {"personality_cpu_tactics", testTeamPersonalityProfileShapesCpuTactics},
        {"personality_transfer_eval", testTransferEvaluationReflectsClubPersonality},
        {"opponent_personality_report", testOpponentReportIncludesCompetitivePersonality},
        {"next_opponent_plan", testNextOpponentPlanBuildsActionableLines},
        {"match_preparation_plan_service", testMatchPreparationPlanServiceAppliesOpponentInstruction},
        {"match_preparation_preview", testMatchPreparationMatchesPreview},
        {"late_match_urgency", testLateDeficitRaisesUrgencyInMatchPhase},
        {"instruction_chance_profiles", testMatchInstructionsShapeChanceProfiles},
        {"injury_replacement", testMatchInjuryTriggersRealReplacement},
        {"ai_fixed_match_bench", testAiSubstitutionsKeepInitialBench},
        {"ai_in_match_difficulty_tactics", testAiInMatchTacticsRespectDifficulty},
        {"ai_tactical_timeline_cooldown", testAiTacticalTimelineAndCooldown},
        {"ai_full_match_difficulty_integration", testFullMatchDifficultyIntegration},
        {"ai_difficulty_substitutions", testAiDifficultyInMatchSubstitutions},
        {"ai_match_substitution", testAiMatchManagerPerformsAndReportsSubstitution},
        {"transfer_medical_risk", testTransferEvaluationPenalizesMedicalRisk},
        {"monthly_development", testMonthlyDevelopmentCycleImprovesStableProspects},
        {"match_center_adjustments", testMatchCenterAddsRecommendedAdjustments},
        {"ignored_archived_folders", testIgnoredArchivedFoldersConfigSuppressesKnownWarnings},
        {"teams_txt_folder_aliases", testTeamsTxtFolderAliasesDoNotTriggerOrphanWarnings},
        {"interactive_renewal_negotiation", testInteractiveRenewalNegotiationOutcomes},
        {"renewal_negotiation_rounds", testRenewalNegotiationRoundLifecycle},
        {"club_transfer_initialization", testClubTransferNegotiationInitialization},
        {"club_transfer_offer_evaluation", testClubTransferNegotiationOfferEvaluation},
        {"club_transfer_round_lifecycle", testClubTransferNegotiationRoundLifecycle},
        {"player_transfer_initialization", testPlayerTransferNegotiationInitialization},
        {"player_transfer_offer_evaluation", testPlayerTransferNegotiationOfferEvaluation},
        {"player_transfer_round_lifecycle", testPlayerTransferNegotiationRoundLifecycle},
        {"interactive_transfer_finalization", testInteractiveTransferFinalization},
        {"career_daily_calendar_defaults", testCareerDailyCalendarDefaults},
        {"preseason_full_january", testPreseasonFullJanuary},
        {"preseason_training_match_center", testPreseasonTrainingAndMatchCenter},
        {"preseason_reload_weekly", testPreseasonReloadAndWeeklyAdvance},
        {"career_daily_save_compatibility", testCareerDailyCalendarSaveCompatibility},
        {"career_real_calendar_dates", testCareerRealCalendarDates},
        {"career_daily_advance_service", testCareerDailyAdvanceService},
        {"career_daily_sunday_close", testCareerDailySundayWeeklyClose},
        {"career_preplayed_week_no_duplicates", testCareerAlreadyPlayedWeekNotRepeated},
        {"career_play_scheduled_match", testCareerScheduledMatchCanBePlayedSeparately},
        {"career_projected_fixture_dates", testCareerProjectedLeagueFixtureDates},
        {"league_weekday_distribution", testLeagueWeekdayDistribution},
        {"league_daily_results_and_reload", testLeagueDailyResultsAndReload},
        {"league_week_from_midweek", testLeagueWeekFromMidweek},
        {"league_daily_and_weekly_agree", testLeagueDailyAndWeeklySimulationAgree},
        {"interactive_renewal_signing", testInteractiveRenewalSigningService},
        {"renewal_next_season", testRenewalAvailableInNextSeason},
        {"negotiation_agent_costs", testNegotiationTracksAgentCosts},
        {"multiple_save_games", testNewCareersUseIndependentSaveFiles},
        {"fixtures_2026_14_clubs", testFootballito2026LeagueSchedules},
        {"legacy_real_careers_2026", testFootballitoLegacyCareerLoad2026},
        {"save_backup", testSaveCareerCreatesBackup},
        {"save_backup_failure_preserves_primary", testSaveCareerBackupFailurePreservesPrimary},
        {"save_backup_independent_recovery", testRecoverBackupIntoIndependentCopy},
        {"save_overwrite_structure", testSaveCareerOverwriteDoesNotKeepTrailingBlocks},
        {"save_nested_directory", testSaveCareerCreatesNestedDirectory},
        {"app_services_report_split", testAppServiceReportsAreSeparatedFromMainOrchestrator},
        {"app_services_scouting_split", testAppServiceScoutingIsSeparatedFromMainOrchestrator},
        {"app_services_transfers_split", testAppServiceTransfersAreSeparatedFromMainOrchestrator},
        {"app_services_club_split", testAppServiceClubIsSeparatedFromMainOrchestrator},
        {"app_services_manager_split", testAppServiceManagerIsSeparatedFromMainOrchestrator},
        {"app_services_weekly_split", testAppServiceWeeklyIsSeparatedFromMainOrchestrator},
        {"app_services_career_split", testAppServiceCareerIsSeparatedFromMainOrchestrator},
        {"gui_critical_event_notifications", testGuiActionsRegisterCriticalEvents},
        {"gui_keyboard_shortcuts", testGuiKeyboardShortcutsAreIntegrated},
        {"new_career_navigation", testNewCareerNavigationGuardsShortcutsAndKeepsFrontendAudioScope},
        {"gui_player_context_menu", testGuiPlayerContextMenuIsIntegrated},
        {"project_root_paths", testProjectPathsResolveFromNestedWorkingDirectory},
        {"simulate_match_state", testSimulateMatchAppliesPostProcessState},
        {"world_legacy_report_stats", testWorldLegacyReportStatistics1454N8},
        {"save_load_roundtrip", testSaveLoadRoundTripPreservesCareerState},
        {"daily_autosave_records", testDailyAutosavePreservesPlayerAndMatchRecords},
        {"save_schema_integrity", testSaveSchemaAndIntegrityRejectCorruptPayload},
        {"save_v1_container_corruption", testFootballitoV1ContainerRejectsCorruption1454Q14H102},
        {"save_v1_disk_corruption", testFootballitoV1DiskLoadRejectsCorruption1454Q14H102},
        {"save_v1_backup_failure", testFootballitoV1BackupFailurePreservesPrimary1454Q14H102},
        {"transfer_purchase_v1_roundtrip", testTransferPurchaseV1DiskRoundTrip1454Q14H114},
        {"legacy_renewal_season", testLegacyRenewalSeasonFieldCompatibility},
        {"external_json_mod_loader", testExternalJsonLoaderAddsModLeagueAndAdvancedPlayers},
        {"unemployed_disk_roundtrip", testUnemployedCareerDiskRoundTrip},
        {"legacy_division_ids", testLegacyDivisionIdentifiersCanonicalizeOnLoad},
        {"loader_fallback", testLoadTeamFromDirectoryFallsBackAndResolvesRawPositions},
        {"fair_play_revenue_salary_cap", testFairPlaySalaryCapFollowsRevenueLimit},
#ifdef _WIN32
        {"footballito_window_frames", testFootballitoWindowFrames},
        {"match_card_substitution", testMatchCardSubstitution},
        {"matchday_motion", testMatchdayMotion},
        {"match_view_layout", testMatchViewLayout},
        {"match_view_substitutes", testMatchViewSubstitutes},
        {"match_view_instructions", testMatchViewInstructions},
        {"match_view_replay", testMatchViewReplay},
        {"scroll_partial_panels", testScrollKeepsPartialPanelsVisible},
        {"scroll_tactics_combo_sizes", testTacticsScrollKeepsComboSizes},
        {"compact_career_headers", testCompactCareerAndPinnedHeaders},
        {"new_career_form_catalog", testNewCareerFormUsesOfficialCatalog},
        {"career_tab_memory", testCareerTabMemory},
        {"club_page_navigation_style", testClubPageNavigationAndStyle},
        {"management_view_filters", testManagementViewFiltersChangeVisibleContent},
        {"calendar_match_preview", testCalendarModelShowsMatchPreparationPreview},
        {"calendar_unemployed_fixtures", testCalendarModelShowsUnemployedDivisionFixtures},
        {"calendar_current_round_results", testCalendarCurrentRoundResults},
        {"preseason_calendar_opponent", testPreseasonCalendarAndOpponent},
        {"board_pressure_panel", testBoardModelShowsInstitutionalPressurePanel},
        {"finance_fair_play", testFinancesModelShowsFairPlayPressure},
        {"player_profile_staff_report", testPlayerProfileShowsFmStyleStaffReport},
        {"transfer_feed_focus", testTransferFeedStaysMarketFocusedAcrossFilters},
        {"transfer_search_toggle", testTransferSearchToggle},
        {"transfer_search_terms", testTransferSearchTerms},
        {"transfer_market_filters", testTransferMarketFilters},
        {"transfer_column_sorting", testTransferColumnSorting},
        {"youth_filters_and_summary", testYouthFiltersAndSummary},
        {"youth_progress_and_advice", testYouthProgressAndAdvice},
        {"youth_table_ordering", testYouthTableOrdering},
        {"player_sheet_selection", testPlayerSheetSelection},
        {"lineup_preset_draft", testLineupPresetDraft},
        {"lineup_comparison_metrics", testLineupComparisonMetrics},
        {"lineup_comparison_availability", testLineupComparisonAvailability},
        {"lineup_comparison_advice", testLineupComparisonAdvice},
        {"opponent_preview", testOpponentPreview},
        {"opponent_preview_missing_data", testOpponentPreviewMissingData},
        {"tactics_board_layout", testTacticsBoardLayout},
        {"tactics_board_advice", testTacticsBoardAdvice},
        {"tactics_board_draft", testTacticsBoardDraft},
        {"transfer_combined_comparison", testCombinedTransferFiltersAndComparison},
        {"transfer_player_buttons", testTransferPlayerButtons},
        {"transfer_pagination", testTransferPagination},
        {"transfer_selection_source", testTransferTargetsUseSelectablePrimaryList},
        {"gui_career_switch_session", testGuiSwitchCareersUpdatesDashboardAndSquad1454P1B},
        {"dashboard_metrics_kpis", testDashboardMetricsExposeSquadKpis},
        {"dashboard_action_cue", testDashboardActionCueHighlightsHardRisks},
#endif
    };

    const char* requestedTest = std::getenv("FOOTBALLITO_TEST_FILTER");
    const bool onlySelected = requestedTest && requestedTest[0] != '\0';
    bool foundSelected = false;
    int failures = 0;
    for (const auto& test : tests) {
        if (onlySelected && test.first != requestedTest) continue;
        foundSelected = true;
        try {
            test.second();
            cout << "[PASS] " << test.first << '\n';
        } catch (const exception& ex) {
            ++failures;
            cerr << "[FAIL] " << test.first << ": " << ex.what() << '\n';
        }
    }

    if (onlySelected && !foundSelected) {
        cerr << "[FAIL] Prueba no encontrada: " << requestedTest << endl;
        return 2;
    }

    if (failures == 0) {
        cout << "All tests passed." << endl;
        return 0;
    }

    cerr << failures << " test(s) failed." << endl;
    return 1;
}
