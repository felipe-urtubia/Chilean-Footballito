#include "career/player_development.h"

#include "development/training_impact_system.h"
#include "development/youth_generation_system.h"

namespace player_dev {

PlayerSeasonStats seasonStats(const Player& player, int season) {
    return {season, player.matchesPlayed, player.startsThisSeason, player.goals, player.assists,
            player.seasonYellowCards, player.seasonRedCards, player.skill};
}

void recordWeek(Career& career) {
    for (auto& team : career.allTeams) {
        for (auto& player : team.players) {
            auto& points = player.weeklyProgress;
            if (!points.empty() && points.back().week >= career.currentWeek) continue;
            if (points.size() == progressWeeks) points.erase(points.begin());
            points.push_back({career.currentWeek, player.skill, player.currentForm});
        }
    }
}

void archiveSeason(Career& career) {
    for (auto& team : career.allTeams) {
        for (auto& player : team.players) {
            auto& history = player.seasonHistory;
            if (!history.empty() && history.back().season >= career.currentSeason) continue;
            history.push_back(seasonStats(player, career.currentSeason));
        }
    }
}

void applyWeeklyTrainingPlan(Team& team, bool congestedWeek) {
    development::applyWeeklyTrainingImpact(team, congestedWeek);
}

void addYouthPlayers(Team& team, int count) {
    development::generateYouthIntake(team, count);
}

}  // namespace player_dev
