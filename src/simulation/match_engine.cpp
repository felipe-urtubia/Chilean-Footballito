#include "simulation/match_engine.h"
#include "career/club_management.h"
#include "simulation/match_live.h"

#include "career/career_runtime.h"
#include "ai/ai_match_manager.h"
#include "engine/rival_ai.h"
#include "engine/formations.h"
#include "engine/rivalry_system.h"
#include "simulation/fatigue_engine.h"
#include "simulation/match_context.h"
#include "simulation/match_event_generator.h"
#include "simulation/match_field_zone.h"
#include "simulation/match_phase.h"
#include "simulation/match_report.h"
#include "simulation/match_resolution.h"
#include "simulation/match_stats.h"
#include "simulation/tactics_engine.h"
#include "utils/utils.h"
#include "simulation/match_momentum.h"
#include "simulation/match_management.h"

#include <algorithm>
#include <cmath>
#include <sstream>

using namespace std;

namespace {

struct TeamRuntimeState {
    Team team;
    vector<int> xi;
    vector<int> bench;
    vector<int> participants;
    vector<string> cautionedPlayers;
    vector<string> sentOffPlayers;
    vector<string> injuredPlayers;
    vector<GoalContribution> goals;
};

vector<int> matchEnergy(const Team& team) {
    vector<int> values;
    values.reserve(team.players.size());
    for (const auto& player : team.players) {
        const int capacity = max(1, player.stamina);
        values.push_back(clampInt((100 * player.fitness + capacity / 2) / capacity, 0, 100));
    }
    return values;
}

MatchStartingLineup matchLineup(const Team& team, const vector<int>& starters) {
    MatchStartingLineup lineup{team.formation, starters, {}};
    lineup.playerNames.reserve(team.players.size());
    lineup.shirtNumbers.reserve(team.players.size());
    for (const auto& player : team.players) {
        lineup.playerNames.push_back(player.name);
        lineup.shirtNumbers.push_back(player.shirtNumber);
    }
    return lineup;
}

const vector<pair<int, int>> kPhases = {{1, 15}, {16, 30}, {31, 45}, {46, 60}, {61, 75}, {76, 90}};

string formatDouble2(double value) {
    ostringstream out;
    out.setf(ios::fixed);
    out.precision(2);
    out << value;
    return out.str();
}

int momentumScoreForTeam(
    const MatchMomentum& momentum,
    bool homeTeam) {

    const double momentumDifference =
        homeTeam
            ? momentum.homeMomentum - momentum.awayMomentum
            : momentum.awayMomentum - momentum.homeMomentum;

    const double confidenceDifference =
        homeTeam
            ? momentum.homeConfidence - momentum.awayConfidence
            : momentum.awayConfidence - momentum.homeConfidence;

    const double pressureDifference =
        homeTeam
            ? momentum.homePressure - momentum.awayPressure
            : momentum.awayPressure - momentum.homePressure;

    const double combined =
        momentumDifference * 55.0 +
        confidenceDifference * 25.0 +
        pressureDifference * 20.0;

    return clampInt(
        static_cast<int>(std::round(combined)),
        -100,
        100);
}

void buildHeatMaps(
    const MatchTimeline& timeline,
    const Team& home,
    const Team& away,
    array<int, 9>& homeHeatMap,
    array<int, 9>& awayHeatMap) {

    for (const MatchEvent& event : timeline.events) {
        if (event.type != MatchEventType::PossessionPhase &&
            event.type != MatchEventType::Progression &&
            event.type != MatchEventType::AttackBuildUp &&
            event.type != MatchEventType::Counterattack) {
            continue;
        }

        if (event.zone == MatchFieldZone::Unknown) {
            continue;
        }

        const int zoneIndex = static_cast<int>(event.zone) - 1;
        if (zoneIndex < 0 || zoneIndex >= 9) {
            continue;
        }

        if (event.teamName == home.name) {
            homeHeatMap[zoneIndex]++;
        } else if (event.teamName == away.name) {
            awayHeatMap[zoneIndex]++;
        }
    }
}

vector<player_rating_system::PlayerLiveRating> buildPlayerStats(
    const MatchTimeline& timeline) {

    player_rating_system::LiveRatings ratings;

    for (const MatchEvent& event : timeline.events) {
        ratings.applyEvent(event);
    }

    return ratings.topPlayers(100);
}

vector<string> buildInteractiveTimeline(
    const MatchTimeline& timeline,
    int visibleMinute) {

    vector<const MatchEvent*> displayEvents;

    for (const MatchEvent& event : timeline.events) {
        if (event.minute > visibleMinute) {
            continue;
        }
        const bool displayEvent =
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

        if (displayEvent) {
            displayEvents.push_back(&event);
        }
    }

    stable_sort(
        displayEvents.begin(),
        displayEvents.end(),
        [](const MatchEvent* left, const MatchEvent* right) {
            return left->minute < right->minute;
        });

    vector<string> timelineLines;
    timelineLines.reserve(displayEvents.size());

    for (const MatchEvent* event : displayEvents) {
        timelineLines.push_back(
            matchClock(event->minute,event->addedMinute) + " " +
            event->teamName + ": " +
            event->description);
    }

    return timelineLines;
}

}  // namespace

