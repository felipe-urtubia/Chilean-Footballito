#pragma once

#include "engine/models.h"

#include <vector>

namespace team_ai {

std::string chooseFormation(const Team& team, const Team* opponent = nullptr);
void initializeFormations(Career& career);
void prepareFormations(const Career& career, Team& home, Team& away);

void adjustCpuTactics(Team& team, const Team& opponent, const Team* myTeam = nullptr);
bool applyInMatchCpuAdjustment(Team& team,
                               const Team& opponent,
                               int minute,
                               int goalsFor,
                               int goalsAgainst,
                               std::vector<std::string>* events = nullptr,
                               int availablePlayers = 11,
                               int cautionedPlayers = 0,
                               int opponentAvailablePlayers = 11,
                               int momentumScore = 0,
                               bool facingHuman = false);

}  // namespace team_ai
