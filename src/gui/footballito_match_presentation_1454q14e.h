#pragma once
// FOOTBALLITO_PRESENTATION_1454Q14E
// Solo retiene el ultimo fotograma informativo YA presentado.
// Nunca cambia el estado real del partido ni genera eventos nuevos.
#include <string>
#include <vector>
#include <algorithm>
namespace footballito_match_presentation_1454q14e {
struct Cache {
    bool hasSettled = false;
    std::string phase;
    std::string detail;
    std::vector<std::string> events;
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
        if (cache.hasSettled) {
            view.phase = cache.phase;
            view.detail = cache.detail;
            view.events = cache.events;
        } else {
            // Si no existe un marcador anterior seguro, no revelar el futuro.
            view.phase.clear();
            view.detail.clear();
            view.events.clear();
        }
        view.minute = std::max(0, clipMinute);
        view.events.push_back("REPRODUCIENDO JUGADA DEL MINUTO " +
                              std::to_string(std::max(0, clipMinute)) + "'");
    } else {
        cache.hasSettled = true;
        cache.phase = view.phase;
        cache.detail = view.detail;
        cache.events = view.events;
    }
    cache.lastFrame = frame;
    cache.lastMinute = shownMinute;
    cache.home = view.homeTeam;
    cache.away = view.awayTeam;
}
} // namespace footballito_match_presentation_1454q14e
