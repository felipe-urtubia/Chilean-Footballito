#pragma once
#include "gui/match_action.h"
#include "simulation/match_types.h"
// FOOTBALLITO_PLAYBACK_1454Q14D4
// FOOTBALLITO_QUEUE_1454Q14E3
// Presentacion visual; no simula ni modifica incidencias o resultados.
#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace footballito_match_playback_1454q14d4 {
constexpr int kFramesPerSequence = 48;
constexpr int kMaxLagMinutes = 3;
constexpr std::size_t kMaxQueuedClips = 8;
using Clip = gui_win32::VisualMatchAction2D;
struct Presented {
    bool active = false;
    Clip clip{};
    int elapsed = 0;
};
struct Controller {
    std::vector<Clip> pending;
    std::map<std::string, unsigned int> seenOccurrences;
    Clip activeClip{};
    Clip lastGoal{};
    int goalFrame = -1;
    double goalAgeMs = 0;
    bool active = false;
    int startFrame = -1;
    int lastFrame = -1;
    int lastMinute = -1;
    std::size_t minuteLoad = 0;
    int lastStartedMinute = -1;
    int lastPresentedElapsed = 0;
    int activeLength = kFramesPerSequence; // FOOTBALLITO_LAG_1454Q14E4
    double visualProgress = 0.0; // FOOTBALLITO_DYNAMIC_1454Q14F27
    int progressFrame = -1;
    bool lastHalftime = false;
    std::string home;
    std::string away;
};
inline bool hasSequence(int type) {
    return type == 1 || type == 2 || type == 3 || type == 4 ||
           type == 5 || type == 7 || type == 9;
}

// El motor guarda la atajada a nombre del portero. La vista necesita el
// sentido del ataque y una sola secuencia para el remate y su resolución.
inline void appendAction(std::vector<Clip>& actions, Clip action) {
    if (action.type == 5) action.away = !action.away;
    if (!actions.empty() && action.type >= 3 && action.type <= 5) {
        auto& shot = actions.back();
        if ((shot.type == 1 || shot.type == 2) && shot.minute == action.minute && shot.addedMinute == action.addedMinute &&
            shot.away == action.away && shot.zone == action.zone) {
            shot.type = action.type;
            shot.scorer = action.scorer;
            shot.keeper = action.keeper;
            if (action.shooterIndex >= 0) shot.shooterIndex = action.shooterIndex;
            if (action.assisterIndex >= 0) shot.assisterIndex = action.assisterIndex;
            return;
        }
    }
    actions.push_back(action);
}

inline void appendEvent(std::vector<Clip>& actions, const MatchEvent& event, const std::string& awayTeam) {
    Clip action;
    switch (event.type) {
        case MatchEventType::Shot: action.type=1; break;
        case MatchEventType::BigChance: action.type=2; break;
        case MatchEventType::Goal: action.type=3; action.scorer=event.playerName; break;
        case MatchEventType::Miss: action.type=4; break;
        case MatchEventType::Save: action.type=5; action.keeper=event.playerName; break;
        case MatchEventType::Foul: action.type=6; break;
        case MatchEventType::Corner: action.type=7; break;
        case MatchEventType::Offside: action.type=8; break;
        case MatchEventType::Counterattack: action.type=9; break;
        case MatchEventType::Substitution: action.type=10; break;
        case MatchEventType::RedCard: action.type=11; break;
        case MatchEventType::YellowCard: action.type=12; break;
        case MatchEventType::Injury: action.type=13; break;
        case MatchEventType::TacticalChange: action.type=14; break;
        default: return;
    }
    action.minute = event.minute;
    action.addedMinute = event.addedMinute;
    action.zone = static_cast<int>(event.zone);
    action.away = !awayTeam.empty() && event.teamName == awayTeam;
    action.playerOutIndex = event.playerOutIndex;
    action.playerInIndex = event.playerInIndex;
    action.shooterIndex = event.shooterIndex;
    action.assisterIndex = event.assisterIndex;
    action.newFormation = event.newFormation;
    appendAction(actions,action);
}

// Interpolar solo dentro de la jugada ya autorizada por la cola. Una fase
// pendiente y el último fotograma siempre dependen del reloj de reproducción.
inline double sampleElapsed(const Controller& state, double fraction) {
    const int elapsed = state.lastPresentedElapsed;
    if (elapsed >= kFramesPerSequence - 1 || !state.active) return elapsed;
    const double rate = double(kFramesPerSequence - 1) / std::max(1, state.activeLength - 1);
    const double limit = std::min(47.0, (elapsed / 12 + 1) * 12.0 - 0.001);
    return std::clamp(state.visualProgress + rate * fraction, double(elapsed), limit);
}

