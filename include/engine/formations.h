#pragma once

#include <string_view>

namespace formations {

struct Scheme {
    const char* name;
    int defenders, midfielders, forwards;
};

inline constexpr Scheme schemes[] = {
    {"4-4-2", 4, 4, 2}, {"4-3-3", 4, 3, 3}, {"3-5-2", 3, 5, 2},
    {"5-3-2", 5, 3, 2}, {"3-4-3", 3, 4, 3}
};

inline const Scheme* findScheme(std::string_view name) {
    for (const auto& scheme : schemes) {
        if (name == scheme.name) return &scheme;
    }
    return nullptr;
}

} // namespace formations
