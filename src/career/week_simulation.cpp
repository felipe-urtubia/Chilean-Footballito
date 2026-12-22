#include "career/board_objective.h"
#include "career/club_management.h"
#include "career/season_cup.h"
#include "career/week_simulation.h"
#include "career/career_service.h"
#include "week_match_helpers.h"

#include "career/app_services.h"
#include "career/career_modules.h"
#include "career/gameplay_reports.h"
#include "ai/team_ai.h"
#include "career/match_analysis_store.h"
#include "career/league_fixture_dates.h"
#include "career/dressing_room_service.h"
#include "career/career_reports.h"
#include "career/career_runtime.h"
#include "career/season_transition.h"
#include "career/career_support.h"
#include "career/player_development.h"
#include "career/staff_service.h"
#include "career/team_management.h"
#include "career/world_state_service.h"
#include "career/game_events_system.h"
#include "competition.h"
#include "development/monthly_development.h"
#include "simulation.h"
#include "simulation/match_center.h"
#include "transfers/negotiation_system.h"
#include "transfers/transfer_market.h"
#include "engine/social_system.h"
#include "engine/rival_ai.h"
#include "engine/rivalry_system.h"
#include "engine/manager_stress.h"
#include "engine/debt_system.h"
#include "engine/facilities_system.h"
#include "utils.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <sstream>
#include <unordered_map>
#include <utility>

using namespace std;

