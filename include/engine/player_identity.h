#pragma once
#include <string>
#include <vector>

struct Player;
class Team;

namespace player_identity {
bool available(const Team& team, const Player& player, int number);
int nextNumber(const Team& team);
void registerClub(Player& player, const std::string& club, int season);
void readProfile(Player& player, const std::string& raw, const std::string& number, const std::string& nation);
void reserveNumbers(Team& team, const std::vector<int>& requested);
std::string positionCode(const std::string& raw);
std::string positionName(const std::string& code);
std::string broadPosition(const std::string& code);
std::vector<std::string> choices(const std::string& broad = {});
std::string country(const std::string& raw);
std::string history(const Player& player);
bool edit(Team& team, Player& player, int number, const std::string& primary,
          const std::vector<std::string>& secondary);
int kicker(const Team& team, const std::vector<int>& lineup, const std::string& preferred);
}
