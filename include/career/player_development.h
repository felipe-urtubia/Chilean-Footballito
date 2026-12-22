#pragma once

#include "engine/models.h"

namespace player_dev {

constexpr int progressWeeks = 12;
PlayerSeasonStats seasonStats(const Player& player, int season);
void recordWeek(Career& career);
void archiveSeason(Career& career);
void applyWeeklyTrainingPlan(Team& team, bool congestedWeek = false);
void addYouthPlayers(Team& team, int count);

}  // namespace player_dev
