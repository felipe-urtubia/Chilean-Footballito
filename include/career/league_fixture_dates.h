#pragma once

#include "career/calendar_date.h"
#include "engine/models.h"

#include <string>

namespace footballito_calendar {

inline bool canPlayManagedLeagueMatchToday(
    const Career& career) {

    if (!career.myTeam ||
        career.leagueMatchesPlayedThisWeek ||
        !isValidDate(career.currentDate) ||
        dayOfWeek(career.currentDate) != 7 ||
        career.currentWeek < 1 ||
        career.currentWeek >
            static_cast<int>(career.schedule.size()) ||
        career.getActiveTeamCount() == 0) {
        return false;
    }

    const auto& matches = career.schedule[
        static_cast<size_t>(career.currentWeek - 1)
    ];

    for (const auto& match : matches) {
        const Team* home =
            career.getActiveTeamAt(match.first);

        const Team* away =
            career.getActiveTeamAt(match.second);

        if (!home || !away) continue;

        if (home == career.myTeam ||
            away == career.myTeam) {
            return true;
        }
    }

    return false;
}

// Proyeccion provisional: partidos de liga el domingo.
// No modifica ni simula encuentros.
inline bool projectedLeagueMatchDate(
    const Date& currentDate,
    int currentWeek,
    int targetWeek,
    Date& result) {

    if (!isValidDate(currentDate) ||
        currentWeek < 1 ||
        targetWeek < currentWeek) {
        return false;
    }

    Date date = currentDate;

    const int daysUntilSunday =
        7 - dayOfWeek(date);

    for (int i = 0; i < daysUntilSunday; ++i) {
        if (!advanceOneDay(date)) return false;
    }

    for (int week = currentWeek;
         week < targetWeek;
         ++week) {

        for (int day = 0; day < 7; ++day) {
            if (!advanceOneDay(date)) return false;
        }
    }

    result = date;
    return true;
}

inline std::string projectedLeagueMatchDateLabel(
    const Date& currentDate,
    int currentWeek,
    int targetWeek) {

    Date matchDate;

    if (!projectedLeagueMatchDate(
            currentDate,
            currentWeek,
            targetWeek,
            matchDate)) {
        return "Sin fecha";
    }

    const auto twoDigits = [](int number) {
        return std::string(number < 10 ? "0" : "") +
               std::to_string(number);
    };

    return std::string("Dom ") +
           twoDigits(matchDate.day) + "/" +
           twoDigits(matchDate.month) + "/" +
           std::to_string(matchDate.year);
}

}  // namespace footballito_calendar