namespace {



TeamId safeActiveTeamIdAt(const Career& career, size_t index) {
    if (index > static_cast<size_t>(numeric_limits<int>::max())) return kInvalidTeamId;
    return career.getActiveTeamIdAt(static_cast<int>(index));
}







void weeklyDashboard(const Career& career) {
    if (!career.myTeam) return;
    emitUiMessage("");
    for (const string& line : formatCareerReportLines(buildWeeklyDashboardReport(career))) {
        emitUiMessage(line);
    }
    emitUiMessage("");
    emitUiMessage("--- CENTRO SEMANAL DE DECISIONES ---");
    for (const string& line : buildWeeklyDecisionOptions(career)) {
        emitUiMessage(line);
    }
    
    // === Mostrar Sistemas de Gameplay ===
    emitUiMessage("");
    emitUiMessage("--- SISTEMAS DE JUGABILIDAD ---");
    
    // Reportes de vestuario
    auto dressingRoomBrief = gameplay_reports::getDressingRoomBrief(career.dressingRoomDynamics);
    for (const auto& line : dressingRoomBrief) {
        emitUiMessage(line);
    }
    
    // Alertas del manager
    auto managerAlerts = gameplay_reports::getManagerCriticalAlerts(career.managerStress);
    if (!managerAlerts.empty()) {
        emitUiMessage("");
        for (const auto& alert : managerAlerts) {
            emitUiMessage(alert);
        }
    }
    
    // Alertas de deuda
    auto debtAlerts = gameplay_reports::getDebtAlerts(career.debtStatus);
    if (!debtAlerts.empty()) {
        emitUiMessage("");
        for (const auto& alert : debtAlerts) {
            emitUiMessage(alert);
        }
    }
    
    // Rivalidades destacadas
    auto rivalryHighlights = gameplay_reports::getRivalryHighlights(career.rivalryDynamics, career.myTeam->name);
    if (!rivalryHighlights.empty()) {
        emitUiMessage("");
        for (const auto& highlight : rivalryHighlights) {
            emitUiMessage(highlight);
        }
    }
    
    // Sugerencias de instalaciones
    auto facilitySuggestions = gameplay_reports::getFacilitySuggestions(career.infrastructure, career.myTeam->budget);
    if (!facilitySuggestions.empty()) {
        emitUiMessage("");
        for (const auto& suggestion : facilitySuggestions) {
            emitUiMessage(suggestion);
        }
    }
}

void applyClubEvent(Career& career) {
    if (!career.myTeam || randInt(1, 100) > 15) return;
    int event = randInt(1, 6);
    if (event == 1) {
        long long bonus = 50000 + randInt(0, 30000);
        career.myTeam->budget += bonus;
        career.addNews("Nuevo patrocinio para " + career.myTeam->name + " por $" + to_string(bonus) + ".");
        emitUiMessage("[Evento] Patrocinio sorpresa: +" + to_string(bonus));
        return;
    }
    if (event == 2) {
        career.myTeam->morale = clampInt(career.myTeam->morale - 5, 0, 100);
        career.addNews("La hinchada presiona a " + career.myTeam->name + " tras los ultimos resultados.");
        emitUiMessage("[Evento] Protesta de hinchas: moral -5.");
        career_events::EventNotificationSystem::recordEvent(
            career_events::EventType::MoraleAlert,
            "Protesta de hinchas",
            "Baja moral en el equipo. La hinchada presiona tras los ultimos resultados (-5 moral)."
        );
        return;
    }
    if (event == 3) {
        if (career.myTeam->players.empty()) return;
        int index = randInt(0, static_cast<int>(career.myTeam->players.size()) - 1);
        Player& player = career.myTeam->players[static_cast<size_t>(index)];
        player.injured = true;
        player.injuryType = "Leve";
        player.injuryWeeks = randInt(1, 2);
        player.injuryHistory++;
        career.addNews(player.name + " sufre una lesion leve en entrenamiento.");
        emitUiMessage("[Evento] Accidente en entrenamiento: " + player.name +
                      " fuera " + to_string(player.injuryWeeks) + " semanas.");
        career_events::EventNotificationSystem::recordEvent(
            career_events::EventType::CriticalInjury,
            "Lesión en entrenamiento",
            player.name + " sufre una lesión leve. Baja estimada: " + to_string(player.injuryWeeks) + " semanas."
        );
        return;
    }
    if (event == 4) {
        for (auto& player : career.myTeam->players) {
            if (player.age > 29 || player.startsThisSeason > 1) continue;
            player.happiness = clampInt(player.happiness - 5, 1, 99);
            player.unhappinessWeeks = clampInt(player.unhappinessWeeks + 1, 0, 52);
            player.socialGroup = "Frustrados";
            career.addNews("Vestuario: " + player.name + " pide una conversacion por falta de minutos.");
            emitUiMessage("[Evento] Vestuario tenso: " + player.name + " reclama mas protagonismo.");
            career_events::EventNotificationSystem::recordEvent(
                career_events::EventType::ManagerAlert,
                "Jugador frustrado",
                player.name + " reclama más minutos. ¡Atiende al vestuario!"
            );
            return;
        }
    }
    if (event == 5) {
        const Player* best = nullptr;
        for (const auto& player : career.myTeam->players) {
            if (player.injured) continue;
            if (!best || player.skill > best->skill) best = &player;
        }
        if (best) {
            int idx = static_cast<int>(best - &career.myTeam->players[0]);
            Player& player = career.myTeam->players[static_cast<size_t>(idx)];
            player.wantsToLeave = player.ambition >= 60;
            player.happiness = clampInt(player.happiness - 3, 1, 99);
            career.addNews("Mercado: un club grande empieza a seguir a " + player.name + ".");
            emitUiMessage("[Evento] Mercado: aumenta el interes externo por " + player.name + ".");
            career_events::EventNotificationSystem::recordEvent(
                career_events::EventType::PlayerOffered,
                "Interés de mercado",
                "Un club grande sigue a " + player.name + ". ¡Prepárate para una posible oferta!"
            );
            return;
        }
    }

    int maxSquad = getCompetitionConfig(career.myTeam->division).maxSquadSize;
    if (maxSquad > 0 && static_cast<int>(career.myTeam->players.size()) >= maxSquad) return;
    int minSkill = 0;
    int maxSkill = 0;
    getDivisionSkillRange(career.myTeam->division, minSkill, maxSkill);
    int youthBoost = max(0, career.myTeam->youthFacilityLevel - 1);
    Player youth = makeRandomPlayer("MED", minSkill + youthBoost, maxSkill + youthBoost, 16, 18);
    youth.potential = clampInt(youth.skill + randInt(8 + youthBoost, 15 + youthBoost), youth.skill, 99);
    career.myTeam->addPlayer(youth, career.currentSeason);
    career.addNews("La cantera promociona a " + youth.name + " en " + career.myTeam->name + ".");
    emitUiMessage("[Evento] Cantera: se unio " + youth.name + " (pot " + to_string(youth.potential) + ").");
}



void maybeInvokeIdle() {
    if (IdleCallback callback = idleCallback()) {
        callback();
    }
}



void updateSquadDynamics(Career& career, int pointsDelta) {
    DressingRoomSnapshot snapshot = dressing_room_service::applyWeeklyUpdate(career, pointsDelta);
    if (!snapshot.summary.empty()) {
        emitUiMessage("[Vestuario] " + snapshot.summary);
    }
    for (size_t i = 0; i < snapshot.alerts.size() && i < 2; ++i) {
        emitUiMessage("[Vestuario] " + snapshot.alerts[i]);
    }
}

void runMonthlyDevelopment(Career& career) {
    if (career.currentWeek <= 0 || career.currentWeek % 4 != 0) return;
    for (int i = 0; i < career.getActiveTeamCount(); ++i) {
        Team* team = career.getActiveTeamAt(i);
        if (!team) continue;
        const development::MonthlyDevelopmentSummary summary =
            development::runMonthlyDevelopmentCycle(*team, career.currentWeek);
        if (team == career.myTeam && summary.improvedPlayers > 0) {
            career.addNews("Informe juvenil: " + to_string(summary.improvedPlayers) +
                           " jugador(es) joven(es) mejoran este mes.");
            if (summary.acceleratedProspects > 0) {
                career.addNews("Informe de cantera: " + to_string(summary.acceleratedProspects) +
                               " prospecto(s) muestran una aceleracion especial.");
            }
        }
        if (team == career.myTeam && summary.newYouthPlayers > 0) {
            career.addNews("La cantera suma " + to_string(summary.newYouthPlayers) +
                           " nuevo(s) prospecto(s) desde la region " + team->youthRegion + ".");
        }
    }
}

void progressScoutingAssignments(Career& career) {
    if (!career.myTeam || career.scoutingAssignments.empty()) return;

    Team& team = *career.myTeam;
    for (size_t i = 0; i < career.scoutingAssignments.size();) {
        ScoutingAssignment& assignment = career.scoutingAssignments[i];
        assignment.weeksRemaining = max(0, assignment.weeksRemaining - 1);
        assignment.knowledgeLevel = clampInt(assignment.knowledgeLevel + team.scoutingChief / 5 + max(0, team.performanceAnalyst - 50) / 6, 0, 100);

        if (assignment.weeksRemaining <= 0) {
            const ScoutingSessionResult session = runScoutingSessionService(career, assignment.region, assignment.focusPosition);
            if (session.service.ok) {
                const string lead = session.candidates.empty()
                    ? string("sin candidato destacado")
                    : session.candidates.front().playerName + " (" + session.candidates.front().clubName + ")";
                career.addInboxItem("Asignacion cerrada en " + assignment.region + " | foco " + assignment.focusPosition +
                                    " | radar " + lead + ".", "Scouting");
            } else {
                career.addInboxItem("Asignacion pausada en " + assignment.region + ": " + session.service.messages.front(), "Scouting");
            }
            career.scoutingAssignments.erase(career.scoutingAssignments.begin() + static_cast<long long>(i));
            continue;
        }

        if (assignment.weeksRemaining == 1 || assignment.knowledgeLevel >= 72) {
            career.addInboxItem("Seguimiento en curso: " + assignment.region + " | foco " + assignment.focusPosition +
                                " | conocimiento " + to_string(assignment.knowledgeLevel) + "%.", "Scouting");
        }
        ++i;
    }
}

void updateShortlistAlerts(Career& career) {
    if (!career.myTeam || career.scoutingShortlist.empty() || career.currentWeek % 4 != 0) return;

    vector<string> active;
    for (const auto& item : career.scoutingShortlist) {
        auto parts = splitByDelimiter(item, '|');
        if (parts.size() < 2) continue;
        Team* seller = career.findTeamByName(parts[0]);
        if (!seller) continue;
        int index = team_mgmt::playerIndexByName(*seller, parts[1]);
        if (index < 0) continue;
        const Player& player = seller->players[static_cast<size_t>(index)];
        active.push_back(item);
        if (player.contractWeeks <= 12) {
            career.addNews("Alerta de shortlist: " + player.name + " entra en ventana de precontrato con " +
                           seller->name + ".");
        } else if (player.value <= player.releaseClause * 60 / 100) {
            career.addNews("Alerta de shortlist: " + player.name + " mantiene un costo accesible en " +
                           seller->name + ".");
        }
    }
    career.scoutingShortlist = active;
}

void emitSeasonTransitionSummary(const SeasonTransitionSummary& summary) {
    emitUiMessage("");
    emitUiMessage("--- Cierre de Temporada ---");
    for (const string& line : summary.lines) {
        emitUiMessage(line);
    }
}


}  // namespace

