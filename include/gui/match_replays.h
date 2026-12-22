#pragma once

#include "gui/match_action.h"
#include "gui/match_formation.h"
#include "simulation/match_types.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace match_replays {

using Action = gui_win32::VisualMatchAction2D;
constexpr int goal = 3, miss = 4, save = 5;

struct Play {
    Action shot;
    match_formation::Teams teams;
};

struct Album {
    std::array<std::string,2> clubs;
    std::array<std::vector<std::string>,2> players;
    std::vector<Play> plays;

    std::string name(bool away, int index) const {
        const auto& squad = players[away];
        return index >= 0 && index < static_cast<int>(squad.size()) ? squad[index] : "";
    }

    std::string shooter(const Play& play) const {
        const auto& shot = play.shot;
        if (!shot.scorer.empty()) return shot.scorer;
        return name(shot.away,shot.shooterIndex);
    }
};

// Recorrer las acciones en el orden del motor, incluidos los cambios entre dos
// remates del mismo minuto. El visor ya unió cada intento con su desenlace.
inline Album collect(const std::string& home, const std::string& away,
                     const MatchStartingLineup& local, const MatchStartingLineup& visitor,
                     const std::vector<Action>& actions) {
    Album album;
    if (local.starters.empty() || visitor.starters.empty()) return album;
    album.clubs = {home,away};
    match_formation::Teams teams;
    for (int i=0; i<2; ++i) {
        const auto& line = i ? visitor : local;
        teams[i].scheme = match_formation::schemeFor(line.formation);
        teams[i].setStarters(line.starters);
        teams[i].setNumbers(line.shirtNumbers);
        album.players[i] = line.playerNames;
    }
    for (const auto& action : actions) {
        auto& side = teams[action.away];
        if (action.playerOutIndex >= 0) side.replace(action.playerOutIndex,action.playerInIndex);
        if (const auto* scheme = formations::findScheme(action.newFormation)) side.scheme = *scheme;
        if (action.type != goal && action.type != save && action.type != miss) continue;
        if (action.minute < 1 || action.minute > 90 || action.zone < 1 || action.zone > 9) continue;
        album.plays.push_back({action,teams});
    }
    return album;
}

enum class Filter { All, Goals, Saves };

struct Player {
    static constexpr int duration = 3500;
    std::vector<int> indices;
    int selected = 0;
    Filter filter = Filter::All;
    bool paused = false, slow = false;
    double elapsed = 0;

    bool select(int index) {
        if (index < 0 || index >= static_cast<int>(indices.size())) return false;
        selected = index;
        elapsed = 0;
        paused = false;
        return true;
    }

    bool show(const Album& album, Filter choice) {
        std::vector<int> matches;
        for (size_t i=0; i<album.plays.size(); ++i) {
            const auto type = album.plays[i].shot.type;
            if (choice == Filter::All || (choice == Filter::Goals && type == goal) ||
                (choice == Filter::Saves && type == save)) matches.push_back(static_cast<int>(i));
        }
        if (matches.empty()) return false;
        indices = std::move(matches);
        filter = choice;
        return select(0);
    }

    void tick(unsigned ms) {
        if (paused) return;
        elapsed = std::min<double>(duration,elapsed + (slow ? .5 : 1.)*ms);
        if (elapsed >= duration) paused = true;
    }

    void toggle() {
        if (elapsed >= duration) select(selected);
        else paused = !paused;
    }
};

} // namespace match_replays
