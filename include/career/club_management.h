#pragma once
#include "career/app_services.h"

namespace club_management {

struct Gate { int capacity, attendance, price; long long income; };
enum class Topic { Encourage, Promise, Compete };
enum class Answer { Confidence, Caution, Challenge };
enum class PressOutcome { Unknown, Victory, Draw, Defeat };

const Coach& coach(const Career& career);
const Club& club(const Career& career, const Team& team);
const Relationship& relationship(const Career& career, const Player& player);
int availablePoints(const Coach& profile);
int dateKey(const Career& career);
Gate estimate(const Career& career, const Team& home, const Team* away = nullptr, int previewPrice = -1);
long long expansionCost(const Team& team);
std::pair<std::string,long long> staffProposal(const Team& team);
std::string stadiumName(const Career& career, const Team& team);
ServiceResult configureStadium(Career& career, std::string name, int pricing);
ServiceResult improve(Career& career, int skill);
ServiceResult talk(Career& career, int index, Topic topic);
bool pressAvailable(const Career& career, bool post);
PressOutcome pressOutcome(const Career& career);
ServiceResult press(Career& career, bool post, Answer answer);
void record(Career& career, const Team& home, const Team& away, const MatchResult& result,
            const WorldMatchRecord& world);
void closeMonth(Career& career);
void champion(Career& career,const std::string& team,const std::string& competition);
std::vector<std::string> history(const Career& career);
std::vector<std::string> saveRows(const State& state);
bool readRow(State& state, const std::string& row);

} // namespace club_management
