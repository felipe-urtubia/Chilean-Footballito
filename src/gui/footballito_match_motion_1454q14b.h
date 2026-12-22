#pragma once
// FOOTBALLITO_MOTION_1454Q14B
// Visualizacion estimada. No modifica el estado de los equipos ni el motor.
#include <algorithm>
#include "gui/match_formation.h"

namespace footballito_match_motion_1454q14b {
inline double clamp01(double v) {
    return std::max(0.0, std::min(1.0, v));
}
inline double insidePitch(double v) {
    return std::max(0.035, std::min(0.965, v));
}
inline bool isBallEvent(int type) {
    return type == 1 || type == 2 || type == 3 || type == 4 ||
           type == 5 || type == 7 || type == 9;
}
// team 0 = local, team 1 = visitante, slot 0 = portero.
// Se conserva la alineacion base existente: solo se aplican desplazamientos
// pequenos y graduales hacia la zona del evento que muestra el reloj visual.
inline void reactToVisibleEvent(
    int team, match_formation::Role position, int eventType, int eventZone,
    bool eventAway, bool secondHalf, double elapsedFrames,
    double& x, double& y) {
    if (!isBallEvent(eventType) || team < 0 || team > 1 ||
        position == match_formation::Role::Keeper || eventZone < 1 || eventZone > 9) return;

    const int col = (eventZone - 1) / 3;
    const int row = (eventZone - 1) % 3;
    const double thirds[3] = {0.24, 0.51, 0.78};
    const double lanes[3] = {0.23, 0.50, 0.77};
    const bool attackRight = (eventAway == secondHalf);
    const double targetX = attackRight ? thirds[col] : 1.0 - thirds[col];
    const double targetY = lanes[row];

    const double f = clamp01(static_cast<double>(elapsedFrames) / 22.0);
    const double eased = f * f * (3.0 - 2.0 * f);
    const bool ownAttack = team == (eventAway ? 1 : 0);
    // Los defensores mantienen estructura. Los mediocampistas y puntas
    // reaccionan mas, pero no son arrastrados todos hacia el mismo punto.
    const bool defender = position == match_formation::Role::Defender;
    const double role = defender ? 0.075 : (position == match_formation::Role::Midfielder ? 0.16 : 0.23);
    const double strength = role * (ownAttack ? 1.0 : 0.63) * eased;
    const double laneWeight = defender ? 0.22 : 0.40;
    x = insidePitch(x + (targetX - x) * strength);
    y = insidePitch(y + (targetY - y) * strength * laneWeight);
}
}  // namespace footballito_match_motion_1454q14b
