#pragma once
// FOOTBALLITO_PLAYBACK_ARCH_1454Q14A
// Seleccion puramente visual. No genera resultados ni altera eventos del motor.
// La ultima incidencia del minuto visual conserva la prioridad actual.
namespace footballito_match_playback_1454q14a {
struct VisibleEvent {
    int type = 0;
    int zone = 0;
    bool away = false;
};

template <typename EventSequence>
inline VisibleEvent eventForMinute(const EventSequence& events, int visibleMinute) {
    VisibleEvent active{};
    for (const auto& event : events) {
        if (event.minute != visibleMinute) continue;
        active.type = event.type;
        active.zone = event.zone;
        active.away = event.away;
    }
    return active;
}
}  // namespace footballito_match_playback_1454q14a