void checkAchievements(Career& career) {
    if (!career.myTeam) return;
    if (career.myTeam->wins >= 10 &&
        find(career.achievements.begin(), career.achievements.end(), "10 Victorias") == career.achievements.end()) {
        career.achievements.push_back("10 Victorias");
        emitUiMessage("Logro desbloqueado: 10 Victorias!");
    }
}

// === PHASE 2: SEPARATION OF CONCERNS (Internal Helpers) ===
// These functions extract logical sections of simulateCareerWeek to improve readability
// and reduce cyclomatic complexity of the main function

namespace {

// Process all matches scheduled for this week and return points delta for player team


// Update suspensions, injuries, fitness and training for all teams


void processTransfersPhase(Career& career) {
    maybeInvokeIdle();
    CareerService(career).processContractUpdates();
    maybeInvokeIdle();
    CareerService(career).processIncomingOffers();
    maybeInvokeIdle();
    transfer_market::processCpuTransfers(career);
    maybeInvokeIdle();
    transfer_market::processLoanReturns(career);
}

void applyFinancesPhase(Career& career, const unordered_map<TeamId, int>& pointsBefore) {
    maybeInvokeIdle();
    CareerService(career).processWeeklyFinances(pointsBefore);
    maybeInvokeIdle();
    career.leagueTable.sortTable();
    maybeInvokeIdle();
}

// Update manager-specific game state (reputation, objectives, etc.)
void updateManagerGameState(Career& career, int myTeamPointsDelta) {
    maybeInvokeIdle();
    if (career.myTeam) {
        if (career.effectiveBoardMonthlyObjectiveType() == BoardObjectiveType::Points) {
            career.boardMonthlyProgress += myTeamPointsDelta;
        }
        updateSquadDynamics(career, myTeamPointsDelta);
        maybeInvokeIdle();
        WorldPulseSummary worldPulse = world_state_service::processWeeklyWorldState(career);
        for (size_t i = 0; i < worldPulse.headlines.size() && i < 2; ++i) {
            emitUiMessage("[Mundo] " + worldPulse.headlines[i]);
        }
    }

    runMonthlyDevelopment(career);
    maybeInvokeIdle();
    progressScoutingAssignments(career);
    maybeInvokeIdle();
    updateShortlistAlerts(career);
    maybeInvokeIdle();
    career.updateDynamicObjectiveStatus();
    maybeInvokeIdle();
    career.updateBoardConfidence();
    maybeInvokeIdle();
    CareerService(career).updateWeeklyManagerReputation();
}

// Generate game narrative, events and communications for the week
void generateWeeklyNarrative(Career& career, int myTeamPointsDelta) {
    if (career.myTeam) {
        if (myTeamPointsDelta == 3) {
            career.addNews(career.myTeam->name + " gana en la fecha " + to_string(career.currentWeek) + ".");
        } else if (myTeamPointsDelta == 1) {
            career.addNews(career.myTeam->name + " empata en la fecha " + to_string(career.currentWeek) + ".");
        } else {
            career.addNews(career.myTeam->name + " pierde en la fecha " + to_string(career.currentWeek) + ".");
        }
        if (career.boardWarningWeeks >= 4) {
            career.addNews("La directiva aumenta la presion sobre " + career.myTeam->name + ".");
        }
        CareerService(career).generateWeeklyManagerCareerEvents();
        CareerService(career).generateWeeklyNarratives(myTeamPointsDelta);
    }
}

struct WeekSimulationSnapshots {
    unordered_map<TeamId, int> pointsBefore;
};

WeekSimulationSnapshots captureWeekSnapshots(Career& career) {
    WeekSimulationSnapshots snapshots;
    const int activeTeamCount = career.getActiveTeamCount();
    snapshots.pointsBefore.reserve(static_cast<size_t>(activeTeamCount));

    for (int i = 0; i < activeTeamCount; ++i) {
        const TeamId teamId = safeActiveTeamIdAt(career, i);
        const Team* team = career.getTeamById(teamId);
        if (!team) {
            continue;
        }

        snapshots.pointsBefore.emplace(teamId, team->points);
    }

    // Recuperar los puntos del lunes incluso al cargar a mitad de fecha.
    // Las sanciones previas a un encuentro ya disputado se descontaron ese día.
    for (const auto& match : career.schedule[static_cast<size_t>(career.currentWeek-1)]) {
        const auto fixture = career_week_matches::scheduledMatchRef(career, match);
        if (!fixture.valid()) continue;
        const auto* played = footballito_calendar::leagueResult(
            career, career.currentWeek, *fixture.home.team, *fixture.away.team);
        if (!played) continue;
        const int margin = played->homeGoals - played->awayGoals;
        snapshots.pointsBefore[fixture.home.id] -= margin > 0 ? 3 : margin == 0 ? 1 : 0;
        snapshots.pointsBefore[fixture.away.id] -= margin < 0 ? 3 : margin == 0 ? 1 : 0;
    }
    return snapshots;
}

vector<pair<int,int>> dueLeagueMatches(const Career& career, int weekday) {
    vector<pair<int,int>> due;
    if (career.leagueMatchesPlayedThisWeek) return due;
    const auto& round = career.schedule[static_cast<size_t>(career.currentWeek-1)];
    for (size_t i = 0; i < round.size(); ++i) {
        if (footballito_calendar::pendingWeekday(career,career.currentWeek,i) > weekday) continue;
        const auto& match = round[i];
        const Team* home = career.getActiveTeamAt(match.first);
        const Team* away = career.getActiveTeamAt(match.second);
        if (home && away && !footballito_calendar::leagueResult(career,career.currentWeek,*home,*away)) {
            due.push_back(match);
        }
    }
    return due;
}

void simulateMatchesPhase(Career& career,
                          const unordered_map<TeamId, int>& pointsBefore,
                          int& myTeamPointsDelta,
                          bool& cupWeek) {
    if (career.leagueMatchesPlayedThisWeek) {
        // Los partidos se disputaron previamente.
        // Conservar los puntos sin repetir encuentros.
        myTeamPointsDelta =
            career.leaguePointsDeltaThisWeek;
    } else {
        CareerService(career).simulateWeekMatches(
            dueLeagueMatches(career,7),
            pointsBefore,
            myTeamPointsDelta
        );

        career.leagueMatchesPlayedThisWeek = true;
        career.leaguePointsDeltaThisWeek =
            myTeamPointsDelta;
    }
    maybeInvokeIdle();

    for (const auto& division : career.divisions) {
        CareerService(career).simulateBackgroundDivisionWeek(division.id);
        maybeInvokeIdle();
    }

    if (season_cup::today(career)) {
        season_cup::completeDraw(career);
        CareerService(career).simulateSeasonCupRound();
        maybeInvokeIdle();
    }
    const auto& l=career.cups.league;
    cupWeek = career.cups.playedWeek==career.currentWeek || (l.played && l.weeks[l.played-1]==career.currentWeek);
}

void updateFitnessPhase(Career& career, bool cupWeek) {
    CareerService(career).updatePlayerPhysicalState(cupWeek);
    maybeInvokeIdle();
}

void updateGameplaySystemsPhase(Career& career, const vector<pair<int, int>>& matches, int myTeamPointsDelta) {
    if (!career.myTeam) return;

    StressEvent stressEvent;
    if (myTeamPointsDelta >= 3) {
        stressEvent.type = "win";
        stressEvent.stressImpact = -10;
        stressEvent.description = "Victoria conseguida";
    } else if (myTeamPointsDelta == 1) {
        stressEvent.type = "draw";
        stressEvent.stressImpact = -3;
        stressEvent.description = "Empate";
    } else {
        stressEvent.type = "loss";
        stressEvent.stressImpact = +15;
        stressEvent.description = "Derrota sufrida";
    }
    updateManagerStress(career.managerStress, stressEvent);

    const bool hadWin = myTeamPointsDelta >= 3;
    const bool isKeyWeek = career.currentWeek % 4 == 0;
    updateCliqueDynamics(career.dressingRoomDynamics, hadWin, isKeyWeek);

    career.debtStatus = calculateDebtStatus(
        career.myTeam->budget,
        career.myTeam->debt,
        max(1LL, career.myTeam->sponsorWeekly + static_cast<long long>(career.myTeam->fanBase) * 2500LL));
    applyFinancialSanctions(career.debtStatus);

    const TeamId managedTeamId = career.getTeamIdFor(career.myTeam);
    for (const auto& match : matches) {
        const career_week_matches::ScheduledMatchRef fixture = career_week_matches::scheduledMatchRef(career, match);
        Team* home = fixture.home.team;
        Team* away = fixture.away.team;
        if (!fixture.valid()) continue;

        if (fixture.home.id == managedTeamId) {
            RivalryRecord* rivalryRec = getRivalryRecord(career.rivalryDynamics, home->name, away->name);
            if (rivalryRec) rivalryRec->lastMeetingWeek = career.currentWeek;
            const int intensity = getRivalryIntensity(career.rivalryDynamics, home->name, away->name);
            if (intensity > 70) {
                career.managerStress.pressureIntensity = min(100, career.managerStress.pressureIntensity + 3);
            }
        } else if (fixture.away.id == managedTeamId) {
            RivalryRecord* rivalryRec = getRivalryRecord(career.rivalryDynamics, away->name, home->name);
            if (rivalryRec) rivalryRec->lastMeetingWeek = career.currentWeek;
        }
    }
}

void generateNewsPhase(Career& career, const vector<pair<int, int>>& matches, int myTeamPointsDelta) {
    updateManagerGameState(career, myTeamPointsDelta);
    maybeInvokeIdle();

    updateGameplaySystemsPhase(career, matches, myTeamPointsDelta);

    if (career.myTeam) ensureTeamIdentity(*career.myTeam);
    CareerService(career).dispatchWeeklyStaffBriefing();
    maybeInvokeIdle();
    weeklyDashboard(career);
    maybeInvokeIdle();
    applyClubEvent(career);
    maybeInvokeIdle();

    generateWeeklyNarrative(career, myTeamPointsDelta);
    maybeInvokeIdle();
}

void advanceCalendarPhase(Career& career) {
    CareerService(career).handleWeeklyManagerStatus();
    career.currentWeek++;

    // La nueva jornada todavia no tiene
    // partidos disputados.
    career.leagueMatchesPlayedThisWeek = false;
    career.leaguePointsDeltaThisWeek = 0;

    checkAchievements(career);
    career.syncActiveHumanManager();

    int milestoneWeek = -999;
    if (career_events::checkCareerMilestone(career, milestoneWeek)) {
        string description = career_events::GetMilestoneDescription(milestoneWeek, career);
        career_events::EventNotificationSystem::recordEvent(
            career_events::EventType::CareerMilestone,
            "Hito alcanzado",
            description);
        emitUiMessage("[Hito] " + description);
    }

    if (career.currentWeek > static_cast<int>(career.schedule.size())) {
        emitSeasonTransitionSummary(endSeason(career));
    }
}

}  // anonymous namespace
// === END SEPARATION OF CONCERNS ===

