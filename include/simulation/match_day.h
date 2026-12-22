#pragma once
#include "engine/models.h"
#include "career/match_hours.h"
#include <algorithm>
#include <utility>

namespace match_day {

struct Score {
    int home = 0, away = 0;
    int homeYellows = 0, awayYellows = 0, homeReds = 0, awayReds = 0;
};

struct Incident {
    int minute;
    MatchEventType type;
    bool away;
};

struct Fixture {
    std::string home, away, division;
    int finalHome = 0, finalAway = 0;
    std::vector<Incident> events{};
    int kickoff = 0;

    int minuteAt(int reference, int minute) const {
        return kickoff < reference ? 90 : kickoff > reference ? -1 : minute;
    }

    Score at(int minute) const {
        Score score;
        for (const auto& e : events) {
            if (e.minute > minute) continue;
            if (e.type == MatchEventType::Goal) ++(e.away ? score.away : score.home);
            if (e.type == MatchEventType::YellowCard) ++(e.away ? score.awayYellows : score.homeYellows);
            if (e.type == MatchEventType::RedCard) ++(e.away ? score.awayReds : score.homeReds);
        }
        // Las incomparecencias pueden tener marcador oficial sin eventos de gol.
        if (minute >= 90) { score.home = finalHome; score.away = finalAway; }
        return score;
    }
};

struct Standing {
    std::string club;
    int played, difference, points;
};

struct Round {
    int weekday = 0;
    std::string division, home, away;
    std::vector<Fixture> games;
    std::vector<Team> before;
    int kickoff = 0;
    int season = 0, week = 0;

    void record(const Team& local, const Team& visitor, const MatchResult& result) {
        Fixture game{local.name,visitor.name,local.division,result.homeGoals,result.awayGoals};
        if (kickoff) game.kickoff = footballito_calendar::kickoff(season,week,local.name);
        for (const auto& e : result.timeline.events) {
            if (e.type == MatchEventType::Goal || e.type == MatchEventType::YellowCard ||
                e.type == MatchEventType::RedCard)
                game.events.push_back({e.minute,e.type,e.teamName == visitor.name});
        }
        games.push_back(std::move(game));
    }

    // Solo se copian los datos de clasificación. Ninguna consulta del visor
    // altera puntos, plantillas ni historial de la carrera.
    void addClub(const Team& source) {
        before.push_back(source);
        auto& team = before.back();
        team.players.clear();
    }

    std::vector<Standing> tableAt(int minute, Score own) const {
        if (before.empty()) return {};
        auto clubs = before;
        LeagueTable table;
        table.ruleId = division;
        const auto apply = [&](const std::string& name, const std::string& opponent,
                               int gf, int ga, int yellows, int reds, bool visitor) {
            for (auto& team : clubs) {
                if (team.name != name) continue;
                const int pts = gf > ga ? 3 : gf == ga ? 1 : 0;
                team.points += pts;
                team.wins += gf > ga;
                team.draws += gf == ga;
                team.losses += gf < ga;
                team.goalsFor += gf;
                team.goalsAgainst += ga;
                if (visitor) team.awayGoals += gf;
                team.yellowCards += yellows;
                team.redCards += reds;
                team.addHeadToHeadPoints(opponent,pts);
                break;
            }
        };
        const auto update = [&](const std::string& a, const std::string& b, Score score) {
            apply(a,b,score.home,score.away,score.homeYellows,score.homeReds,false);
            apply(b,a,score.away,score.home,score.awayYellows,score.awayReds,true);
        };
        update(home,away,own);
        for (const auto& game : games) {
            const int elapsed = game.minuteAt(kickoff,minute);
            if (elapsed >= 0 && game.division == division) update(game.home,game.away,game.at(elapsed));
        }
        for (auto& club : clubs) table.addTeam(&club);
        table.sortTable();
        std::vector<Standing> rows;
        for (const auto* t : table.teams)
            rows.push_back({t->name,t->wins+t->draws+t->losses,t->goalsFor-t->goalsAgainst,t->points});
        return rows;
    }
};

} // namespace match_day
