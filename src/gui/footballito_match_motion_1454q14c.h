#pragma once
// FOOTBALLITO_SMOOTH_1454Q14C
// Estado visual por fotograma de los 22 futbolistas. No tiene dependencias Win32
// ni acceso al motor, partidas, tacticas o resultados.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace footballito_match_motion_1454q14c {
struct Point {
    double x = 0.0;
    double y = 0.0;
};
struct MotionState {
    std::array<Point, 22> current{};
    std::string home;
    std::string away;
    int frame = -1;
    int minute = -1;
    bool secondHalf = false;
    bool halftime = false;
};

// El destino puede cambiar de golpe al cambiar una incidencia. El dibujo no:
// se usa siempre la ultima posicion mostrada y se limita su desplazamiento.
// Se calcula una sola vez por fotograma de la GUI, incluso si Windows repinta.
inline void advance(
    MotionState& state,
    const std::array<Point, 22>& targets,
    int frame, int minute,
    const std::string& home, const std::string& away,
    bool halftime, bool secondHalf) {
    const bool reset = state.frame < 0 || frame < state.frame ||
        minute < state.minute || home != state.home || away != state.away ||
        secondHalf != state.secondHalf;
    if (reset) {
        state.current = targets;
    } else if (frame > state.frame) {
        // A 1x son unos 100 ms por fotograma; acotar el paso cuando la GUI
        // salta varios fotogramas impide teletransportaciones a 2x/4x.
        const int steps = std::min(2, std::max(1, frame - state.frame));
        const double attraction = 1.0 - std::pow(0.76, steps);
        const double maxStep = (halftime ? 0.055 : 0.032) * steps;
        for (std::size_t i = 0; i < state.current.size(); ++i) {
            double dx = (targets[i].x - state.current[i].x) * attraction;
            double dy = (targets[i].y - state.current[i].y) * attraction;
            const double distance = std::sqrt(dx * dx + dy * dy);
            if (distance > maxStep && distance > 0.0) {
                const double scale = maxStep / distance;
                dx *= scale;
                dy *= scale;
            }
            state.current[i].x += dx;
            state.current[i].y += dy;
            // Durante el descanso se permite la salida por el tunel.
            state.current[i].x = std::max(0.0, std::min(1.0, state.current[i].x));
            state.current[i].y = std::max(0.0, std::min(1.1, state.current[i].y));
        }
    }
    state.frame = frame;
    state.minute = minute;
    state.home = home;
    state.away = away;
    state.halftime = halftime;
    state.secondHalf = secondHalf;
}
}  // namespace footballito_match_motion_1454q14c
