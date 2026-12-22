#pragma once
#include "engine/formations.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <vector>

namespace match_formation {

// Mismo orden de puestos que en Tácticas, desde el arquero hasta el último punta.
using formations::Scheme;
using formations::schemes;

inline Scheme schemeFor(std::string_view name) {
    if (const auto* scheme = formations::findScheme(name)) return *scheme;
    return schemes[0];
}

enum class Role { Keeper, Defender, Midfielder, Forward };
struct Point { double x = 0.5, y = 0.5; };

struct Lineup {
    Scheme scheme = schemes[0];
    std::array<int, 11> roster{0,1,2,3,4,5,6,7,8,9,10};

    void setStarters(const std::vector<int>& starters) {
        roster.fill(-1);
        std::copy_n(starters.begin(), std::min(roster.size(), starters.size()), roster.begin());
    }

    void replace(int outgoing, int incoming) {
        if (outgoing < 0) return;
        auto pos = std::find(roster.begin(), roster.end(), outgoing);
        if (pos != roster.end()) *pos = incoming;
    }

    bool present(int slot) const { return roster[slot] >= 0; }
    int slotFor(int index) const {
        if (index < 0) return -1;
        const auto it = std::find(roster.begin(), roster.end(), index);
        return it == roster.end() ? -1 : static_cast<int>(it - roster.begin());
    }
    std::array<unsigned char, 99> numbers{};
    void setNumbers(const std::vector<int>& shirts) {
        numbers.fill(0);
        for (size_t i=0; i<shirts.size() && i<numbers.size(); ++i)
            if (shirts[i]>=1 && shirts[i]<=99) numbers[i]=static_cast<unsigned char>(shirts[i]);
    }
    int shirt(int slot) const {
        const int index = roster[slot];
        if (index < 0) return 0;
        if (index < static_cast<int>(numbers.size()) && numbers[index]) return numbers[index];
        return std::min(98, index) + 1;
    }

    Role role(int slot) const {
        if (slot == 0) return Role::Keeper;
        if (slot <= scheme.defenders) return Role::Defender;
        if (slot <= scheme.defenders + scheme.midfielders) return Role::Midfielder;
        return Role::Forward;
    }

    Point position(int slot, bool away, bool secondHalf) const {
        // Los laterales y extremos se abren. Los dos puntas juegan más juntos.
        const auto line = [](int i, int count, double depth, double spread) -> Point {
            const double lane = 2.0 * i / (count - 1) - 1.0;
            return {depth, 0.5 + spread * lane};
        };
        Point p{0.065, 0.5};
        switch (role(slot)) {
            case Role::Keeper: break;
            case Role::Defender:
                p = line(slot - 1, scheme.defenders, 0.225, scheme.defenders == 3 ? 0.26 : 0.36);
                if (scheme.defenders == 5 && (slot == 1 || slot == 5)) p.x += 0.055;
                break;
            case Role::Midfielder:
                p = line(slot - scheme.defenders - 1, scheme.midfielders, 0.415,
                         scheme.midfielders == 3 ? 0.25 : 0.36);
                break;
            case Role::Forward:
                p = line(slot - (11 - scheme.forwards), scheme.forwards, 0.645,
                         scheme.forwards == 2 ? 0.15 : 0.31);
                if (scheme.forwards == 3 && slot == 9) p.x += 0.035;
                break;
        }
        if (away != secondHalf) p.x = 1.0 - p.x;
        return p;
    }

    // Priorizar la línea y el costado de la jugada. Si quedó vacía, buscar apoyo.
    int nearest(Role preferred, double y, int exclude = -1) const {
        int best = -1;
        double distance = 3.0;
        for (int slot = 1; slot <= 10; ++slot) {
            if (!present(slot) || slot == exclude) continue;
            const double d = std::abs(position(slot, false, false).y - y) +
                             (role(slot) == preferred ? 0.0 : 1.0);
            if (d < distance) { best = slot; distance = d; }
        }
        return best;
    }
};

using Teams = std::array<Lineup, 2>;
inline constexpr Teams defaultTeams{};

template<class Actions>
inline void applyChanges(Teams& teams, const Actions& events, int visibleMinute) {
    for (const auto& event : events) {
        if (event.minute < visibleMinute && !event.newFormation.empty()) {
            if (const auto* scheme = formations::findScheme(event.newFormation))
                teams[event.away].scheme = *scheme;
        }
        if (event.playerOutIndex >= 0 && event.minute <= visibleMinute)
            teams[event.away].replace(event.playerOutIndex, event.playerInIndex);
    }
}

} // namespace match_formation
