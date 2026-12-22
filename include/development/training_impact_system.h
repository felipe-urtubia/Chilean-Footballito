#pragma once

#include "engine/models.h"

#include <string>
#include <vector>

namespace development {

struct IndividualPlan {
    std::string key;
    std::string label;
    std::string description;
};

struct TrainingAdvice {
    std::string plan;
    std::string reason;
};

const std::vector<IndividualPlan>& individualPlans(const Player& player);
const IndividualPlan* individualPlan(const Player& player, const std::string& key);
int individualGrowthBonus(const Player& player, const std::string& key);
TrainingAdvice individualTrainingAdvice(const Player& player);

struct TrainingSessionPlan {
    std::string day;
    std::string focus;
    std::string note;
    int load = 0;
};

std::vector<TrainingSessionPlan> buildWeeklyTrainingSchedule(const Team& team, bool congestedWeek = false);
std::string formatWeeklyTrainingSchedule(const Team& team, bool congestedWeek = false);
void applyWeeklyTrainingImpact(Team& team, bool congestedWeek = false);

}  // namespace development
