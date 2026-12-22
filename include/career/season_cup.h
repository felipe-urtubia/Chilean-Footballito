#pragma once

#include "career/preseason.h"
#include "career/fixture_rest.h"
#include "career/domestic_calendar.h"

namespace season_cup {

inline bool officialNational(const Career& c) {
    return c.cups.national && (c.cupRemainingTeams.size()>=16 || c.cupRound>=6);
}

bool startNational(Career& c);
void shuffleRound(Career& c);
int matches(int clubs);
int nextWeek(const Career& c);
bool scheduled(const Career& c);
int weekday(const Career& c);
bool today(const Career& c);
void completeDraw(Career& c);
std::string stage(int clubs);
std::string label(const Career& c);
std::string status(const Career& c);
std::string superStatus(const Career& c);
bool draw(Career& c,int ball);
std::vector<std::pair<std::string,std::string>> nationalFixtures(const Career& c,int round);
std::vector<std::string> nationalQualified(const Career& c);
std::string nationalPhase(const Career& c);
std::vector<int> calendarWeeks(const Career& c);
std::vector<std::string> fixtures(const Career& c);
std::vector<std::string> results(const Career& c);
void finishSeason(Career& career, Team* first = nullptr, Team* runnerUp = nullptr);
void honour(Career& career,const std::string& competition,const std::string& club,const std::string& detail);

template<class CareerType>
auto participants(CareerType& c) {
    std::vector<decltype(c.findTeamByName(std::string{}))> alive;
    for (const auto& name : c.cupRemainingTeams) {
        auto* team = c.findTeamByName(name);
        if (team && (c.cups.national || team->division == c.activeDivision)) alive.push_back(team);
    }
    return alive;
}

inline int pairs(const Career& c) {
    const int size=static_cast<int>(c.cupRemainingTeams.size());
    if (officialNational(c) && c.cupRound < 6) return 16;
    return c.cups.national ? size/2 : size/2;
}

inline bool inRound(const Career& c,const Team* club) {
    if (!club || !c.cupActive) return false;
    const auto& draw=c.cupRemainingTeams;
    for (int i=0;i<pairs(c)*2;++i) if (draw[i]==club->name) return true;
    return false;
}

inline bool busyWeek(const Career& c,const Team* club) {
    if (!club || footballito_calendar::isPreseason(c)) return false;
    if (domestic::busy(c,*club,c.currentWeek)) return true;
    if (scheduled(c) && inRound(c,club)) return true;
    if (c.cups.playedWeek!=c.currentWeek) return false;
    for (auto it=c.worldMatchHistory.rbegin();it!=c.worldMatchHistory.rend();++it) {
        if (it->season!=c.currentSeason || it->week!=c.currentWeek) break;
        if ((it->competition=="Copa Chile" || it->competition=="Copa") &&
            (it->homeTeam==club->name || it->awayTeam==club->name)) return true;
    }
    return false;
}

inline const Team* opponent(const Career& c, bool revealedOnly = false) {
    if (!c.myTeam || !c.cupActive) return nullptr;
    if (officialNational(c) && c.cupRound<6) {
        for (const auto& [home,away]:nationalFixtures(c,c.cupRound+1)) {
            if (home==c.myTeam->name) return c.findTeamByName(away);
            if (away==c.myTeam->name) return c.findTeamByName(home);
        }
        return nullptr;
    }
    const auto teams=participants(c);
    for (int i=0; i<2*pairs(c) && i+1<static_cast<int>(teams.size()); i+=2) {
        if (revealedOnly && c.cups.national && i>=c.cups.drawn*2) break;
        if (teams[i]==c.myTeam) return teams[i+1];
        if (teams[i+1]==c.myTeam) return teams[i];
    }
    return nullptr;
}

inline const Team* opponentToday(const Career& c) {
    return today(c) ? opponent(c) : nullptr;
}

} // namespace season_cup
