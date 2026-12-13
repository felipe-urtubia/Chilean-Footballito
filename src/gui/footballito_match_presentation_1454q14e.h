#pragma once
// FOOTBALLITO_PRESENTATION_1454Q14E
// Solo retiene el ultimo fotograma informativo YA presentado.
// Nunca cambia el estado real del partido ni genera eventos nuevos.
#include <string>
#include <vector>
#include <deque>
#include <utility>
#include <algorithm>
namespace footballito_match_presentation_1454q14e {
struct Snapshot {
    int minute = -1;
    std::string phase;
    std::string detail;
    std::vector<std::string> events;
};
struct Cache {
    Snapshot settled;
    std::deque<Snapshot> waiting;
    std::string home;
    std::string away;
    int lastMinute = -1;
    int lastFrame = -1;
};
inline void reset(Cache& cache) { cache = Cache{}; }
template<typename View>
inline void present(Cache& cache, View& view, bool playingClip,
                    int clipMinute, int shownMinute, int frame) {
    if (cache.lastFrame >= 0 &&
        (frame < cache.lastFrame || shownMinute < cache.lastMinute ||
         view.homeTeam != cache.home || view.awayTeam != cache.away)) {
        reset(cache);
    }
    // FOOTBALLITO_CLOCK_1454Q14E2: separar minuto del motor y del clip.
    view.simulationClockMinute = std::max(0, shownMinute);
    view.playbackHoldingResult = playingClip;
    if (playingClip) {
        // Si hay jugadas consecutivas, publicar los minutos ya terminados
        // sin adelantar el marcador ni los comentarios de la escena actual.
        if (cache.waiting.empty() || cache.waiting.back().minute != shownMinute) {
            cache.waiting.push_back({shownMinute, view.phase, view.detail, view.events});
        }
        while (!cache.waiting.empty() && cache.waiting.front().minute < clipMinute) {
            cache.settled = std::move(cache.waiting.front());
            cache.waiting.pop_front();
        }
        view.phase = cache.settled.phase;
        view.detail = cache.settled.detail;
        view.events = cache.settled.events;
        view.minute = std::max(0, clipMinute);
        view.events.push_back("REPRODUCIENDO JUGADA DEL MINUTO " +
                              std::to_string(std::max(0, clipMinute)) + "'");
    } else {
        cache.settled = {shownMinute, view.phase, view.detail, view.events};
        cache.waiting.clear();
    }
    cache.lastFrame = frame;
    cache.lastMinute = shownMinute;
    cache.home = view.homeTeam;
    cache.away = view.awayTeam;
}
} // namespace footballito_match_presentation_1454q14e
