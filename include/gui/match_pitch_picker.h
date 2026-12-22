#pragma once

#include <array>

namespace gui_win32 {

// Las coordenadas pertenecen al último cuadro pintado. La selección pertenece
// al futbolista, aunque se mueva o un suplente ocupe su puesto.
struct PitchPicker {
    struct Marker {
        int x = 0, y = 0, roster = -1;
    };
    std::array<Marker,22> markers{};
    int hitRadius = 0;
    int team = -1, player = -1;

    void beginFrame(int radius) {
        markers.fill({});
        hitRadius = radius;
    }

    int at(int x, int y) const {
        int nearest = -1, best = hitRadius * hitRadius;
        for (int i = 0; i < 22; ++i) {
            const auto& m = markers[i];
            if (m.roster < 0) continue;
            const int dx = m.x-x, dy = m.y-y;
            if (dx < -hitRadius || dx > hitRadius || dy < -hitRadius || dy > hitRadius) continue;
            const int distance = dx*dx + dy*dy;
            if (distance <= best) {
                best = distance;
                nearest = i;
            }
        }
        return nearest;
    }

    void clear() { team = player = -1; }

    void click(int x, int y) {
        const int i = at(x,y);
        if (i < 0 || (team == i/11 && player == markers[i].roster)) {
            clear();
            return;
        }
        team = i/11;
        player = markers[i].roster;
    }

    int selectedMarker() {
        if (team < 0) return -1;
        for (int i = team*11; i < team*11+11; ++i)
            if (markers[i].roster == player) return i;
        clear();
        return -1;
    }
};

} // namespace gui_win32
