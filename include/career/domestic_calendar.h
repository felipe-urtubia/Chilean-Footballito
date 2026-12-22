#pragma once

#include "engine/models.h"

namespace domestic {
inline constexpr int superKickoff = 19*60;
inline constexpr const char* superName = "Supercopa de Chile";
inline constexpr const char* leagueName = "Copa de la Liga";

struct Match {
    std::string home, away, stage;
    int round = 0, january = 0, week = 0;
    bool involves(const std::string& club) const { return home==club || away==club; }
    bool neutral() const { return january || round==9; }
};

struct Standing {
    int seed = 0, games = 0, points = 0, wins = 0, gf = 0, ga = 0, away = 0;
};

void initialize(Career& c);
void qualify(Career& c,Team* first,Team* second);
std::string venue(const Career& c);
Match superMatch(const Career& c,int round);
std::vector<Standing> table(const Career& c,int group);
std::vector<Match> leagueMatches(const Career& c,int round);
std::vector<Match> upcoming(const Career& c,const Team& team);
const Team* opponentToday(const Career& c);
bool busy(const Career& c,const Team& team,int week);
void playToday(Career& c);
std::vector<std::string> state(const Career& c);
bool restore(Career& c,const std::vector<std::string>& fields);
} // namespace domestic