void simulateScheduledMatches(Career& career) {
    const int weekday = footballito_calendar::dayOfWeek(career.currentDate);
    if (weekday < 1 || weekday > 7 || career.currentWeek < 1 ||
        career.currentWeek > static_cast<int>(career.schedule.size())) return;
    domestic::playToday(career);
    if (footballito_calendar::isPreseason(career)) {
        const int number = footballito_calendar::friendlyNumber(career);
        if (!number) return;
        vector<pair<int, int>> pending;
        for (const auto& match : footballito_calendar::friendlyRound(career, number)) {
            const auto* home = career.getActiveTeamAt(match.first);
            const auto* away = career.getActiveTeamAt(match.second);
            if (home && away && !footballito_calendar::friendlyResult(career, number, *home, *away)) {
                pending.push_back(match);
            }
        }
        int ignored = 0;
        if (!pending.empty()) CareerService(career).simulateWeekMatches(pending, {}, ignored);
        return;
    }
    if (season_cup::today(career)) {
        season_cup::completeDraw(career);
        CareerService(career).simulateSeasonCupRound();
    }
    // Registrar el estado previo al primer encuentro de cualquier división.
    player_dev::recordWeek(career);
    const auto due = dueLeagueMatches(career, weekday);
    if (!due.empty()) {
        const auto before = captureWeekSnapshots(career);
        int pointsDelta = 0;
        CareerService(career).simulateWeekMatches(due, before.pointsBefore, pointsDelta);
        career.leagueTable.sortTable();
        if (dueLeagueMatches(career, 7).empty()) {
            career.leagueMatchesPlayedThisWeek = true;
            career.leaguePointsDeltaThisWeek = pointsDelta;
        }
    }
    for (const auto& division : career.divisions) {
        CareerService(career).simulateBackgroundDivisionWeek(division.id, weekday, false);
    }
}

