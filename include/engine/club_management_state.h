#pragma once
#include <array>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace club_management {

struct Relationship {
    int trust = 50;
    int lastTalk = 0;
    int benched = 0;
    bool request = false;
    int remaining = 0;
    int starts = 0;
    int fulfilled = 0, broken = 0;
};

struct Coach {
    int xp = 0;
    std::array<int,3> skills{};
    std::string before, after;
    std::map<std::pair<std::string,std::string>,Relationship> relationships;
};

struct Ground {
    std::string name;
    int baseCapacity = 0;
    int pricing = 1;
    int attendance = 0, capacity = 0, season = 0, week = 0;
    long long revenue = 0, pending = 0;
    std::string date, opponent;
};

struct Club {
    Ground ground;
    std::map<std::string,int> scorers;
    std::vector<std::string> titles;
};

struct Candidate {
    std::string division, club, name;
    int games = 0, goals = 0, assists = 0, saves = 0, cleanSheets = 0;
    int points = 0, difference = 0, figures = 0;
    bool coach = false, keeper = false, youth = false;
};

struct Award {
    int period = 0;
    int category = 0;
    std::string division, club, name, reason;
};

struct State {
    std::map<int,Coach> coaches;
    std::map<std::string,Club> clubs;
    int period = 0;
    std::map<std::pair<std::string,std::string>,Candidate> nominees;
    std::vector<Award> awards;
};

} // namespace club_management
