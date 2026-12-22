#include "career/career_service.h"
#include "week_match_helpers.h"
#include "ai/team_ai.h"
#include "career/career_reports.h"
#include "career/career_runtime.h"
#include "engine/formations.h"
#include "career/match_analysis_store.h"
#include "career/preseason.h"
#include "career/league_fixture_dates.h"
#include "simulation/match_day.h"
#include "engine/rivalry_system.h"
#include "simulation.h"
#include "simulation/match_center.h"
#include "utils.h"

#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <optional>
#include <sstream>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace std;

namespace {

// Conservar el esfuerzo y la forma de los amistosos sin añadir apariciones,
// goles ni tarjetas a la competición oficial.
void recordFriendlyWorkload(Career& career, Team& team, const Team& played) {
    string youth;
    for (size_t i = 0; i < min(team.players.size(), played.players.size()); ++i) {
        auto& player = team.players[i];
        const auto& after = played.players[i];
        if (player.name != after.name || after.matchesPlayed <= player.matchesPlayed) continue;
        player.fitness = after.fitness;
        player.fatigueLoad = after.fatigueLoad;
        player.currentForm = after.currentForm;
        if (&team == career.myTeam && player.age <= 23) {
            if (!youth.empty()) youth += ", ";
            youth += player.name + " (" + player.position + ", forma " + to_string(player.currentForm) + ")";
        }
    }
    if (!youth.empty()) career.addNews("[Cantera] Juveniles que jugaron el amistoso: " + youth + ".");
}

void maybeInvokeIdle() {
    if (IdleCallback callback = idleCallback()) {
        callback();
    }
}
int teamRank(const LeagueTable& table, const Team* team) {
    for (size_t i = 0; i < table.teams.size(); ++i) {
        if (table.teams[i] == team) return static_cast<int>(i) + 1;
    }
    return -1;
}

bool isKeyMatch(const LeagueTable& table, const Team* home, const Team* away) {
    int homeRank = teamRank(table, home);
    int awayRank = teamRank(table, away);
    if (homeRank <= 0 || awayRank <= 0) return false;
    if (homeRank <= 3 || awayRank <= 3) return true;
    return abs(homeRank - awayRank) <= 2;
}

string xgLabel(double value) {
    ostringstream out;
    out.setf(ios::fixed);
    out.precision(1);
    out << max(0.0, value);
    return out.str();
}

}  // namespace

MatchResult career_week_matches::playInteractive(Career& career, Team* home, Team* away, bool userControlsHome,
                                                bool key, bool neutral, const shared_ptr<match_day::Round>& liveRound) {
    Team& controlledTeam =
        userControlsHome ? *home : *away;

    match_engine::InteractiveMatchState lastInteractiveState;

    MatchResult result = simulateInteractiveMatch(
        &career,
        *home,
        *away,
        userControlsHome,
        [&](const match_engine::InteractiveMatchState& state) {
            lastInteractiveState = state;
            lastInteractiveState.round = liveRound;

            LiveMatchStateCallback stateCallback =
                liveMatchStateCallback();

            if (stateCallback) {
                stateCallback(
                    home->name,
                    away->name,
                    lastInteractiveState);
            }

            if (LiveMatchDecisionCallback decisionCallback =
                    liveMatchDecisionCallback()) {

                match_engine::ManagerDecision decision =
                    decisionCallback(lastInteractiveState);

                if (formations::findScheme(decision.formation))
                    lastInteractiveState.currentFormation = decision.formation;

                if ((decision.changeTactics ||
                     decision.type ==
                         match_engine::ManagerDecisionType::ChangeTactics) &&
                    !decision.tactics.empty()) {

                    lastInteractiveState.currentTactics =
                        decision.tactics;
                }

                if ((decision.changeInstruction ||
                     decision.type ==
                         match_engine::ManagerDecisionType::ChangeInstruction) &&
                    !decision.instruction.empty()) {

                    lastInteractiveState.currentInstruction =
                        decision.instruction;
                }

                if (decision.type == match_engine::ManagerDecisionType::Substitute) {
                    // Mantener el último corte sincronizado también si se cambia en el descuento.
                    const auto apply = [&](int out,int in) {
                        auto& xi = lastInteractiveState.activeXi;
                        auto& bench = lastInteractiveState.availableBench;
                        if (lastInteractiveState.substitutionsUsed >= 5 ||
                            !match_orders::contains(state.activeXi,out)) return;
                        auto from = find(xi.begin(),xi.end(),out);
                        auto to = find(bench.begin(),bench.end(),in);
                        if (from == xi.end() || to == bench.end()) return;
                        *from = in;
                        bench.erase(to);
                        ++lastInteractiveState.substitutionsUsed;
                    };
                    apply(decision.playerOutIndex,decision.playerInIndex);
                    for (size_t i=0; i<decision.additionalChanges.size() && i<2; ++i) {
                        const auto& pair = decision.additionalChanges[i];
                        apply(pair.first,pair.second);
                    }
                }

                return decision;
            }

            if (stateCallback) {
                return match_engine::ManagerDecision{};
            }

            return match_center::askManagerDecision(
                controlledTeam,
                state);
        },
        key,
        neutral);

    if (LiveMatchStateCallback callback =
            liveMatchStateCallback()) {
        match_engine::InteractiveMatchState finalState =
            lastInteractiveState;
        finalState.minute = 90;
        finalState.addedMinute = finalState.addedTotal;
        finalState.stoppage = true;
        finalState.userIsHome = userControlsHome;
        finalState.homeGoals = result.homeGoals;
        finalState.awayGoals = result.awayGoals;
        finalState.homeShots = result.homeShots;
        finalState.awayShots = result.awayShots;
        finalState.homePossession = result.homePossession;
        finalState.awayPossession = result.awayPossession;
        finalState.timelineEventsDetailed =
            result.timeline.events;
        finalState.energy = result.timeline.energy;

        callback(
            home->name,
            away->name,
            finalState);
    } else {
        match_center::showInteractiveFinalSummary(
            *home,
            *away,
            result);
    }
    return result;
}

