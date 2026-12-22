#pragma once
#include "engine/models.h"
#include "simulation/participant_ratings.h"
#include "simulation/match_orders.h"
#include "utils/utils.h"

namespace match_advice {

struct Suggestion {
    int outgoing = -1, incoming = -1;
    int energy = -1, fresh = -1;
    bool booked = false;
    std::string name, replacement;
};

inline Suggestion recommend(const Team& club, const std::vector<int>& xi, const std::vector<int>& bench,
                           const std::vector<int>& ignored, const std::vector<MatchEnergyFrame>& history,
                           player_rating_system::ParticipantRatings& ratings, const std::vector<std::string>& names,
                           bool away, int minute) {
    Suggestion best;
    int priority = -1;
    const auto valid = [&](int i) { return i >= 0 && i < static_cast<int>(club.players.size()); };
    for (int i : xi) {
        if (!valid(i) || match_orders::contains(ignored,i)) continue;
        const int energy = matchEnergyAt(history,away,i,minute);
        const bool booked = ratings.forPlayer(club.name,names,i,minute,false).yellowCards > 0;
        if (!booked && (energy < 0 || energy >= 65)) continue;
        const auto& starter = club.players[i];
        int sub = -1, fresh = -1, high = -1;
        for (int j : bench) {
            if (!valid(j) || match_orders::contains(xi,j)) continue;
            const auto& reserve = club.players[j];
            if (reserve.injured || reserve.matchesSuspended > 0 ||
                normalizePosition(reserve.position) != normalizePosition(starter.position)) continue;
            const int available = matchEnergyAt(history,away,j,minute);
            if (available < 60 || (!booked && available < energy+10)) continue;
            const int score = reserve.skill*2 + available;
            if (score > high) { high=score; sub=j; fresh=available; }
        }
        const int risk = (booked ? 32 : 0) + (energy < 0 ? 0 : std::max(0,75-energy)) + (sub>=0 ? 15 : 0);
        if (risk > priority) {
            best = {i,sub,energy,fresh,booked,starter.name,sub>=0 ? club.players[sub].name : ""};
            priority = risk;
        }
    }
    return best;
}
} // namespace match_advice
