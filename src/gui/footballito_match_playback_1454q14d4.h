#pragma once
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
struct Clip {
    int minute = 0;
    int type = 0;
    int zone = 0;
    bool away = false;
};
struct Presented {
    bool active = false;
    Clip clip{};
    int elapsed = 0;
};
struct Controller {
    std::vector<Clip> pending;
    std::map<std::string, unsigned int> seenOccurrences;
    Clip activeClip{};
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
inline void reset(Controller& s) { s = Controller{}; }
inline std::string clipKey(const Clip& c) {
    return std::to_string(c.minute) + ":" + std::to_string(c.type) + ":" +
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
template <typename EventSequence>
inline Presented update(Controller& state, const EventSequence& events,
                        int shownMinute, int animationFrame,
                        const std::string& homeTeam, const std::string& awayTeam,
                        bool halftime, int playbackSpeed = 1) {
    const bool anotherMatch = state.lastFrame >= 0 &&
        (animationFrame < state.lastFrame || shownMinute < state.lastMinute ||
         homeTeam != state.home || awayTeam != state.away);
    if (anotherMatch) reset(state);
    const bool entersSecondHalf = state.lastFrame >= 0 &&
        state.lastMinute <= 45 && shownMinute > 45;

    // Limpieza de vestuarios y cambio de campo; nunca repetir escenas viejas.
    if (halftime || entersSecondHalf) {
        state.pending.clear();
        state.active = false;
        state.lastPresentedElapsed = 0;
        if (entersSecondHalf) state.lastStartedMinute = std::max(45, state.lastStartedMinute);
    }
    if (state.lastMinute != shownMinute || halftime) state.minuteLoad = 0;
    // Escanear los snapshots enteros; NO reiniciar al reducirse su tamano.
    // Una clave es minuto/tipo/zona/equipo + ordinal dentro del snapshot.
    std::map<std::string, unsigned int> countThisSnapshot;
    for (const auto& e : events) {
        if (e.minute < 1 || e.minute > shownMinute ||
            !hasSequence(e.type) || e.zone < 1 || e.zone > 9) continue;
        const Clip clip{e.minute, e.type, e.zone, e.away};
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
    }
    state.lastFrame = animationFrame;
    state.lastMinute = shownMinute;
    state.lastHalftime = halftime;
    state.home = homeTeam;
    state.away = awayTeam;
    return out;
}
} // namespace footballito_match_playback_1454q14d4
