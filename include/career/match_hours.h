#pragma once
#include <string>

namespace footballito_calendar {

// Reproducible incluso en partidas anteriores, sin consumir el azar del motor.
inline int kickoff(int season, int week, const std::string& home) {
    if (week<0) return 18*60; // Intervalos completos de 72 horas entre amistosos.
    constexpr int slots[] = {720, 930, 1080, 1230};
    unsigned value = 0;
    for (unsigned char c : home) value = value * 31u + c;
    return slots[((value ^ (value >> 8)) + unsigned(week) + unsigned(season)) % 4u];
}

inline std::string hourLabel(int minutes) {
    return std::to_string(minutes / 60) + (minutes % 60 == 30 ? ":30" : ":00");
}
} // namespace footballito_calendar