inline void tick(int& frame, double& fraction, int elapsedMs, int interval, int speed) {
    // Limitar el salto al recuperar el foco o al mover la ventana.
    const double ticks = std::clamp(double(elapsedMs) / std::max(1, interval), 0.0, 2.0);
    fraction += ticks * std::clamp(speed, 1, 4);
    const int whole = static_cast<int>(fraction);
    frame += whole;
    fraction -= whole;
}
inline void reset(Controller& s) { s = Controller{}; }
inline std::string clipKey(const Clip& c) {
    return std::to_string(c.minute) + "+" + std::to_string(c.addedMinute) + ":" + std::to_string(c.type) + ":" +
           std::to_string(c.zone) + ":" + (c.away ? "1" : "0");
}
// FOOTBALLITO_LAG_1454Q14E4 - recuperar la cola sin cortar el clip actual.
// Q14F: sin retraso 48/28/16; si desfase 1/2/3/4+ = 32/30/28/24 max.
// Q14F27: recalcular ritmo en cada avance; progreso monotono y cuatro fases.
inline int clipLengthForSpeed(int speed, int lagMinutes = 0) {
    const int base = speed >= 4 ? 16 : (speed >= 2 ? 28 : kFramesPerSequence);
    if (lagMinutes >= 4) return std::min(base, 24);
    if (lagMinutes >= 3) return std::min(base, 28);
    if (lagMinutes >= 2) return std::min(base, 30);
    if (lagMinutes >= 1) return std::min(base, 32);
    return base;
}
// Un minuto rapido dura 1000 ms, uno normal 3300 ms. Mantener unas
// 33 actualizaciones virtuales por minuto, sin acelerar el reloj del motor.
inline int frameIntervalMs(int minuteDelayMs) {
    return std::clamp(minuteDelayMs / 33, 1, 100);
}

// Reservar unas actualizaciones para el marcador. El reparto se mantiene
// hasta la ultima jugada del minuto, aunque la cola se vaya vaciando.
inline int clipLengthForLoad(int speed, int lagMinutes, std::size_t queued) {
    const int count = 1 + static_cast<int>(std::min(queued, kMaxQueuedClips));
    const int budget = lagMinutes > 0 ? 12 : 28;
    return std::max(4, std::min(clipLengthForSpeed(speed, lagMinutes), budget / count));
}

