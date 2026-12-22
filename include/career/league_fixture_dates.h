#pragma once

#include "career/calendar_date.h"
#include "career/match_hours.h"
#include "career/preseason.h"
#include "career/season_cup.h"
#include "engine/models.h"

#include <algorithm>
#include <string>

namespace footballito_calendar {

// El orden del fixture es estable al guardar y cargar. Rotar los días entre
// jornadas reparte también las ligas que tienen menos de siete partidos.
inline int leagueWeekday(int season, int week, size_t index, size_t count) {
    if (!count || index >= count || week < 1) return 0;
    const int first = season == 1 && week == 1 ? 5 : 1; // La carrera empieza un viernes.
    const int days = 8 - first;
    const int slot = static_cast<int>(((index + 1) * days - 1) / count);
    return first + (slot + ((week - 1) % days) * 3) % days;
}

// El historial ya se conserva en el guardado y distingue la copa de la liga.
inline const WorldMatchRecord* leagueResult(const Career& career, int week,
                                            const Team& home, const Team& away) {
    for (auto it = career.worldMatchHistory.rbegin(); it != career.worldMatchHistory.rend(); ++it) {
        if (it->season != career.currentSeason || it->week != week) continue;
        if (it->competition == "Liga" && it->divisionId == home.division &&
            it->homeTeam == home.name && it->awayTeam == away.name) return &*it;
    }
    return nullptr;
}

inline int pendingWeekday(const Career& career, int week, size_t index) {
    if (week < 1 || week > static_cast<int>(career.schedule.size())) return 0;
    const auto& round = career.schedule[static_cast<size_t>(week-1)];
    if (index>=round.size()) return 0;
    const auto* home=career.getActiveTeamAt(round[index].first);
    const auto* away=career.getActiveTeamAt(round[index].second);
    if (!home || !away) return 0;
    const int day = leagueMatchDay(career, week, index, round.size(), *home, *away);
    if (!day) return 0;
    // Una partida antigua puede llegar a mitad de semana sin encuentros jugados.
    return week == career.currentWeek ? std::max(day, dayOfWeek(leagueDateAnchor(career))) : day;
}

struct ManagedFixture {
    const Team* opponent = nullptr;
    bool home = false;
    int week = 0;
    int weekday = 0;
    int friendlyDay = 0;
    bool cup = false;
    int superDay = 0;
    bool leagueCup = false;
    bool neutral = false;
};

inline ManagedFixture nextLeagueOrFriendly(const Career& career) {
    if (!career.myTeam || career.currentWeek < 1) return {};
    if (isPreseason(career)) {
        const auto days=friendlySchedule(career);
        for (size_t i = 0; i < days.size(); ++i) {
            if (days[i] < career.currentDate.day) continue;
            const int number = static_cast<int>(i + 1);
            for (const auto& match : friendlyRound(career, number)) {
                const auto* home = career.getActiveTeamAt(match.first);
                const auto* away = career.getActiveTeamAt(match.second);
                if (!home || !away || (home != career.myTeam && away != career.myTeam)) continue;
                if (friendlyResult(career, number, *home, *away)) continue;
                const bool local = home == career.myTeam;
                const int day = days[i];
                return {local ? away : home, local, 0, dayOfWeek({career.currentDate.year, 1, day}), day};
            }
        }
    }
    for (int week = career.currentWeek; week <= static_cast<int>(career.schedule.size()); ++week) {
        const auto& round = career.schedule[static_cast<size_t>(week-1)];
        bool played = false;
        for (size_t i = 0; i < round.size(); ++i) {
            const auto& match = round[i];
            const auto* home = career.getActiveTeamAt(match.first);
            const auto* away = career.getActiveTeamAt(match.second);
            if (!home || !away || (home != career.myTeam && away != career.myTeam)) continue;
            if (week == career.currentWeek &&
                (career.leagueMatchesPlayedThisWeek || leagueResult(career,week,*home,*away))) {
                played = true;
                continue;
            }
            const bool local = home == career.myTeam;
            return {local ? away : home, local, week, pendingWeekday(career,week,i)};
        }
        // Mantener la preparación general si el club descansa esta jornada.
        if (week == career.currentWeek && !played) break;
    }
    return {};
}

inline ManagedFixture nextManagedFixture(const Career& c) {
    auto league=nextLeagueOrFriendly(c);
    if (!c.myTeam) return league;
    for (const auto& m:domestic::upcoming(c,*c.myTeam)) {
        if (m.january) {
            if (league.friendlyDay && league.friendlyDay<m.january) break;
        } else if (league.friendlyDay || (league.opponent && (league.week<m.week ||
                   (league.week==m.week && league.weekday<3)))) break;
        const bool home=m.home==c.myTeam->name;
        league={c.findTeamByName(home?m.away:m.home),home,m.week,
                m.january?dayOfWeek({c.cups.super.year,1,m.january}):3,0,true,m.january,!m.january,m.neutral()};
        break;
    }
    if (league.friendlyDay || league.superDay || !c.cupActive) return league;
    const int week=season_cup::nextWeek(c);
    if (!week || (league.opponent && league.week<week)) return league;
    const auto* rival=season_cup::opponent(c,!season_cup::today(c));
    if (!rival) return league;
    const int day=season_cup::weekday(c);
    if (league.opponent && league.week==week && league.weekday<day) return league;
    bool home=false;
    if (c.cups.national && c.cupRound<6) {
        for (const auto& match:season_cup::nationalFixtures(c,c.cupRound+1))
            if (match.first==c.myTeam->name) { home=true; break; }
    } else if (!c.cupRemainingTeams.empty()) {
        home=(std::find(c.cupRemainingTeams.begin(),c.cupRemainingTeams.end(),c.myTeam->name)
            - c.cupRemainingTeams.begin())%2==0;
    }
    const bool neutral=!c.cups.national || c.cupRound>=12;
    return {rival, home, week, day, 0, true, 0, false, neutral};
}

inline bool canPlayManagedLeagueMatchToday(const Career& career) {
    if (isPreseason(career)) return false;
    const auto fixture = nextLeagueOrFriendly(career);
    return fixture.opponent && fixture.week == career.currentWeek &&
           fixture.weekday == dayOfWeek(career.currentDate);
}

inline bool canPlayManagedMatchToday(const Career& career) {
    if (domestic::opponentToday(career)) return true;
    if (!isPreseason(career)) return season_cup::opponentToday(career) || canPlayManagedLeagueMatchToday(career);
    return friendlyNumber(career) && nextManagedFixture(career).friendlyDay == career.currentDate.day;
}

inline const char* advanceButtonLabel(const Career& career) {
    if (domestic::opponentToday(career)) return isPreseason(career)?"Jugar Supercopa":"Jugar copa";
    if (season_cup::opponentToday(career)) return "Jugar copa";
    if (!canPlayManagedMatchToday(career)) return "Avanzar día";
    return isPreseason(career) ? "Jugar amistoso" : "Jugar partido";
}

inline bool projectedLeagueMatchDate(const Date& currentDate, int currentWeek,
                                     int targetWeek, Date& result, int weekday = 7) {
    if (!isValidDate(currentDate) || currentWeek < 1 || targetWeek < currentWeek ||
        weekday < 1 || weekday > 7) return false;
    const long long days = (targetWeek - currentWeek) * 7LL + weekday - dayOfWeek(currentDate);
    if (days < 0) return false;
    Date date = currentDate;
    for (long long i = 0; i < days; ++i) {
        if (!advanceOneDay(date)) return false;
    }
    result = date;
    return true;
}

inline std::string leagueDateLabel(const Date& date) {
    const int weekday = dayOfWeek(date);
    if (!weekday) return "Sin fecha";
    static constexpr const char* names[] = {"Lun", "Mar", "Mié", "Jue", "Vie", "Sáb", "Dom"};
    auto digits = [](int n) { return std::string(n < 10 ? "0" : "") + std::to_string(n); };
    return std::string(names[weekday-1]) + " " + digits(date.day) + "/" +
           digits(date.month) + "/" + std::to_string(date.year);
}

inline std::string projectedLeagueMatchDateLabel(const Date& currentDate,
                                                int currentWeek, int targetWeek,
                                                int weekday = 7) {
    Date date;
    if (!projectedLeagueMatchDate(currentDate, currentWeek, targetWeek, date, weekday)) return "Sin fecha";
    return leagueDateLabel(date);
}

inline std::string fixtureDateLabel(const Career& career, const ManagedFixture& fixture) {
    if (fixture.superDay) return leagueDateLabel({career.cups.super.year,1,fixture.superDay})+" "+hourLabel(domestic::superKickoff);
    std::string date;
    if (fixture.friendlyDay) date=leagueDateLabel({career.currentDate.year, 1, fixture.friendlyDay});
    else if (fixture.cup && career.cups.national) {
        Date cupDate=leagueDateAnchor(career);
        int days=3-dayOfWeek(cupDate)+7*(fixture.week-career.currentWeek);
        if (days<0) days+=7;
        for (int i=0;i<days;++i) advanceOneDay(cupDate);
        date=leagueDateLabel(cupDate);
    } else date=projectedLeagueMatchDateLabel(leagueDateAnchor(career), career.currentWeek,fixture.week,fixture.weekday);
    if (!career.myTeam || !fixture.opponent) return date;
    if (fixture.cup) return date+" "+hourLabel(cupKickoff);
    int week = fixture.week;
    if (fixture.friendlyDay) {
        const auto days=friendlySchedule(career);
        const auto it = std::find(days.begin(),days.end(),fixture.friendlyDay);
        week = -1 - static_cast<int>(it-days.begin());
    }
    return date + " " + hourLabel(kickoff(career.currentSeason,week,
        fixture.home ? career.myTeam->name : fixture.opponent->name));
}

}  // namespace footballito_calendar
