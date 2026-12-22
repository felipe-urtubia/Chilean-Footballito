#pragma once

#include "engine/models.h"

namespace footballito_calendar {
constexpr int minimumRest = 72*60;
constexpr int cupKickoff = 20*60+30;
int matchTime(const WorldMatchRecord& match);
int elapsedMinutes(const Career& career, const Team& team, int kickoffMinutes);
int leagueMatchDay(const Career& career, int week, size_t index, size_t count,
                   const Team& home, const Team& away);
void recoverDay(Career& career);
bool advanceDay(Career& career);

// Cambiar la política del club de la IA solo durante este encuentro.
class MatchRotation {
    Team& team;
    std::string original;
public:
    MatchRotation(const Career& career, Team& club, int kickoffMinutes);
    ~MatchRotation();
    MatchRotation(const MatchRotation&) = delete;
    MatchRotation& operator=(const MatchRotation&) = delete;
};
} // namespace footballito_calendar
