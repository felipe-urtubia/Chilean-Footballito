#pragma once

#include "career/calendar_date.h"
#include "engine/models.h"

#include <array>
#include <string>

namespace footballito_calendar {

inline constexpr Date careerStart{2026, 1, 1};
inline constexpr Date leagueStart{2026, 1, 30};
inline constexpr std::array<int, 3> friendlyDays{10, 17, 24};

inline std::array<int,3> friendlySchedule(const Career& c) {
    for (const auto& name:c.cups.super.clubs) {
        if (name.empty()) continue;
        const auto* team=c.findTeamByName(name);
        if (team && team->division==c.activeDivision)
            return c.cups.super.year==2027 ? std::array<int,3>{10,13,16} : std::array<int,3>{10,14,17};
    }
    return friendlyDays;
}

// La fecha guardada identifica la pretemporada sin desplazar la jornada 1.
inline bool isPreseason(const Career& career) {
    const auto& date = career.currentDate;
    return career.currentWeek == 1 && date.month == leagueStart.month &&
           ((career.currentSeason==1 && date.year==leagueStart.year) || career.cups.super.year==date.year) &&
           date.day >= careerStart.day && date.day < leagueStart.day;
}

inline Date leagueDateAnchor(const Career& career) {
    return isPreseason(career) ? Date{career.currentDate.year,1,leagueStart.day} : career.currentDate;
}

inline int friendlyNumber(const Career& career) {
    if (isPreseason(career)) {
        const auto days=friendlySchedule(career);
        for (size_t i = 0; i < days.size(); ++i) {
            if (career.currentDate.day == days[i]) return static_cast<int>(i + 1);
        }
    }
    return 0;
}

// Usar emparejamientos de otras fechas evita repetir el debut de liga.
inline const std::vector<std::pair<int, int>>& friendlyRound(const Career& career, int number) {
    static const std::vector<std::pair<int, int>> empty;
    if (number < 1 || number > static_cast<int>(friendlyDays.size()) || career.schedule.empty()) return empty;
    return career.schedule[static_cast<size_t>(number) % career.schedule.size()];
}

inline const WorldMatchRecord* friendlyResult(const Career& career, int number,
                                             const Team& home, const Team& away) {
    for (auto it = career.worldMatchHistory.rbegin(); it != career.worldMatchHistory.rend(); ++it) {
        if (it->season == career.currentSeason && it->competition == "Amistoso" &&
            it->round == number && it->divisionId == home.division &&
            it->homeTeam == home.name && it->awayTeam == away.name) return &*it;
    }
    return nullptr;
}

}  // namespace footballito_calendar
