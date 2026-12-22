#pragma once

#include "engine/models.h"
#include "simulation/player_rating_system.h"
#include "simulation/match_orders.h"
#include <memory>

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace match_day { struct Round; }
namespace match_engine {

struct MatchSimulationData {
    MatchResult result;
    std::vector<int> homeParticipants;
    std::vector<int> awayParticipants;
    std::vector<std::string> homeYellowCardPlayers;
    std::vector<std::string> awayYellowCardPlayers;
    std::vector<std::string> homeRedCardPlayers;
    std::vector<std::string> awayRedCardPlayers;
    std::vector<std::string> homeInjuredPlayers;
    std::vector<std::string> awayInjuredPlayers;
    std::vector<GoalContribution> homeGoals;
    std::vector<GoalContribution> awayGoals;
};

enum class ManagerDecisionType {
    Continue,
    ChangeTactics,
    ChangeInstruction,
    Substitute
};

enum class TeamTalk { None, Encourage, Praise, Demand };

struct ManagerDecision {
    ManagerDecisionType type = ManagerDecisionType::Continue;
    bool changeTactics = false;
    bool changeInstruction = false;
    std::string tactics;
    std::string instruction;
    int playerOutIndex = -1;
    int playerInIndex = -1;
    std::string formation;
    std::vector<match_orders::Order> playerOrders{};
    std::vector<std::pair<int,int>> additionalChanges{};
    TeamTalk teamTalk = TeamTalk::None;
};

struct InteractiveMatchState {
    int minute = 0;
    bool userIsHome = true;

    int homeGoals = 0;
    int awayGoals = 0;
    int homeShots = 0;
    int awayShots = 0;
    int homeDangerousAttacks = 0;
    int awayDangerousAttacks = 0;
    int homePossession = 50;
    int awayPossession = 50;

    std::array<int, 9> homeHeatMap{};
    std::array<int, 9> awayHeatMap{};

    int substitutionsUsed = 0;

    std::string currentTactics;
    std::string currentInstruction;

    std::vector<int> activeXi;
    std::vector<int> availableBench;
    std::vector<std::string> recentEvents;
    std::vector<std::string> timelineEvents;
    std::vector<MatchEvent> timelineEventsDetailed;
    std::vector<player_rating_system::PlayerLiveRating> playerStats;
    MatchStartingLineup homeLineup, awayLineup;
    std::string currentFormation;
    std::vector<MatchEnergyFrame> energy{};
    std::shared_ptr<const match_day::Round> round{};
    int addedMinute = 0, addedTotal = 0;
    bool stoppage = true;
    bool neutralVenue = false;
    std::string weather{};
    bool halftime() const { return minute == 45 && addedMinute == addedTotal; }
};

using ManagerDecisionCallback =
    std::function<ManagerDecision(const InteractiveMatchState&)>;

MatchSimulationData simulateInteractive(
    const Team& home,
    const Team& away,
    bool userControlsHome,
    const ManagerDecisionCallback& decisionCallback,
    bool keyMatch = false,
    bool neutralVenue = false);

MatchSimulationData simulateInteractive(
    const Team& home,
    const Team& away,
    const Career* career,
    bool userControlsHome,
    const ManagerDecisionCallback& decisionCallback,
    bool keyMatch = false,
    bool neutralVenue = false);

MatchSimulationData simulate(const Team& home, const Team& away, bool keyMatch = false, bool neutralVenue = false);
MatchSimulationData simulate(const Team& home, const Team& away, const Career* career, bool keyMatch = false, bool neutralVenue = false);

}  // namespace match_engine