// El cierre semanal completa los encuentros pendientes antes de procesar
// preparación física, traspasos, finanzas, noticias y cambio de semana.
void simulateCareerWeek(Career& career) {
    if (career.getActiveTeamCount() == 0 || career.schedule.empty()) {
        emitUiMessage("No hay calendario disponible.");
        return;
    }
    if (career.currentWeek < 1) {
        emitUiMessage("Semana inválida detectada; reiniciando a semana 1.");
        career.currentWeek = 1;
    }
    if (career.currentWeek > static_cast<int>(career.schedule.size())) {
        emitSeasonTransitionSummary(endSeason(career));
        return;
    }

    if (footballito_calendar::isPreseason(career)) {
        // La consola también puede avanzar una semana o los últimos días de preparación.
        while (footballito_calendar::isPreseason(career)) {
            simulateScheduledMatches(career);
            const bool closing = footballito_calendar::dayOfWeek(career.currentDate) == 7;
            if (closing) {
                CareerService(career).updatePlayerPhysicalState(false);
                processTransfersPhase(career);
                progressScoutingAssignments(career);
                applyFinancesPhase(career, captureWeekSnapshots(career).pointsBefore);
                if (career.myTeam) {
                    career.addNews("[Pretemporada] Entrenamiento semanal completado. Plan " +
                                   career.myTeam->trainingFocus + ". Revisa la forma del plantel en Tácticas.");
                }
                emitUiMessage("Pretemporada: entrenamiento, contratos, mercado y finanzas actualizados.");
            }
            if (!footballito_calendar::advanceDay(career)) return;
            if (closing) break;
        }
        return;
    }

    emitUiMessage("");
    emitUiMessage("Simulando semana " + to_string(career.currentWeek) + "...");
    career.leagueTable.sortTable();

    // La consola puede pedir toda la semana desde cualquier día. En la
    // interfaz diaria ya estamos a domingo y solo falta el cierre.
    career.currentDay = footballito_calendar::dayOfWeek(career.currentDate);
    while (career.currentDay > 0 && career.currentDay < 7) {
        simulateScheduledMatches(career);
        if (!footballito_calendar::advanceDay(career)) return;
    }

    player_dev::recordWeek(career);
    WeekSimulationSnapshots snapshots = captureWeekSnapshots(career);
    const auto& matches = career.schedule[static_cast<size_t>(career.currentWeek - 1)];
    int myTeamPointsDelta = 0;
    bool cupWeek = false;

    simulateMatchesPhase(career, snapshots.pointsBefore, myTeamPointsDelta, cupWeek);
    // Una jornada completa de descanso conserva el descuento semanal de la liga.
    // Los pases directos de copa no cuentan como partidos disputados.
    if (matches.empty() && !cupWeek) {
        for (int i=0; i<career.getActiveTeamCount(); ++i) {
            if (auto* team=career.getActiveTeamAt(i))
                for (auto& player:team->players)
                    if (player.matchesSuspended>0) --player.matchesSuspended;
        }
    }
    updateFitnessPhase(career, cupWeek);
    processTransfersPhase(career);
    applyFinancesPhase(career, snapshots.pointsBefore);
    generateNewsPhase(career, matches, myTeamPointsDelta);
    const int season=career.currentSeason;
    advanceCalendarPhase(career);
    if (season==career.currentSeason || !footballito_calendar::isPreseason(career))
        footballito_calendar::advanceDay(career);
}
