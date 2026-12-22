#pragma once

#include "engine/models.h"

#include <cstddef>
#include <string>
#include <vector>

std::string boardStatusLabel(int confidence);
std::string managerStyleLabel(const Team& team);
int clubPhilosophyAlignmentScore(const Career& career, const Team& team);

std::vector<Team*> buildJobMarket(const Career& career, bool emergency = false);
void takeManagerJob(Career& career, Team* newClub, const std::string& reason);

const Team* nextOpponent(const Career& career);
struct MatchPreparationPlan {
    std::string instruction;
    std::string reason;
    std::string training = "Preparacion partido";
    static constexpr int energyCost = 4;
};
MatchPreparationPlan matchPreparationFor(const Team* opponent);
int averageFitnessForLine(const Team& team, const std::string& line);
int lineThreatScore(const Team& team, const std::string& line);
std::string lineMap(const Team& team);
std::string buildOpponentReport(const Career& career);
std::vector<std::string> buildNextOpponentPlanLines(const Career& career, std::size_t limit = 5);