// Una misma incidencia conserva su identidad aunque cambie el orden de los
// snapshots. Incidencias indistinguibles usan ordinal dentro del snapshot.
// Sin identificadores permanentes del motor se prioriza no repetir escenas.
inline Presented update(Controller& state, const std::vector<Clip>& events,
                        int shownMinute, int animationFrame,
                        const std::string& homeTeam, const std::string& awayTeam,
                        bool halftime, int playbackSpeed = 1, int intervalMs = 100) {
    const bool anotherMatch = state.lastFrame >= 0 &&
        (animationFrame < state.lastFrame || shownMinute < state.lastMinute ||
         homeTeam != state.home || awayTeam != state.away);
    if (anotherMatch) reset(state);
    if (state.goalFrame >= 0)
        state.goalAgeMs += (animationFrame - state.lastFrame) * double(std::max(1, intervalMs)) /
                           std::clamp(playbackSpeed, 1, 4);
    const bool entersSecondHalf = state.lastFrame >= 0 &&
        state.lastMinute <= 45 && shownMinute > 45;

    // Limpieza de vestuarios y cambio de campo; nunca repetir escenas viejas.
    if (halftime || entersSecondHalf) {
        state.goalFrame = -1;
        state.pending.clear();
        state.active = false;
        state.lastPresentedElapsed = 0;
        if (entersSecondHalf) state.lastStartedMinute = std::max(45, state.lastStartedMinute);
    }
    if (state.lastMinute != shownMinute || halftime) state.minuteLoad = 0;
    // Escanear los snapshots enteros; NO reiniciar al reducirse su tamano.
    // Una clave es minuto/tipo/zona/equipo + ordinal dentro del snapshot.
    std::map<std::string, unsigned int> countThisSnapshot;
    for (const auto& clip : events) {
        if (clip.minute < 1 || clip.minute > shownMinute ||
            !hasSequence(clip.type) || clip.zone < 1 || clip.zone > 9) continue;
        const std::string key = clipKey(clip);
        const unsigned int occurrence = ++countThisSnapshot[key];
        unsigned int& previouslySeen = state.seenOccurrences[key];
        if (occurrence <= previouslySeen) continue;
        previouslySeen = occurrence;
        // No encolar escenas de la primera parte en vestuarios/segunda parte.
        if (halftime || (shownMinute > 45 && clip.minute <= 45)) continue;
        // Mantener cerca la reproduccion del reloj simulado.
        if (shownMinute - clip.minute > kMaxLagMinutes ||
            clip.minute < state.lastStartedMinute) continue;
        state.pending.push_back(clip);
    }
    if (!halftime) {
        const int earliestMinute = shownMinute - kMaxLagMinutes;
        state.pending.erase(std::remove_if(state.pending.begin(), state.pending.end(),
            [&](const Clip& c) {
                return c.minute < earliestMinute || c.minute < state.lastStartedMinute ||
                       (shownMinute > 45 && c.minute <= 45);
            }), state.pending.end());
        std::stable_sort(state.pending.begin(), state.pending.end(),
            [](const Clip& a, const Clip& b) { return a.minute < b.minute; });
        // Eliminar las escenas pendientes mas antiguas en atasco; NUNCA tocar
        // una escena que ya este a mitad de reproduccion.
        if (state.pending.size() > kMaxQueuedClips) {
            state.pending.erase(state.pending.begin(),
                state.pending.begin() + (state.pending.size() - kMaxQueuedClips));
        }
        // No cerrar hasta que el desenlace ya se haya presentado al menos una vez.
        if (state.active &&
            state.lastPresentedElapsed >= kFramesPerSequence - 1 &&
            animationFrame > state.progressFrame) {
            state.active = false;
            state.lastPresentedElapsed = 0;
            state.visualProgress = 0.0;
        }
        state.minuteLoad = std::max(state.minuteLoad, state.pending.size() + (state.active ? 1u : 0u));
        if (!state.active && !state.pending.empty()) {
            state.activeClip = state.pending.front();
            state.pending.erase(state.pending.begin());
            state.startFrame = animationFrame;
            state.progressFrame = animationFrame;
            state.visualProgress = 0.0;
            state.activeLength = kFramesPerSequence;
            state.active = true;
            state.lastPresentedElapsed = 0;
            state.lastStartedMinute = std::max(state.lastStartedMinute, state.activeClip.minute);
        }
    }
    Presented out;
    if (state.active && !halftime) {
        out.active = true;
        out.clip = state.activeClip;
        // El tiempo del reloj puede aumentar MIENTRAS el clip esta activo.
        // Acelerar solo su progreso visual; nunca tocar incidencias del motor.
        state.activeLength = std::min(state.activeLength, clipLengthForLoad(playbackSpeed,
            std::max(0, shownMinute - state.activeClip.minute), state.minuteLoad - 1));
        const int deltaFrames = std::max(0, animationFrame - state.progressFrame);
        if (deltaFrames > 0) {
            state.visualProgress = std::min(static_cast<double>(kFramesPerSequence - 1),
                state.visualProgress +
                static_cast<double>(deltaFrames) * (kFramesPerSequence - 1) /
                static_cast<double>(std::max(1, state.activeLength - 1)));
            state.progressFrame = animationFrame;
            int target = static_cast<int>(state.visualProgress);
            const int currentPhase = std::min(3, state.lastPresentedElapsed / 12);
            // Nunca saltar mas de una fase en una actualizacion: 0,1,2,3.
            if (target / 12 > currentPhase + 1)
                target = (currentPhase + 1) * 12;
            state.lastPresentedElapsed = std::max(state.lastPresentedElapsed, target);
        }
        out.elapsed = state.lastPresentedElapsed;
        // El balón cruza la línea en el cuadro 42. El rótulo puede durar más que el clip.
        if (out.clip.type == 3 && out.elapsed >= 42 && state.goalFrame < state.startFrame) {
            state.lastGoal = out.clip;
            state.goalFrame = animationFrame;
            state.goalAgeMs = 0;
        }
    }
    state.lastFrame = animationFrame;
    state.lastMinute = shownMinute;
    state.lastHalftime = halftime;
    state.home = homeTeam;
    state.away = awayTeam;
    return out;
}

inline bool showGoal(const Controller& state) {
    return state.goalFrame >= 0 && state.goalAgeMs < 2200;
}
} // namespace footballito_match_playback_1454q14d4
