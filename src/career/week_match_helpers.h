#pragma once

#include "engine/models.h"
#include "simulation.h"

#include <memory>
#include <utility>
#include <vector>

namespace match_day { struct Round; }

namespace career_week_matches {

struct ScheduledTeamRef {
    TeamId id = kInvalidTeamId;
    Team* team = nullptr;
};

struct ScheduledMatchRef {
    ScheduledTeamRef home;
    ScheduledTeamRef away;

    bool valid() const {
        return home.team && away.team;
    }
};

ScheduledTeamRef scheduledTeamRef(Career& career, int index);

MatchResult playInteractive(Career& career, Team* home, Team* away, bool userControlsHome,
                            bool key, bool neutral, const std::shared_ptr<match_day::Round>& liveRound);

std::vector<int> matchSuspensions(const Team& team);
void serveMatchSuspensions(Team& team, const std::vector<int>& before);

ScheduledMatchRef scheduledMatchRef(
    Career& career,
    const std::pair<int, int>& match);

void updateRivalMemoryForUserMatch(
    Career& career,
    const Team& home,
    const Team& away,
    const MatchResult& result);

}  // namespace career_week_matches