namespace match_engine {

MatchSimulationData simulateCore(
    const Team& home,
    const Team& away,
    bool keyMatch,
    bool neutralVenue,
    bool interactive,
    bool userControlsHome,
    const ManagerDecisionCallback* decisionCallback, const Career* managers = nullptr) {
    MatchSimulationData data;
    MatchSetup setup = match_context::buildMatchSetup(home, away, keyMatch, neutralVenue);

    TeamRuntimeState homeState{
        home,
        setup.home.xi,
        home.getBenchIndices(7),
        setup.home.xi,
        {},
        {},
        {},
        {}
    };

    TeamRuntimeState awayState{
        away,
        setup.away.xi,
        away.getBenchIndices(7),
        setup.away.xi,
        {},
        {},
        {},
        {}
    };
    MatchStats stats;
    MatchTimeline timeline;
    timeline.events.reserve(96);
    // FOOTBALLITO_LATE_PHASES_1454Q13A
    // Opt-in exclusivamente con GUI de Match Center; sin cambiar simulaciones automaticas.
    const bool progressiveMatchCenter =
        interactive && decisionCallback && *decisionCallback &&
        weekSimulationPresentation() == WeekSimulationPresentation::MatchCenter &&
        liveMatchStateCallback() != nullptr;
    // En el calendario nacional se reparte el riesgo entre los seis tramos del partido.
    // Las carreras con copa local conservan sus probabilidades originales por tramo.
    const int injuryChecks=managers && managers->cups.national ? static_cast<int>(kPhases.size()) : 1;
    vector<pair<int,int>> matchPhases;
    if (progressiveMatchCenter) {
        for (int minute=1; minute<=90; ++minute) matchPhases.emplace_back(minute,minute);
    } else matchPhases = kPhases;
    int added = 0, allowance = 0, halfTimeLead = 0;
    TeamTalk talk = TeamTalk::None;
    timeline.phases.reserve(matchPhases.size());
    if (interactive) {
        timeline.energy.reserve(kPhases.size()+1);
        timeline.energy.push_back({0,matchEnergy(home),matchEnergy(away)});
    }
    homeState.participants.reserve(16);
    awayState.participants.reserve(16);
    homeState.goals.reserve(6);
    awayState.goals.reserve(6);
    int homePossAccumulator = 0;
    MatchMomentum momentum;
    momentum.reset();
    size_t interactiveEventCursor = 0;
    vector<match_orders::Order> orders;
    const bool cpuHome = !(interactive && userControlsHome) && !(managers && managers->isHumanControlledTeam(home));
    const bool cpuAway = !(interactive && !userControlsHome) && !(managers && managers->isHumanControlledTeam(away));

    for (size_t phaseIndex = 0; phaseIndex < matchPhases.size(); ++phaseIndex) {
        const int minuteStart = matchPhases[phaseIndex].first;
        const int minuteEnd = matchPhases[phaseIndex].second;
        const size_t basePhaseIndex = (minuteEnd-1)/15;
        added = phaseIndex && matchPhases[phaseIndex-1].second == minuteEnd ? added+1 : 0;
        if (!added) allowance = 0;
        const size_t firstEvent = timeline.events.size();
        const bool phaseEnd = !added && minuteEnd % 15 == 0;
        const bool managementTick = phaseEnd || (!added && (minuteEnd==80 || minuteEnd==85 || minuteEnd==88));
        if (phaseEnd) momentum.decay();
        if (progressiveMatchCenter && minuteStart > 1 && minuteStart % 15 == 1 &&
            (minuteStart == 46 || rand01() < .25))
            match_live::changeWeather(setup.context,randInt(0,99));

        MatchPhaseReport phase;
        phase.minuteStart = minuteStart;
        phase.minuteEnd = minuteEnd;

        const int homeMomentumScore =
            momentumScoreForTeam(momentum, true);

        const int awayMomentumScore =
            momentumScoreForTeam(momentum, false);

        const bool humanControlsHome =
            interactive && userControlsHome;
        const bool humanControlsAway =
            interactive && !userControlsHome;

        const bool homeTacticalChange =
            humanControlsHome || !managementTick
                ? false
                : ai_match_manager::applyInMatchManagement(
                      homeState.team,
                      awayState.team,
                      homeState.xi,
                      homeState.participants,
                      homeState.cautionedPlayers,
                      minuteEnd,
                      stats.homeGoals,
                      stats.awayGoals,
                      static_cast<int>(awayState.xi.size()),
                      homeMomentumScore,
                      timeline,
                      &homeState.bench,
                       humanControlsAway);

        const bool awayTacticalChange =
            humanControlsAway || !managementTick
                ? false
                : ai_match_manager::applyInMatchManagement(
                      awayState.team,
                      homeState.team,
                      awayState.xi,
                      awayState.participants,
                      awayState.cautionedPlayers,
                      minuteEnd,
                      stats.awayGoals,
                      stats.homeGoals,
                      static_cast<int>(homeState.xi.size()),
                      awayMomentumScore,
                      timeline,
                      &awayState.bench,
                       humanControlsHome);

        TeamMatchSnapshot homeSnapshot = match_context::rebuildSnapshot(homeState.team, awayState.team, homeState.xi, keyMatch);
        TeamMatchSnapshot awaySnapshot = match_context::rebuildSnapshot(awayState.team, homeState.team, awayState.xi, keyMatch);
        if (managers && managers->myTeam) {
            const int tactics=club_management::coach(*managers).skills[0];
            if (managers->myTeam->name==home.name) homeSnapshot.chanceCreation+=tactics;
            if (managers->myTeam->name==away.name) awaySnapshot.chanceCreation+=tactics;
        }
        if (userControlsHome)
            match_management::applyOrders(orders,home,away,homeSnapshot,awaySnapshot);
        else
            match_management::applyOrders(orders,away,home,awaySnapshot,homeSnapshot);
        if (progressiveMatchCenter) {
            match_live::conditions(setup.context,homeSnapshot);
            match_live::conditions(setup.context,awaySnapshot);
            if (minuteStart > 45)
                match_live::applyTalk(talk,halfTimeLead,userControlsHome ? homeSnapshot : awaySnapshot);
        }
        MatchPhaseEvaluation phaseEval = match_phase::evaluatePhase(setup,
                                                                          homeState.team,
                                                                          awayState.team,
                                                                          homeSnapshot,
                                                                          awaySnapshot,
                                                                          static_cast<int>(basePhaseIndex),
                                                                          minuteStart,
                                                                          minuteEnd,
                                                                          stats.homeGoals,
                                                                          stats.awayGoals,
                                                                          static_cast<int>(homeState.xi.size()),
                                                                          static_cast<int>(awayState.xi.size()));
        if (progressiveMatchCenter) {
            const double homeRoll = rand01();
            match_live::sampleMinute(phaseEval,homeRoll,rand01());
        }
        phase = phaseEval.report;
        phase.homeTacticalChange = homeTacticalChange;
        phase.awayTacticalChange = awayTacticalChange;
        timeline.phases.push_back(phase);

        if (phaseEnd) {
            MatchEvent controlEvent;
            controlEvent.minute = minuteStart;
            controlEvent.teamName = phase.dominantTeam;
            controlEvent.type = MatchEventType::PossessionPhase;
            if (phase.dominantTeam == homeState.team.name) {
                controlEvent.zone = match_field_zone::ownThird(homeState.team, static_cast<int>(basePhaseIndex));
            } else if (phase.dominantTeam == awayState.team.name) {
                controlEvent.zone = match_field_zone::ownThird(awayState.team, static_cast<int>(basePhaseIndex));
            }
            controlEvent.description = phase.dominantTeam + " domina el tramo " + to_string(minuteEnd-14) + "-" + to_string(minuteEnd);
            match_stats::pushEvent(timeline, stats, controlEvent);
        }
        homePossAccumulator += phase.homePossessionShare;

        const int homeShotsBefore = stats.homeShots;
        const int awayShotsBefore = stats.awayShots;
        const int homeGoalsBefore = stats.homeGoals;
        const int awayGoalsBefore = stats.awayGoals;
        match_event_generator::playPhaseSequences(homeState.team,
                                                  awayState.team,
                                                  homeState.xi,
                                                  awayState.xi,
                                                  homeSnapshot,
                                                  awaySnapshot,
                                                  true,
                                                  minuteStart,
                                                  minuteEnd,
                                                  phaseEval.homePossessionChains,
                                                  phaseEval.homeProgressions,
                                                  phaseEval.homeAttacks,
                                                  phaseEval.homeChanceCount,
                                                  phaseEval.homeAttack - phaseEval.awayDefense + momentum.homeBonus() * 10.0,
                                                  phase.awayDefensiveRisk,
                                                  timeline,
                                                  stats,
                                                  homeState.goals,
                                                  interactive); // FOOTBALLITO_GOAL_SCOPING_1454Q11D
        match_event_generator::playPhaseSequences(awayState.team,
                                                  homeState.team,
                                                  awayState.xi,
                                                  homeState.xi,
                                                  awaySnapshot,
                                                  homeSnapshot,
                                                  false,
                                                  minuteStart,
                                                  minuteEnd,
                                                  phaseEval.awayPossessionChains,
                                                  phaseEval.awayProgressions,
                                                  phaseEval.awayAttacks,
                                                  phaseEval.awayChanceCount,
                                                  phaseEval.awayAttack - phaseEval.homeDefense + momentum.awayBonus() * 10.0,
                                                  phase.homeDefensiveRisk,
                                                  timeline,
                                                  stats,
                                                  awayState.goals,
                                                  interactive); // FOOTBALLITO_GOAL_SCOPING_1454Q11D
        timeline.phases.back().homeShotsGenerated = stats.homeShots - homeShotsBefore;
        timeline.phases.back().awayShotsGenerated = stats.awayShots - awayShotsBefore;
        const int homeShotsGenerated = stats.homeShots - homeShotsBefore;
const int awayShotsGenerated = stats.awayShots - awayShotsBefore;

for (int i = 0; i < homeShotsGenerated; ++i) {
    momentum.homeAttack();
}

for (int i = 0; i < awayShotsGenerated; ++i) {
    momentum.awayAttack();
}

if (stats.homeGoals > homeGoalsBefore) {
    momentum.homeGoal();
}

if (stats.awayGoals > awayGoalsBefore) {
    momentum.awayGoal();
}

        if (!progressiveMatchCenter || rand01() < 1.0/15) {
            match_event_generator::registerDiscipline(homeState.team,
                                                      homeState.xi,
                                                      true,
                                                      phase.intensity,
                                                      timeline,
                                                      stats,
                                                      homeState.cautionedPlayers,
                                                      homeState.sentOffPlayers,
                                                      data.homeYellowCardPlayers,
                                                      data.homeRedCardPlayers);
        }
        if (!progressiveMatchCenter || rand01() < 1.0/15) {
            match_event_generator::registerDiscipline(awayState.team,
                                                      awayState.xi,
                                                      false,
                                                      phase.intensity,
                                                      timeline,
                                                      stats,
                                                      awayState.cautionedPlayers,
                                                      awayState.sentOffPlayers,
                                                      data.awayYellowCardPlayers,
                                                      data.awayRedCardPlayers);
        }

        if (!progressiveMatchCenter || rand01() < 1.0/15) {
            match_event_generator::maybeInjure(homeState.team,
                                               homeState.xi,
                                               homeState.participants,
                                               phase.injuryRisk,
                                               minuteStart,
                                               minuteEnd,
                                               timeline,
                                               data.homeInjuredPlayers,&homeState.bench,injuryChecks);
        }
        if (!progressiveMatchCenter || rand01() < 1.0/15) {
            match_event_generator::maybeInjure(awayState.team,
                                               awayState.xi,
                                               awayState.participants,
                                               phase.injuryRisk,
                                               minuteStart,
                                               minuteEnd,
                                               timeline,
                                               data.awayInjuredPlayers,&awayState.bench,injuryChecks);
        }
        if (phaseEnd) {
            fatigue_engine::applyPhaseFatigue(homeState.team, homeState.xi, static_cast<int>(basePhaseIndex));
            fatigue_engine::applyPhaseFatigue(awayState.team, awayState.xi, static_cast<int>(basePhaseIndex));
            if (interactive)
                timeline.energy.push_back({minuteEnd,matchEnergy(homeState.team),matchEnergy(awayState.team)});
        }

        // Anunciar el ajuste antes de publicar el corte. La nueva formación
        // se aplica al reconstruir el equipo al inicio de la siguiente fase.
        if (cpuHome && managementTick && match_management::adaptShape(homeState.team,minuteEnd,stats.homeGoals-stats.awayGoals,timeline))
            timeline.phases.back().homeTacticalChange = true;
        if (cpuAway && managementTick && match_management::adaptShape(awayState.team,minuteEnd,stats.awayGoals-stats.homeGoals,timeline))
            timeline.phases.back().awayTacticalChange = true;
        if (progressiveMatchCenter && !added && (minuteEnd == 45 || minuteEnd == 90)) {
            allowance = match_live::allowance(timeline,minuteEnd);
            matchPhases.insert(matchPhases.begin()+phaseIndex+1,allowance,{minuteEnd,minuteEnd});
        }
        // Las salidas a banda sin relato dan también una oportunidad de cambio.
        bool stoppage = !progressiveMatchCenter || (minuteEnd + added) % 3 == 0 ||
                        minuteEnd == 89 || minuteEnd == 90 || (minuteEnd == 45 && added == allowance);
        for (size_t i=firstEvent; i<timeline.events.size(); ++i) {
            // El resolvedor coloca el córner un minuto después del remate.
            // En directo el saque pertenece al mismo corte, incluso en el 45+N.
            if (progressiveMatchCenter && timeline.events[i].type == MatchEventType::Corner)
                timeline.events[i].minute = minuteEnd;
            timeline.events[i].addedMinute = added;
            stoppage |= match_live::interruptsPlay(timeline.events[i].type);
        }
        if (interactive && decisionCallback && *decisionCallback && (minuteEnd < 90 || added < allowance)) {

            TeamRuntimeState& userState =
                userControlsHome ? homeState : awayState;

            InteractiveMatchState interactiveState;
            interactiveState.minute = minuteEnd;
            interactiveState.addedMinute = added;
            interactiveState.addedTotal = allowance;
            interactiveState.stoppage = stoppage;
            interactiveState.neutralVenue = neutralVenue;
            interactiveState.weather = setup.context.weather;
            interactiveState.userIsHome = userControlsHome;
            interactiveState.homeGoals = stats.homeGoals;
            interactiveState.awayGoals = stats.awayGoals;
            interactiveState.homeShots = stats.homeShots;
            interactiveState.awayShots = stats.awayShots;
            interactiveState.homeDangerousAttacks = stats.homeDangerousAttacks;
            interactiveState.awayDangerousAttacks = stats.awayDangerousAttacks;

            const int phasesPlayed =
                static_cast<int>(phaseIndex) + 1;

            interactiveState.homePossession =
                phasesPlayed > 0
                    ? clampInt(
                          static_cast<int>(round(
                              homePossAccumulator /
                              static_cast<double>(phasesPlayed))),
                          0,
                          100)
                    : 50;

            interactiveState.awayPossession =
                100 - interactiveState.homePossession;

            buildHeatMaps(
                timeline,
                homeState.team,
                awayState.team,
                interactiveState.homeHeatMap,
                interactiveState.awayHeatMap);

            interactiveState.playerStats =
                buildPlayerStats(timeline);

            interactiveState.timelineEvents =
                buildInteractiveTimeline(timeline, minuteEnd);

            interactiveState.timelineEventsDetailed.clear();
            for (const MatchEvent& event : timeline.events) {
                if (event.minute <= minuteEnd) {
                    interactiveState.timelineEventsDetailed.push_back(event);
                }
            }

            interactiveState.currentTactics =
                userState.team.tactics;

            interactiveState.currentInstruction =
                userState.team.matchInstruction;

            interactiveState.activeXi =
                userState.xi;
            interactiveState.homeLineup = matchLineup(home, setup.home.xi);
            interactiveState.awayLineup = matchLineup(away, setup.away.xi);
            interactiveState.currentFormation = userState.team.formation;
            interactiveState.energy = timeline.energy;

            interactiveState.substitutionsUsed =
                match_stats::countSubstitutions(
                    timeline,
                    userState.team.name);

            const vector<int>& plannedBench =
                userState.bench;

            for (int playerIndex : plannedBench) {
                if (find(
                        userState.xi.begin(),
                        userState.xi.end(),
                        playerIndex) != userState.xi.end()) {
                    continue;
                }

                if (find(
                        userState.participants.begin(),
                        userState.participants.end(),
                        playerIndex) != userState.participants.end()) {
                    continue;
                }

                interactiveState.availableBench.push_back(
                    playerIndex);
            }

            vector<const MatchEvent*> recentImportantEvents;

            for (size_t eventIndex = interactiveEventCursor;
                 eventIndex < timeline.events.size();
                 ++eventIndex) {
                const MatchEvent& event = timeline.events[eventIndex];
                const bool importantEvent =
                    event.type == MatchEventType::Goal ||
                    event.type == MatchEventType::YellowCard ||
                    event.type == MatchEventType::RedCard ||
                    event.type == MatchEventType::Injury ||
                    event.type == MatchEventType::Substitution ||
                    event.type == MatchEventType::TacticalChange;

                if (importantEvent) {
                    recentImportantEvents.push_back(&event);
                }
            }

            stable_sort(
                recentImportantEvents.begin(),
                recentImportantEvents.end(),
                [](const MatchEvent* left, const MatchEvent* right) {
                    return left->minute < right->minute;
                });

            for (const MatchEvent* event : recentImportantEvents) {
                interactiveState.recentEvents.push_back(
                    matchClock(event->minute,event->addedMinute) + " " +
                    event->teamName + ": " +
                    event->description);
            }

            interactiveEventCursor = timeline.events.size();

            const ManagerDecision decision =
                (*decisionCallback)(interactiveState);
            if (progressiveMatchCenter && interactiveState.halftime()) {
                talk = decision.teamTalk;
                halfTimeLead = (userControlsHome ? 1 : -1)*(stats.homeGoals-stats.awayGoals);
            }

            const auto& rival = userControlsHome ? awayState : homeState;
            for (const auto& order : decision.playerOrders) {
                if (!match_orders::valid(order,userState.xi,rival.xi)) continue;
                match_orders::set(orders,order);
                MatchEvent event;
                event.minute = minuteEnd;
                event.type = MatchEventType::TacticalChange;
                event.teamName = userState.team.name;
                event.description = userState.team.players[order.player].name + " · " + match_orders::label(order.duty);
                if (order.duty == match_orders::Duty::Mark)
                    event.description += " a " + rival.team.players[order.target].name;
                timeline.events.push_back(event);
            }

            // La orden rige desde la fase siguiente y solo modifica la copia del partido.
            if (formations::findScheme(decision.formation) && decision.formation != userState.team.formation) {
                userState.team.formation = decision.formation;
                MatchEvent event;
                event.minute = minuteEnd;
                event.teamName = userState.team.name;
                event.type = MatchEventType::TacticalChange;
                event.newFormation = decision.formation;
                event.description = "Cambio de formación a " + decision.formation;
                timeline.events.push_back(event);
            }

            if (decision.changeTactics ||
                decision.type ==
                    ManagerDecisionType::ChangeTactics) {

                static const vector<string> validTactics = {
                    "Defensive",
                    "Balanced",
                    "Offensive",
                    "Pressing",
                    "Counter"
                };

                if (find(
                        validTactics.begin(),
                        validTactics.end(),
                        decision.tactics) !=
                    validTactics.end()) {

                    userState.team.tactics =
                        decision.tactics;

                    MatchEvent event;
                    event.minute = minuteEnd;
                    event.teamName = userState.team.name;
                    event.type =
                        MatchEventType::TacticalChange;
                    event.description =
                        userState.team.name +
                        " cambia la mentalidad a " +
                        decision.tactics;

                    timeline.events.push_back(event);
                }
            }

            if (decision.changeInstruction ||
                decision.type ==
                    ManagerDecisionType::ChangeInstruction) {

                static const vector<string> validInstructions = {
                    "Equilibrado",
                    "Laterales altos",
                    "Bloque bajo",
                    "Balon parado",
                    "Presion final",
                    "Por bandas",
                    "Juego directo",
                    "Contra-presion",
                    "Pausar juego"
                };

                if (find(
                        validInstructions.begin(),
                        validInstructions.end(),
                        decision.instruction) !=
                    validInstructions.end()) {

                    userState.team.matchInstruction =
                        decision.instruction;

                    MatchEvent event;
                    event.minute = minuteEnd;
                    event.teamName = userState.team.name;
                    event.type =
                        MatchEventType::TacticalChange;
                    event.description =
                        userState.team.name +
                        " cambia la instruccion a " +
                        decision.instruction;

                    timeline.events.push_back(event);
                }
            }

            if (decision.type == ManagerDecisionType::Substitute) {
                const auto applyChange = [&](int out, int in) {
                    if (match_stats::countSubstitutions(timeline,userState.team.name) >= 5 ||
                        !match_orders::contains(interactiveState.activeXi,out) ||
                        !match_orders::contains(interactiveState.availableBench,in) ||
                        match_orders::contains(userState.participants,in) ||
                        in < 0 || in >= static_cast<int>(userState.team.players.size())) return;
                    auto position = find(userState.xi.begin(),userState.xi.end(),out);
                    if (position == userState.xi.end()) return;
                    *position = in;
                    userState.participants.push_back(in);
                    MatchEvent event;
                    event.minute = minuteEnd;
                    event.teamName = userState.team.name;
                    event.playerName = userState.team.players[in].name;
                    event.type = MatchEventType::Substitution;
                    event.playerOutIndex = out;
                    event.playerInIndex = in;
                    event.description = userState.team.players[out].name + " sale; entra " + event.playerName;
                    timeline.events.push_back(event);
                };
                applyChange(decision.playerOutIndex,decision.playerInIndex);
                for (size_t i=0; i<decision.additionalChanges.size() && i<2; ++i) {
                    const auto& pair = decision.additionalChanges[i];
                    applyChange(pair.first,pair.second);
                }
            }
            for (size_t i=interactiveEventCursor; i<timeline.events.size(); ++i)
                timeline.events[i].addedMinute = added;
        }

        if (IdleCallback cb = idleCallback()) {
            cb();
        }
    }

    if (progressiveMatchCenter) match_live::summarize(timeline,home.name,away.name);
    stats.homePossession = clampInt(static_cast<int>(round(homePossAccumulator / static_cast<double>(matchPhases.size()))), 30, 70);
    stats.awayPossession = 100 - stats.homePossession;

    data.homeParticipants = homeState.participants;
    data.awayParticipants = awayState.participants;
    data.homeGoals = homeState.goals;
    data.awayGoals = awayState.goals;

    MatchResult result;
    result.homeGoals = stats.homeGoals;
    result.awayGoals = stats.awayGoals;
    result.homeShots = stats.homeShots;
    result.awayShots = stats.awayShots;
    result.homePossession = stats.homePossession;
    result.awayPossession = stats.awayPossession;
    result.homeSubstitutions = match_stats::countSubstitutions(timeline, home.name);
    result.awaySubstitutions = match_stats::countSubstitutions(timeline, away.name);
    result.homeCorners = stats.homeCorners;
    result.awayCorners = stats.awayCorners;
    result.weather = setup.context.weather;
    result.context = setup.context;
    result.stats = stats;
    result.timeline = timeline;
    result.homeStarters = setup.home.xi;
    result.awayStarters = setup.away.xi;
    result.report = match_report::buildReport(setup, homeState.team, awayState.team, timeline, stats);
    result.events = match_stats::buildLegacyTimeline(timeline);
    result.reportLines.push_back("--- Partido ---");
    result.reportLines.push_back(home.name + " vs " + away.name);
    result.reportLines.push_back("Clima: " + setup.context.weather + " | xG " + formatDouble2(stats.homeExpectedGoals) +
                                 " - " + formatDouble2(stats.awayExpectedGoals));
    result.reportLines.push_back("Resultado Final: " + home.name + " " + to_string(stats.homeGoals) + " - " +
                                 to_string(stats.awayGoals) + " " + away.name);
    result.reportLines.push_back("Estadisticas: Tiros " + to_string(stats.homeShots) + "-" + to_string(stats.awayShots) +
                                 ", Tiros al arco " + to_string(stats.homeShotsOnTarget) + "-" +
                                 to_string(stats.awayShotsOnTarget) +
                                 ", Posesion " + to_string(stats.homePossession) + "%-" +
                                 to_string(stats.awayPossession) + "%" +
                                 ", Corners " + to_string(stats.homeCorners) + "-" + to_string(stats.awayCorners));
    match_report::appendSummaryLines(result.report, result.reportLines);
    if (setup.context.fatigueFactorHome < 0.92 || setup.context.fatigueFactorAway < 0.92) {
        result.warnings.push_back("El desgaste acumulado tuvo impacto directo en el rendimiento.");
    }
    result.verdict = stats.homeGoals > stats.awayGoals ? "Victoria local"
                     : stats.homeGoals < stats.awayGoals ? "Victoria visitante"
                                                         : "Empate";
    data.result = std::move(result);
    return data;
}


MatchSimulationData simulate(
    const Team& home,
    const Team& away,
    bool keyMatch,
    bool neutralVenue) {

    return simulateCore(
        home,
        away,
        keyMatch,
        neutralVenue,
        false,
        true,
        nullptr);
}

MatchSimulationData simulateInteractive(
    const Team& home,
    const Team& away,
    bool userControlsHome,
    const ManagerDecisionCallback& decisionCallback,
    bool keyMatch,
    bool neutralVenue) {

    return simulateCore(
        home,
        away,
        keyMatch,
        neutralVenue,
        true,
        userControlsHome,
        &decisionCallback);
}

MatchSimulationData simulateInteractive(
    const Team& home,
    const Team& away,
    const Career* career,
    bool userControlsHome,
    const ManagerDecisionCallback& decisionCallback,
    bool keyMatch,
    bool neutralVenue) {

    if (!career) {
        return simulateInteractive(
            home,
            away,
            userControlsHome,
            decisionCallback,
            keyMatch,
            neutralVenue);
    }

    Team homeModified = home;
    Team awayModified = away;

    const bool playerInHome =
        career->myTeam &&
        homeModified.name == career->myTeam->name;

    const bool playerInAway =
        career->myTeam &&
        awayModified.name == career->myTeam->name;

    if (playerInHome || playerInAway) {
        Team& opponentModified =
            playerInHome ? awayModified : homeModified;

        const auto it =
            career->rivalAIMap.find(opponentModified.name);

        if (it != career->rivalAIMap.end()) {
            const RivalAI& rivalAI = it->second;

            const string playerFormation =
                career->myTeam->formation.empty()
                    ? "4-3-3"
                    : career->myTeam->formation;

            const string playerTactics =
                career->myTeam->tactics.empty()
                    ? "Balanced"
                    : career->myTeam->tactics;

            const string rivalTactics =
                toLower(
                    rivalAI.decideTactics(
                        playerFormation,
                        playerTactics));

            if (rivalTactics.find("aggressive") != string::npos) {
                opponentModified.tactics = "Pressing";
                opponentModified.matchInstruction = "Contra-presion";
                opponentModified.tempo =
                    min(5, opponentModified.tempo + 1);
                opponentModified.pressingIntensity =
                    min(5, opponentModified.pressingIntensity + 1);
                opponentModified.defensiveLine =
                    min(5, opponentModified.defensiveLine + 1);

            } else if (
                rivalTactics.find("defensive") != string::npos) {

                opponentModified.tactics = "Defensive";
                opponentModified.matchInstruction = "Bloque bajo";
                opponentModified.tempo =
                    max(1, opponentModified.tempo - 1);
                opponentModified.defensiveLine =
                    max(1, opponentModified.defensiveLine - 1);

            } else if (
                rivalTactics.find("counter") != string::npos) {

                opponentModified.tactics = "Counter";
                opponentModified.matchInstruction = "Juego directo";
                opponentModified.tempo =
                    min(5, opponentModified.tempo + 1);
                opponentModified.defensiveLine =
                    max(1, opponentModified.defensiveLine - 1);

            } else if (
                rivalTactics.find("possession") != string::npos) {

                opponentModified.tactics = "Balanced";
                opponentModified.matchInstruction = "Equilibrado";
                opponentModified.tempo =
                    clampInt(opponentModified.tempo, 2, 3);
                opponentModified.width =
                    clampInt(opponentModified.width, 2, 4);
                opponentModified.markingStyle = "Zonal";
            }

            if (rivalAI.personality.unpredictability > 65) {
                opponentModified.width =
                    clampInt(
                        opponentModified.width +
                            randInt(-1, 1),
                        1,
                        5);

                opponentModified.defensiveLine =
                    clampInt(
                        opponentModified.defensiveLine +
                            randInt(-1, 1),
                        1,
                        5);
            }
        }
    }

    Team* playerTeamModified = nullptr;

    if (
        career->myTeam &&
        homeModified.name == career->myTeam->name) {

        playerTeamModified = &homeModified;

    } else if (
        career->myTeam &&
        awayModified.name == career->myTeam->name) {

        playerTeamModified = &awayModified;
    }

    if (playerTeamModified) {
        if (career->managerStress.stressLevel > 75) {
            playerTeamModified->defensiveLine =
                max(
                    1,
                    playerTeamModified->defensiveLine - 1);

            playerTeamModified->pressingIntensity =
                max(
                    1,
                    playerTeamModified->pressingIntensity - 1);

        } else if (career->managerStress.stressLevel < 30) {
            playerTeamModified->pressingIntensity =
                min(
                    5,
                    playerTeamModified->pressingIntensity + 1);
        }
    }

    return simulateCore(
        homeModified,
        awayModified,
        keyMatch,
        neutralVenue,
        true,
        userControlsHome,
        &decisionCallback, career);
}

// Overload that integrates rival AI tactics
MatchSimulationData simulate(const Team& home, const Team& away, const Career* career, bool keyMatch, bool neutralVenue) {
    // If no career context, use basic simulation
    if (!career) {
        return simulate(home, away, keyMatch, neutralVenue);
    }
    
    Team homeModified = home;
    Team awayModified = away;
    const bool playerInHome = career->myTeam && homeModified.name == career->myTeam->name;
    const bool playerInAway = career->myTeam && awayModified.name == career->myTeam->name;

    if (playerInHome || playerInAway) {
        Team& opponentModified = playerInHome ? awayModified : homeModified;
        const auto it = career->rivalAIMap.find(opponentModified.name);
        if (it != career->rivalAIMap.end()) {
            const RivalAI& rivalAI = it->second;
            const string playerFormation = career->myTeam->formation.empty() ? "4-3-3" : career->myTeam->formation;
            const string playerTactics = career->myTeam->tactics.empty() ? "Balanced" : career->myTeam->tactics;
            
            // Decide rival tactics based on player's team
            const string rivalTactics = toLower(rivalAI.decideTactics(playerFormation, playerTactics));
            
            if (rivalTactics.find("aggressive") != string::npos) {
                opponentModified.tactics = "Pressing";
                opponentModified.matchInstruction = "Contra-presion";
                opponentModified.tempo = min(5, opponentModified.tempo + 1);
                opponentModified.pressingIntensity = min(5, opponentModified.pressingIntensity + 1);
                opponentModified.defensiveLine = min(5, opponentModified.defensiveLine + 1);
            } else if (rivalTactics.find("defensive") != string::npos) {
                opponentModified.tactics = "Defensive";
                opponentModified.matchInstruction = "Bloque bajo";
                opponentModified.tempo = max(1, opponentModified.tempo - 1);
                opponentModified.defensiveLine = max(1, opponentModified.defensiveLine - 1);
            } else if (rivalTactics.find("counter") != string::npos) {
                opponentModified.tactics = "Counter";
                opponentModified.matchInstruction = "Juego directo";
                opponentModified.tempo = min(5, opponentModified.tempo + 1);
                opponentModified.defensiveLine = max(1, opponentModified.defensiveLine - 1);
            } else if (rivalTactics.find("possession") != string::npos) {
                opponentModified.tactics = "Balanced";
                opponentModified.matchInstruction = "Equilibrado";
                opponentModified.tempo = clampInt(opponentModified.tempo, 2, 3);
                opponentModified.width = clampInt(opponentModified.width, 2, 4);
                opponentModified.markingStyle = "Zonal";
            }
            
            // Apply unpredictability
            if (rivalAI.personality.unpredictability > 65) {
                opponentModified.width = clampInt(opponentModified.width + randInt(-1, 1), 1, 5);
                opponentModified.defensiveLine = clampInt(opponentModified.defensiveLine + randInt(-1, 1), 1, 5);
            }
        }
    }
    
    // Adjust the player's team tactics if we have manager stress context
    Team* playerTeamModified = nullptr;
    if (career->myTeam && homeModified.name == career->myTeam->name) playerTeamModified = &homeModified;
    else if (career->myTeam && awayModified.name == career->myTeam->name) playerTeamModified = &awayModified;

    if (playerTeamModified) {
        if (career->managerStress.stressLevel > 75) {
            playerTeamModified->defensiveLine = max(1, playerTeamModified->defensiveLine - 1);
            playerTeamModified->pressingIntensity = max(1, playerTeamModified->pressingIntensity - 1);
        } else if (career->managerStress.stressLevel < 30) {
            playerTeamModified->pressingIntensity = min(5, playerTeamModified->pressingIntensity + 1);
        }
    }
    
    // Run the modified match simulation
    return simulateCore(homeModified, awayModified, keyMatch, neutralVenue, false, true, nullptr, career);
}

}  // namespace match_engine