void CareerService::simulateWeekMatches(const vector<pair<int, int>>& matches,
    const unordered_map<TeamId, int>& pointsBefore,
    int& outMyTeamPointsDelta) {
    Career& career = career_;
    LeagueTable northTable;
    LeagueTable southTable;
    bool useGroups = career.usesGroupFormat();
    if (useGroups) {
        northTable = buildCompetitionGroupTable(career, true);
        southTable = buildCompetitionGroupTable(career, false);
    }

    const TeamId managedTeamId = career.getTeamIdFor(career.myTeam);
    const bool friendly = footballito_calendar::friendlyNumber(career) != 0;
    auto ordered = matches;
    std::shared_ptr<match_day::Round> liveRound;
    const auto dayOf = [&](const pair<int,int>& fixture) {
        if (friendly || career.currentWeek < 1 || career.currentWeek > static_cast<int>(career.schedule.size())) return 0;
        const auto& round = career.schedule[career.currentWeek-1];
        const auto i = find(round.begin(),round.end(),fixture);
        return footballito_calendar::pendingWeekday(career,career.currentWeek,i-round.begin());
    };
    // Resolver los simultáneos antes de reproducir el encuentro del usuario.
    // El visor recibe minutos de gol, nunca una segunda simulación.
    if (weekSimulationPresentation() == WeekSimulationPresentation::MatchCenter && liveMatchStateCallback()) {
        const auto mine = find_if(ordered.begin(),ordered.end(),[&](const auto& m) {
            return career.getActiveTeamAt(m.first)==career.myTeam || career.getActiveTeamAt(m.second)==career.myTeam;
        });
        if (mine != ordered.end() && career.myTeam) {
            const auto own = *mine;
            const auto ref = career_week_matches::scheduledMatchRef(career,own);
            if (ref.valid()) {
                liveRound = make_shared<match_day::Round>();
                liveRound->weekday = dayOf(own);
                liveRound->division = career.activeDivision;
                liveRound->home = ref.home.team->name;
                liveRound->away = ref.away.team->name;
                liveRound->season = career.currentSeason;
                liveRound->week = friendly ? -footballito_calendar::friendlyNumber(career) : career.currentWeek;
                liveRound->kickoff = footballito_calendar::kickoff(liveRound->season,liveRound->week,liveRound->home);
                stable_sort(ordered.begin(),ordered.end(),[&](auto a, auto b) {
                    return make_pair(dayOf(a),a==own) < make_pair(dayOf(b),b==own);
                });
            }
        }
    }
    for (const auto& match : ordered) {
        maybeInvokeIdle();
        const career_week_matches::ScheduledMatchRef fixture = career_week_matches::scheduledMatchRef(career, match);
        Team* home = fixture.home.team;
        Team* away = fixture.away.team;
        if (!fixture.valid()) {
            emitUiMessage("[Calendario] Partido omitido por indice de equipo invalido.");
            continue;
        }
        const bool userControlledMatch =
            fixture.home.id == managedTeamId || fixture.away.id == managedTeamId;

        const WeekSimulationPresentation presentation =
            weekSimulationPresentation();

        const bool verbose =
            userControlledMatch &&
            presentation == WeekSimulationPresentation::Detailed;

        const bool useMatchCenter =
            userControlledMatch &&
            presentation == WeekSimulationPresentation::MatchCenter;

        const bool sameDay = liveRound && dayOf(match) == liveRound->weekday;
        if (sameDay && !friendly && liveRound->before.empty()) {
            const int group = useGroups ? competitionGroupForTeam(career,career.myTeam) : -1;
            for (const auto* club : career.getDivisionTeams(career.activeDivision)) {
                if (!useGroups || competitionGroupForTeam(career,club)==group)
                    liveRound->addClub(*club);
            }
            for (const auto& division : career.divisions)
                simulateBackgroundDivisionWeek(division.id,liveRound->weekday,false,liveRound.get());
        }
        optional<Team> homePractice, awayPractice;
        Team* controlled = career.myTeam;
        if (friendly) {
            home = &homePractice.emplace(*home);
            away = &awayPractice.emplace(*away);
            controlled = fixture.home.id == managedTeamId ? home :
                         fixture.away.id == managedTeamId ? away : nullptr;
        }
        if (!career.isHumanControlledTeam(*home)) team_ai::adjustCpuTactics(*home, *away, controlled);
        if (!career.isHumanControlledTeam(*away)) team_ai::adjustCpuTactics(*away, *home, controlled);

        bool key = false;
        if (!friendly && useGroups) {
            int homeGroup = competitionGroupForTeam(career, home);
            int awayGroup = competitionGroupForTeam(career, away);
            if (homeGroup == awayGroup && homeGroup == 0) {
                key = isKeyMatch(northTable, home, away);
            } else if (homeGroup == awayGroup && homeGroup == 1) {
                key = isKeyMatch(southTable, home, away);
            } else {
                key = isKeyMatch(career.leagueTable, home, away);
            }
        } else if (!friendly) {
            key = isKeyMatch(career.leagueTable, home, away);
        }
        if (verbose && key) emitUiMessage("[Aviso] Partido clave de la semana.");

        const auto hour=footballito_calendar::kickoff(career.currentSeason,career.currentWeek,home->name);
        footballito_calendar::MatchRotation homeRotation(career,*home,hour);
        footballito_calendar::MatchRotation awayRotation(career,*away,hour);
        const auto homeBans = career_week_matches::matchSuspensions(*home);
        const auto awayBans = career_week_matches::matchSuspensions(*away);
        MatchResult result;

        if (useMatchCenter) {
            result = career_week_matches::playInteractive(career, home, away, fixture.home.id == managedTeamId,
                                                          key, false, liveRound);
        } else {
            result = playMatch(&career, *home, *away, verbose, key);
        }

        if (sameDay && !userControlledMatch) liveRound->record(*home,*away,result);
        if (friendly) {
            recordFriendlyWorkload(career, *fixture.home.team, *home);
            recordFriendlyWorkload(career, *fixture.away.team, *away);
            career_match_analysis::storeMatchAnalysis(career, *fixture.home.team, *fixture.away.team, result, false);
            if (userControlledMatch) {
                career.addNews("[Amistoso] " + home->name + " " + to_string(result.homeGoals) +
                               " - " + to_string(result.awayGoals) + " " + away->name);
            }
            continue;
        }
        career_week_matches::serveMatchSuspensions(*home, homeBans);
        career_week_matches::serveMatchSuspensions(*away, awayBans);
        career_match_analysis::storeMatchAnalysis(career, *home, *away, result, false);
        career_week_matches::updateRivalMemoryForUserMatch(career, *home, *away, result);
        if (userControlledMatch) {
            const bool managedHome = fixture.home.id == managedTeamId;
            const std::string managedClub = managedHome ? home->name : away->name;
            const std::string opponent = managedHome ? away->name : home->name;
            const int managedGoals = managedHome ? result.homeGoals : result.awayGoals;
            const int opponentGoals = managedHome ? result.awayGoals : result.homeGoals;
            std::string matchNews = "[Liga] " + managedClub + " " +
                                    std::to_string(managedGoals) + "-" +
                                    std::to_string(opponentGoals) + " " + opponent;
            if (!result.verdict.empty()) {
                matchNews += " · " + result.verdict;
            }
            if (!result.report.playerOfTheMatch.empty()) {
                matchNews += " · Figura: " + result.report.playerOfTheMatch;
            }
            if (!result.weather.empty() && result.weather != "No disputado") {
                matchNews += " · Clima: " + result.weather;
            }
            const double managedXg = managedHome ? result.stats.homeExpectedGoals : result.stats.awayExpectedGoals;
            const double opponentXg = managedHome ? result.stats.awayExpectedGoals : result.stats.homeExpectedGoals;
            const int managedOnTarget = managedHome ? result.stats.homeShotsOnTarget : result.stats.awayShotsOnTarget;
            const int opponentOnTarget = managedHome ? result.stats.awayShotsOnTarget : result.stats.homeShotsOnTarget;
            matchNews += " · xG " + xgLabel(managedXg) + "-" + xgLabel(opponentXg) +
                         " · Arco " + std::to_string(managedOnTarget) + "-" + std::to_string(opponentOnTarget);
            career.addNews(matchNews);

            if (RivalryRecord* rivalryRec = getRivalryRecord(career.rivalryDynamics, home->name, away->name)) {
                updateRivalryRecord(*rivalryRec, result.homeGoals, result.awayGoals);
                rivalryRec->lastMeetingWeek = career.currentWeek;
                if (rivalryRec->intensity >= 70) {
                    career.managerStress.pressureIntensity =
                        min(100, career.managerStress.pressureIntensity + 3);
                }
            }
        }
    }

    // Calculate points delta for player team
    if (managedTeamId != kInvalidTeamId) {
        Team* managedTeam = career.getTeamById(managedTeamId);
        const auto pointsIt = pointsBefore.find(managedTeamId);
        if (managedTeam && pointsIt != pointsBefore.end()) {
            outMyTeamPointsDelta = managedTeam->points - pointsIt->second;
        }
    }
}
