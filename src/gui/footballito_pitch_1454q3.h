#pragma once

// FOOTBALLITO_PITCH_1454Q3B - Solo presentacion visual, sin motor de juego.
#include <windows.h>
#include <algorithm>
#include <array>
#include <utility>

namespace footballito_pitch_1454q3 {
inline void draw(HDC dc, const RECT& bounds) {
    if (!dc) return;
    const int width = bounds.right - bounds.left;
    const int height = bounds.bottom - bounds.top;
    if (width < 140 || height < 90) return;

    const int saved = SaveDC(dc);
    if (!saved) return;
    IntersectClipRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
    SetBkMode(dc, TRANSPARENT);

    HBRUSH background = CreateSolidBrush(RGB(12, 52, 39));
    FillRect(dc, &bounds, background);
    DeleteObject(background);
    SetTextColor(dc, RGB(231, 244, 235));
    RECT title{bounds.left + 7, bounds.top + 1,
               bounds.right - 7, bounds.top + std::max(15, height / 8)};
    DrawTextW(dc, L"VISTA 2D - PROTOTIPO", -1, &title,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT pitch{bounds.left + 8, title.bottom + 2,
               bounds.right - 8, bounds.bottom - 7};
    const int pw = pitch.right - pitch.left;
    const int ph = pitch.bottom - pitch.top;
    if (pw < 75 || ph < 45) {
        RestoreDC(dc, saved);
        return;
    }

    HBRUSH turf = CreateSolidBrush(RGB(30, 113, 65));
    FillRect(dc, &pitch, turf);
    DeleteObject(turf);
    HBRUSH stripe = CreateSolidBrush(RGB(37, 126, 71));
    for (int i = 0; i < 6; i += 2) {
        RECT band{pitch.left + pw * i / 6, pitch.top,
                  pitch.left + pw * (i + 1) / 6, pitch.bottom};
        FillRect(dc, &band, stripe);
    }
    DeleteObject(stripe);

    HPEN line = CreatePen(PS_SOLID, 1, RGB(228, 242, 223));
    SelectObject(dc, line);
    SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    Rectangle(dc, pitch.left, pitch.top, pitch.right, pitch.bottom);
    MoveToEx(dc, pitch.left + pw / 2, pitch.top, nullptr);
    LineTo(dc, pitch.left + pw / 2, pitch.bottom);
    const int centerRadius = std::max(7, ph / 7);
    Ellipse(dc, pitch.left + pw / 2 - centerRadius,
            pitch.top + ph / 2 - centerRadius,
            pitch.left + pw / 2 + centerRadius,
            pitch.top + ph / 2 + centerRadius);
    Rectangle(dc, pitch.left, pitch.top + ph / 4,
              pitch.left + pw / 7, pitch.bottom - ph / 4);
    Rectangle(dc, pitch.right - pw / 7, pitch.top + ph / 4,
              pitch.right, pitch.bottom - ph / 4);

    // 11 jugadores por equipo, posiciones esquematicas tipo 4-4-2.
    const std::array<std::pair<int, int>, 11> formation{{
        {8, 50}, {25, 13}, {25, 37}, {25, 63}, {25, 87},
        {42, 16}, {42, 39}, {42, 61}, {42, 84}, {60, 36}, {60, 64}
    }};
    const int radius = std::max(3, std::min(6, ph / 19));
    HBRUSH homeBrush = CreateSolidBrush(RGB(54, 160, 247));
    HBRUSH awayBrush = CreateSolidBrush(RGB(243, 123, 62));
    HBRUSH ballBrush = CreateSolidBrush(RGB(255, 251, 221));
    const int cx = pitch.left + pw / 2;
    const int cy = pitch.top + ph / 2;

    for (int team = 0; team < 2; ++team) {
        SelectObject(dc, team == 0 ? homeBrush : awayBrush);
        for (const auto& location : formation) {
            const int xPercent = team == 0 ? location.first : 100 - location.first;
            const int x = pitch.left + pw * xPercent / 100;
            const int y = pitch.top + ph * location.second / 100;
            Ellipse(dc, x - radius, y - radius, x + radius + 1, y + radius + 1);
        }
    }
    SelectObject(dc, ballBrush);
    Ellipse(dc, cx - 3, cy - 3, cx + 4, cy + 4);

    // Restaurar pinceles y lapices seleccionados antes de liberarlos.
    RestoreDC(dc, saved);
    DeleteObject(line);
    DeleteObject(homeBrush);
    DeleteObject(awayBrush);
    DeleteObject(ballBrush);
}
}  // namespace footballito_pitch_1454q3
