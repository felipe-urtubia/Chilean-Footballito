#pragma once

#ifdef _WIN32
#include <windows.h>
#include <algorithm>
#include <array>
#include <string>

namespace gui_win32::match_ui {

inline constexpr std::array<const char*, 5> tactics{
    "Defensive", "Balanced", "Offensive", "Pressing", "Counter"};
inline constexpr std::array<const char*, 9> instructions{
    "Equilibrado", "Laterales altos", "Bloque bajo", "Balon parado", "Presion final",
    "Por bandas", "Juego directo", "Contra-presion", "Pausar juego"};

inline std::array<size_t, 5> instructionSlots(const std::string& mentality) {
    if (mentality == "Defensive") return {0, 2, 3, 6, 8};
    if (mentality == "Offensive") return {1, 3, 4, 5, 6};
    if (mentality == "Pressing") return {1, 4, 5, 6, 7};
    if (mentality == "Counter") return {2, 3, 6, 7, 8};
    return {0, 1, 3, 5, 6};
}

// El dibujo y la detección de clics deben compartir incluso el redondeo.
inline RECT slot(RECT row, int index, int count = 5) {
    const int gap = std::clamp<int>((row.bottom - row.top) / 6, 3, 10);
    const int stride = row.right - row.left + gap;
    return {row.left + index * stride / count, row.top,
            row.left + (index + 1) * stride / count - gap, row.bottom};
}

struct Layout {
    int dpi;
    RECT broadcast, formation, tactics, instructions, actions, hint, changes;
};

inline Layout layout(const RECT& client, int dpi) {
    const int width = client.right - client.left, height = client.bottom - client.top;
    const int scale = std::max(72, std::min({dpi, height * 96 / 676, width * 96 / 960}));
    auto s = [=](int v) { return MulDiv(v, scale, 96); };
    const int x = client.left + s(16), right = client.right - s(16);
    const int top = client.top + s(10), bottom = client.bottom - s(6);
    const int rail = width < s(820) ? 0 : s(124);
    RECT hint{x, bottom - s(24), right, bottom};
    RECT actions{x, hint.top - s(45), right, hint.top - s(4)};
    RECT orders{x + rail, actions.top - s(42), right, actions.top - s(9)};
    RECT tacticsRow{x + rail, orders.top - s(38), right, orders.top - s(5)};
    RECT formation{x + rail, tacticsRow.top - s(38), right, tacticsRow.top - s(5)};
    RECT broadcast{x, top, right, formation.top - s(9)};
    RECT changes{x, top, right, actions.top - s(10)};
    return {scale, broadcast, formation, tacticsRow, orders, actions, hint, changes};
}

inline RECT playerRow(RECT column, int index, int count) {
    const int height = column.bottom - column.top;
    const int rows = std::max(count, 11);
    return {column.left, column.top + index * height / rows, column.right,
            column.top + (index + 1) * height / rows - 2};
}

}  // namespace gui_win32::match_ui
#endif
