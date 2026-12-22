#pragma once

#include "simulation/player_rating_system.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace player_rating_system {

// La simulación publica tramos completos. El visor solo puede puntuar acciones
// ya presentadas, incluidas las que no producen una animación de la pelota.
class ParticipantRatings {
    std::vector<MatchEvent> events;
    player_rating_system::PlayerLiveRating cached;
    int lastMinute = -1, lastPlayer = -1;

public:
    static int actor(const MatchEvent& e) {
        switch (e.type) {
            case MatchEventType::Shot:
            case MatchEventType::BigChance:
            case MatchEventType::Goal:
            case MatchEventType::Miss: return e.shooterIndex;
            case MatchEventType::Substitution: return e.playerInIndex;
            case MatchEventType::Injury:
            case MatchEventType::RedCard: return e.playerOutIndex;
            default: return -1; // En una atajada el rematador pertenece al otro equipo.
        }
    }

    void update(std::vector<MatchEvent> snapshot) {
        events = std::move(snapshot);
        lastPlayer = -1;
    }

    const player_rating_system::PlayerLiveRating& forPlayer(
        const std::string& club, const std::vector<std::string>& names,
        int player, int minute, bool replaying) {
        const int through = replaying ? minute-1 : minute;
        if (player < 0 || player >= static_cast<int>(names.size()) || names[player].empty()) {
            lastPlayer = -1;
            cached = {};
            return cached;
        }
        const auto& name = names[player];
        if (lastMinute == through && lastPlayer == player &&
            cached.teamName == club && cached.playerName == name) return cached;

        player_rating_system::LiveRatings ratings;
        const bool unique = std::count(names.begin(),names.end(),name) == 1;
        for (const auto& event : events) {
            if (event.minute > through || event.teamName != club || event.playerName != name) continue;
            const int index = actor(event);
            if (index >= 0 ? index != player : !unique) continue;
            ratings.applyEvent(event);
        }
        cached = {};
        if (!ratings.empty()) cached = ratings.topPlayers(1).front();
        cached.teamName = club;
        cached.playerName = name;
        lastMinute = through;
        lastPlayer = player;
        return cached;
    }
};

} // namespace player_rating_system
