#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "gui/gui_dialogs.h"
#include "footballito_replay_gallery.h"
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace footballito_final_dashboard {

struct Summary {
    std::wstring homeName;
    std::wstring awayName;
    std::wstring managedTeam;
    std::wstring competition;
    std::wstring stage;
    std::wstring verdict;
    std::wstring weather;
    std::wstring figure;
    std::wstring analysis;
    std::wstring tactics;
    std::wstring fatigue;
    std::wstring impact;
    std::vector<std::wstring> timeline;
    std::vector<std::wstring> ratings;

    // FOOTBALLITO_WORLD_DASHBOARD_1454M5
    // Campos exclusivos de la presentacion del historial mundial.
    bool fromWorldHistory = false;
    bool hasHistoricalStatistics = true;

    // FOOTBALLITO_WORLD_XG_GUI_1454N3
    // Distinguir registros globales antiguos de los nuevos.
    bool hasAdvancedStatistics = false;

    // FOOTBALLITO_WORLD_LEGACY_GUI_1454N8
    bool hasLegacyOnTarget = false;
    bool hasLegacyXg = false;
    std::wstring legacyHomeXg;
    std::wstring legacyAwayXg;

    int homeGoals = 0;
    int awayGoals = 0;
    int myPossession = 50;
    int oppPossession = 50;
    int myShots = 0;
    int oppShots = 0;
    int myOnTarget = 0;
    int oppOnTarget = 0;
    int myCorners = 0;
    int oppCorners = 0;
    int myXgTenths = 0;
    int oppXgTenths = 0;
    int mySubs = 0;
    int oppSubs = 0;
    match_replays::Album replays;
};

inline std::wstring asWide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                               static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                        static_cast<int>(utf8.size()), &out[0], n);
    return out;
}

struct ViewState {
    Summary summary;
    HWND hwnd = nullptr;
    int scroll = 0;
    int firstEvent = 0;
    bool awayRatings = false, keyOnly = false;
    int firstRating = 0, ratingCount = 0;
    RECT localTab{}, awayTab{}, keyTab{}, allTab{}, priorRatings{}, nextRatings{};
    std::vector<size_t> eventIndices;
    RECT priorEvents{};
    RECT nextEvents{};
    RECT finish{};
    std::vector<RECT> visibleEvents;
    RECT replayButton{};
    footballito_replay_gallery::Gallery gallery;
};

inline COLORREF background() { return RGB(6, 20, 31); }
inline COLORREF panelColor() { return RGB(9, 31, 45); }
inline COLORREF borderColor() { return RGB(44, 80, 99); }
inline COLORREF gold() { return RGB(240, 191, 72); }
inline COLORREF white() { return RGB(239, 246, 250); }
inline COLORREF muted() { return RGB(154, 180, 191); }

inline void drawBox(HDC dc, RECT rc, COLORREF fill, COLORREF edge, int radius = 12) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, edge);
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
    DeleteObject(brush);
}

inline HFONT createFont(int size, int weight) {
    return CreateFontW(-size, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

inline void text(HDC dc, HFONT font, const std::wstring& str, RECT rect,
                 COLORREF color, UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS) {
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextW(dc, str.c_str(), -1, &rect, flags | DT_NOPREFIX);
    SelectObject(dc, oldFont);
}

inline std::wstring number(int n) { return std::to_wstring(n); }
inline std::wstring xg(int tenths) {
    return number(tenths / 10) + L"." + number(std::abs(tenths % 10));
}

inline void fillClient(HDC dc, const RECT& rc) {
    HBRUSH brush = CreateSolidBrush(background());
    FillRect(dc, &rc, brush);
    DeleteObject(brush);
}

inline int totalHeight() { return 945; }

inline void updateScroll(ViewState& view) {
    RECT rc{};
    GetClientRect(view.hwnd, &rc);
    int page = std::max(1, static_cast<int>(rc.bottom - rc.top));
    view.scroll = std::max(0, std::min(view.scroll, std::max(0, totalHeight() - page)));
    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = view.gallery.open ? 0 : totalHeight() - 1;
    si.nPage = static_cast<UINT>(page);
    si.nPos = view.gallery.open ? 0 : view.scroll;
    SetScrollInfo(view.hwnd, SB_VERT, &si, TRUE);
}

inline void refreshGallery(ViewState& view) {
    auto& gallery=view.gallery;
    if (gallery.open && !gallery.player.paused) {
        gallery.lastTick = GetTickCount();
        SetTimer(view.hwnd,gallery.timer,20,nullptr);
    } else KillTimer(view.hwnd,gallery.timer);
    updateScroll(view);
    InvalidateRect(view.hwnd,nullptr,FALSE);
}

inline void drawStat(HDC dc, HFONT mainFont, HFONT smallFont,
                     int x, int y, int w, const std::wstring& label,
                     const std::wstring& mine, const std::wstring& theirs,
                     int myValue, int theirValue) {
    text(dc, mainFont, mine, RECT{x + 14, y, x + 75, y + 29}, white());
    text(dc, mainFont, theirs, RECT{x + w - 75, y, x + w - 14, y + 29}, gold(),
         DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    text(dc, smallFont, label, RECT{x + 80, y, x + w - 80, y + 29}, muted(),
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    int total = std::max(1, std::max(0, myValue) + std::max(0, theirValue));
    int available = w - 100;
    int leftSpan = available / 2 - 8;
    int rightSpan = available / 2 - 8;
    int leftFill = leftSpan * std::max(0, myValue) / total;
    int rightFill = rightSpan * std::max(0, theirValue) / total;
    RECT leftTrack{x + 48, y + 29, x + 48 + leftSpan, y + 34};
    RECT rightTrack{x + w - 48 - rightSpan, y + 29, x + w - 48, y + 34};
    HBRUSH trackBrush = CreateSolidBrush(RGB(26, 54, 70));
    FillRect(dc, &leftTrack, trackBrush);
    FillRect(dc, &rightTrack, trackBrush);
    DeleteObject(trackBrush);
    HBRUSH myBrush = CreateSolidBrush(white());
    RECT leftBar{leftTrack.right - leftFill, leftTrack.top, leftTrack.right, leftTrack.bottom};
    FillRect(dc, &leftBar, myBrush);
    DeleteObject(myBrush);
    HBRUSH oppBrush = CreateSolidBrush(gold());
    RECT rightBar{rightTrack.left, rightTrack.top, rightTrack.left + rightFill, rightTrack.bottom};
    FillRect(dc, &rightBar, oppBrush);
    DeleteObject(oppBrush);
}

inline void draw(ViewState& view, HDC dc, int w, int h) {
    if (view.gallery.open) {
        footballito_replay_gallery::draw(view.gallery,view.summary.replays,dc,w,h);
        return;
    }
    fillClient(dc, RECT{0, 0, w, std::max(h + view.scroll, totalHeight())});
    SetBkMode(dc, TRANSPARENT);
    SetViewportOrgEx(dc, 0, -view.scroll, nullptr);

    HFONT big = createFont(31, FW_BOLD);
    HFONT scoreboard = createFont(55, FW_BOLD);
    HFONT team = createFont(w<1000 ? 17 : 23, FW_BOLD);
    HFONT section = createFont(17, FW_BOLD);
    HFONT body = createFont(15, FW_NORMAL);
    HFONT small = createFont(13, FW_NORMAL);

    const int pad = 26;
    const int gap = 14;
    const int contentW = w - 2 * pad;
    const int colW = (contentW - 2 * gap) / 3;
    const int c1 = pad, c2 = c1 + colW + gap, c3 = c2 + colW + gap;
    const int lastW = w - pad - c3;

    view.replayButton = {};
    int headingEnd = w-pad;
    if (!view.summary.replays.plays.empty()) {
        view.replayButton={w-pad-208,24,w-pad,70};
        headingEnd=view.replayButton.left-12;
        drawBox(dc,view.replayButton,RGB(11,78,68),RGB(59,186,143),10);
        text(dc,section,L"Repeticiones 2D  ›",view.replayButton,white(),DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    }
    text(dc, big, w<750 ? L"RESUMEN FINAL" : L"RESUMEN FINAL DEL PARTIDO",
         RECT{pad, 18, headingEnd, 57}, white());
    std::wstring context = view.summary.competition;
    if (!view.summary.stage.empty()) {
        context += L"  |  " + view.summary.stage;
    }
    if (!view.summary.weather.empty()) {
        context += L"  |  Clima: " + view.summary.weather;
    }
    text(dc, body, context,
         RECT{pad, 57, headingEnd, 84}, muted());

    drawBox(dc, RECT{pad, 98, w - pad, 224}, RGB(11, 37, 53), borderColor());
    text(dc, small, L"FINAL DEL PARTIDO", RECT{w / 2 - 120, 106, w / 2 + 120, 128},
         gold(), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    const int scoreHalf=w<1000 ? 94 : 150;
    text(dc, team, view.summary.homeName,
         RECT{pad + 12, 132, w / 2 - scoreHalf, 191}, white(),
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    text(dc, scoreboard, number(view.summary.homeGoals) + L" - " + number(view.summary.awayGoals),
         RECT{w / 2 - 135, 127, w / 2 + 135, 205}, white(),
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    text(dc, team, view.summary.awayName,
         RECT{w / 2 + scoreHalf, 132, w - pad - 12, 191}, white(),
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    text(dc, small, L"LOCAL", RECT{pad + 12, 189, w / 2 - scoreHalf, 210}, muted(),
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    text(dc, small, L"VISITANTE", RECT{w / 2 + scoreHalf, 189, w - pad - 12, 210}, muted(),
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (!view.summary.verdict.empty()) {
        COLORREF verdictColor = gold();
        if (!view.summary.managedTeam.empty()) {
            const bool managedHome = view.summary.managedTeam == view.summary.homeName;
            const int managedGoals = managedHome ? view.summary.homeGoals : view.summary.awayGoals;
            const int opponentGoals = managedHome ? view.summary.awayGoals : view.summary.homeGoals;
            verdictColor = managedGoals > opponentGoals
                ? RGB(75, 213, 168)
                : managedGoals < opponentGoals
                    ? RGB(244, 122, 122)
                    : gold();
        }
        text(dc, small, L"Veredicto: " + view.summary.verdict,
             RECT{w / 2 - 260, 204, w / 2 + 260, 223}, verdictColor,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    const int top = 242;
    const int middleBottom = 621;
    drawBox(dc, RECT{c1, top, c1 + colW, middleBottom}, panelColor(), borderColor());
    drawBox(dc, RECT{c2, top, c2 + colW, middleBottom}, panelColor(), borderColor());
    drawBox(dc, RECT{c3, top, c3 + lastW, middleBottom}, panelColor(), borderColor());

    text(dc, section, w<1000 ? L"ESTADÍSTICAS" : L"ESTADÍSTICAS DEL PARTIDO", RECT{c1 + 17, top + 10, c1 + colW - 17, top + 42}, gold());
    text(dc, small,
         view.summary.fromWorldHistory
             ? L"LOCAL / VISITANTE"
             : L"TU EQUIPO / RIVAL",
         RECT{c1 + 17, top + 45, c1 + colW - 17, top + 64},
         muted());
    const Summary& s = view.summary;

    if (s.fromWorldHistory && !s.hasHistoricalStatistics) {
        text(dc, body,
             L"Estadisticas no registradas para este partido.",
             RECT{c1 + 17, top + 95, c1 + colW - 17, top + 155},
             muted(), DT_LEFT | DT_WORDBREAK);
    } else {
        drawStat(dc, body, small, c1 + 10, top + 70, colW - 20, L"Posesion",
                 number(s.myPossession) + L"%", number(s.oppPossession) + L"%", s.myPossession, s.oppPossession);

        drawStat(dc, body, small, c1 + 10, top + 116, colW - 20, L"Tiros",
                 number(s.myShots), number(s.oppShots), s.myShots, s.oppShots);

        if (s.fromWorldHistory && !s.hasAdvancedStatistics &&
            !s.hasLegacyOnTarget) {
            text(dc, small, L"Tiros al arco: No registrado",
                 RECT{c1 + 17, top + 160, c1 + colW - 17, top + 193},
                 muted());
        } else {
            drawStat(dc, body, small, c1 + 10, top + 162, colW - 20, L"Tiros al arco",
                     number(s.myOnTarget), number(s.oppOnTarget), s.myOnTarget, s.oppOnTarget);
        }

        if (s.fromWorldHistory && !s.hasAdvancedStatistics &&
            !s.hasLegacyXg) {
            text(dc, small, L"xG: No registrado",
                 RECT{c1 + 17, top + 208, c1 + colW - 17, top + 240},
                 muted());
        } else {
            drawStat(dc, body, small, c1 + 10, top + 208, colW - 20, L"xG",
                     s.hasLegacyXg && !s.hasAdvancedStatistics
                         ? s.legacyHomeXg : xg(s.myXgTenths),
                     s.hasLegacyXg && !s.hasAdvancedStatistics
                         ? s.legacyAwayXg : xg(s.oppXgTenths),
                     s.myXgTenths, s.oppXgTenths);
        }

        drawStat(dc, body, small, c1 + 10, top + 254, colW - 20, L"Corners",
                 number(s.myCorners), number(s.oppCorners), s.myCorners, s.oppCorners);

        drawStat(dc, body, small, c1 + 10, top + 300, colW - 20, L"Sustituciones",
                 number(s.mySubs), number(s.oppSubs), s.mySubs, s.oppSubs);
    }

    const auto tab = [&](RECT box, const std::wstring& caption, bool active) {
        drawBox(dc,box,active ? RGB(15,81,71) : RGB(19,49,65),active ? RGB(75,213,168) : borderColor(),8);
        text(dc,small,caption,box,active ? white() : muted(),DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    };
    text(dc,section,L"FIGURA DEL PARTIDO",{c2+17,top+8,c2+colW-17,top+39},gold());
    text(dc,team,s.figure.empty() ? L"Sin figura registrada" : s.figure,
         {c2+17,top+39,c2+colW-17,top+76},white());
    std::wstring figureTeam;
    std::vector<std::pair<std::wstring,std::wstring>> players;
    for (const auto& line : s.ratings) {
        const auto left = line.find(L" | "), right = line.rfind(L" | ");
        if (left == std::wstring::npos || left == right) continue;
        const auto name = line.substr(0,left), club = line.substr(left+3,right-left-3);
        auto grade = line.substr(right+3);
        std::replace(grade.begin(),grade.end(),L'.',L',');
        if (figureTeam.empty() && name == s.figure) figureTeam = club + L"  ·  " + grade;
        if (club == (view.awayRatings ? s.awayName : s.homeName)) players.emplace_back(name,grade);
    }
    text(dc,small,figureTeam,{c2+17,top+74,c2+colW-17,top+100},muted());
    view.localTab={c2+13,top+108,c2+colW/2-3,top+140};
    view.awayTab={c2+colW/2+3,top+108,c2+colW-13,top+140};
    tab(view.localTab,L"Notas local",!view.awayRatings);
    tab(view.awayTab,L"Notas visita",view.awayRatings);
    view.ratingCount=static_cast<int>(players.size());
    if (players.empty())
        text(dc,body,L"Sin notas disponibles",{c2+18,top+161,c2+colW-15,top+195},muted());
    for (int i=0; i<6 && view.firstRating+i<view.ratingCount; ++i) {
        const int y=top+146+i*29;
        const auto& player=players[view.firstRating+i];
        text(dc,body,player.first,{c2+17,y,c2+colW-60,y+28},white());
        text(dc,body,player.second,{c2+colW-58,y,c2+colW-17,y+28},RGB(100,230,188),DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
    }
    view.priorRatings={c2+13,middleBottom-49,c2+colW/2-3,middleBottom-13};
    view.nextRatings={c2+colW/2+3,middleBottom-49,c2+colW-13,middleBottom-13};
    tab(view.priorRatings,L"‹ Anteriores",view.firstRating>0);
    tab(view.nextRatings,L"Siguientes ›",view.firstRating+6<view.ratingCount);

    view.allTab={c3+13,top+12,c3+lastW/2-3,top+47};
    view.keyTab={c3+lastW/2+3,top+12,c3+lastW-13,top+47};
    tab(view.allTab,L"Cronología",!view.keyOnly);
    tab(view.keyTab,L"Jugadas clave",view.keyOnly);
    view.eventIndices.clear();
    for (size_t i=0; i<s.timeline.size(); ++i)
        if (!view.keyOnly || s.timeline[i].find(L"★ ") == 0) view.eventIndices.push_back(i);
    view.visibleEvents.clear();
    if (view.eventIndices.empty()) {
        text(dc,body,view.keyOnly ? L"Sin jugadas destacadas registradas." : L"Sin eventos registrados.",
             {c3+17,top+65,c3+lastW-17,top+115},muted(),DT_LEFT|DT_WORDBREAK);
    } else {
        const int end = std::min(static_cast<int>(view.eventIndices.size()),view.firstEvent+7);
        for (int i=view.firstEvent; i<end; ++i) {
            const int yy=top+55+(i-view.firstEvent)*37;
            RECT eventRect{c3+18,yy,c3+lastW-15,yy+34};
            view.visibleEvents.push_back(eventRect);
            const auto& event = s.timeline[view.eventIndices[i]];
            text(dc,small,event,eventRect,event.find(L"★ ")==0 ? gold() : white(),
                 DT_LEFT|DT_TOP|DT_WORDBREAK|DT_EDITCONTROL|DT_END_ELLIPSIS);
        }
    }
    view.priorEvents={c3+13,middleBottom-49,c3+lastW/2-3,middleBottom-13};
    view.nextEvents={c3+lastW/2+3,middleBottom-49,c3+lastW-13,middleBottom-13};
    tab(view.priorEvents,L"‹ Anteriores",view.firstEvent>0);
    tab(view.nextEvents,L"Siguientes ›",view.firstEvent+7<static_cast<int>(view.eventIndices.size()));

    const int lowerTop = 636, lowerBottom = 846;
    drawBox(dc, RECT{c1, lowerTop, c1 + colW, lowerBottom}, panelColor(), borderColor());
    drawBox(dc, RECT{c2, lowerTop, c2 + colW, lowerBottom}, panelColor(), borderColor());
    drawBox(dc, RECT{c3, lowerTop, c3 + lastW, lowerBottom}, panelColor(), borderColor());
    text(dc, section, L"ANALISIS DEL PARTIDO", RECT{c1 + 17, lowerTop + 10, c1 + colW - 17, lowerTop + 42}, gold());
    std::wstring analysis = s.analysis.empty() ? L"El informe tactico aun no tiene una lectura registrada." : s.analysis;
    if (!s.tactics.empty()) analysis += L"\n\n" + s.tactics;
    text(dc, body, analysis, RECT{c1 + 17, lowerTop + 51, c1 + colW - 17, lowerBottom - 14}, white(),
         DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS);
    text(dc, section, L"ESTADO FISICO Y FATIGA", RECT{c2 + 17, lowerTop + 10, c2 + colW - 17, lowerTop + 42}, gold());
    text(dc, body, s.fatigue.empty() ? L"Sin datos adicionales." : s.fatigue,
         RECT{c2 + 17, lowerTop + 51, c2 + colW - 17, lowerBottom - 14}, white(),
         DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS);
    text(dc, section, L"IMPACTO POST-PARTIDO", RECT{c3 + 17, lowerTop + 10, c3 + lastW - 17, lowerTop + 42}, gold());
    text(dc, body, s.impact.empty() ? L"Sin impacto registrado." : s.impact,
         RECT{c3 + 17, lowerTop + 51, c3 + lastW - 17, lowerBottom - 14}, white(),
         DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS);

    text(dc, small, L"Consulta los eventos con ANTERIORES / SIGUIENTES. Desplaza la ventana con la rueda del mouse.",
         RECT{pad, 854, w - pad, 878}, muted());
    view.finish = RECT{w - pad - 295, 881, w - pad, 925};
    drawBox(dc, view.finish, RGB(24, 112, 78), RGB(55, 170, 119), 10);
    text(dc, section,
         s.fromWorldHistory
             ? L"VOLVER AL HISTORIAL GLOBAL"
             : L"FINALIZAR Y VOLVER AL CLUB",
         view.finish, white(),
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    DeleteObject(big);
    DeleteObject(scoreboard);
    DeleteObject(team);
    DeleteObject(section);
    DeleteObject(body);
    DeleteObject(small);
}

inline LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    ViewState* view = reinterpret_cast<ViewState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        CREATESTRUCTW* create = reinterpret_cast<CREATESTRUCTW*>(lp);
        view = static_cast<ViewState*>(create->lpCreateParams);
        view->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(view));
        return TRUE;
    }
    if (view && view->gallery.open) {
        auto& gallery = view->gallery;
        switch (msg) {
            case WM_TIMER:
                if (wp==gallery.timer && gallery.tick()) {
                    if (gallery.player.paused) KillTimer(hwnd,gallery.timer);
                    InvalidateRect(hwnd,nullptr,FALSE);
                }
                return 0;
            case WM_LBUTTONUP:
                gallery.click({static_cast<short>(LOWORD(lp)),static_cast<short>(HIWORD(lp))},view->summary.replays);
                refreshGallery(*view);
                return 0;
            case WM_MOUSEWHEEL: {
                const int delta=static_cast<short>(HIWORD(wp))/WHEEL_DELTA;
                if (delta) gallery.select(gallery.player.selected-(delta>0 ? 1 : -1));
                refreshGallery(*view);
                return 0;
            }
            case WM_VSCROLL: return 0;
            case WM_KEYDOWN:
                if ((wp==VK_SPACE || wp==VK_ESCAPE) && (lp & (1L<<30))) return 0;
                gallery.key(wp);
                refreshGallery(*view);
                return 0;
        }
    }
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
            if (view) { updateScroll(*view); InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        case WM_MOUSEWHEEL:
            if (view) {
                view->scroll -= static_cast<short>(HIWORD(wp)) / WHEEL_DELTA * 70;
                updateScroll(*view);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_VSCROLL:
            if (view) {
                SCROLLINFO si{};
                si.cbSize = sizeof(si);
                si.fMask = SIF_ALL;
                GetScrollInfo(hwnd, SB_VERT, &si);
                switch (LOWORD(wp)) {
                    case SB_LINEUP: view->scroll -= 35; break;
                    case SB_LINEDOWN: view->scroll += 35; break;
                    case SB_PAGEUP: view->scroll -= static_cast<int>(si.nPage); break;
                    case SB_PAGEDOWN: view->scroll += static_cast<int>(si.nPage); break;
                    case SB_THUMBTRACK: view->scroll = si.nTrackPos; break;
                    default: break;
                }
                updateScroll(*view);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONUP:
            if (view) {
                POINT p{static_cast<short>(LOWORD(lp)),
                        static_cast<short>(HIWORD(lp)) + view->scroll};
                if (PtInRect(&view->replayButton,p)) {
                    auto& gallery=view->gallery;
                    gallery.open=gallery.player.show(view->summary.replays,match_replays::Filter::All);
                    gallery.resetScene();
                    refreshGallery(*view);
                    return 0;
                }
                if (PtInRect(&view->finish, p)) { DestroyWindow(hwnd); return 0; }
                if (PtInRect(&view->localTab,p) || PtInRect(&view->awayTab,p)) {
                    view->awayRatings = PtInRect(&view->awayTab,p);
                    view->firstRating = 0;
                    InvalidateRect(hwnd,nullptr,FALSE);
                    return 0;
                }
                if (PtInRect(&view->priorRatings,p) || PtInRect(&view->nextRatings,p)) {
                    if (PtInRect(&view->priorRatings,p)) view->firstRating = std::max(0,view->firstRating-6);
                    else if (view->firstRating+6<view->ratingCount) view->firstRating += 6;
                    InvalidateRect(hwnd,nullptr,FALSE);
                    return 0;
                }
                if (PtInRect(&view->keyTab,p) || PtInRect(&view->allTab,p)) {
                    view->keyOnly = PtInRect(&view->keyTab,p);
                    view->firstEvent = 0;
                    InvalidateRect(hwnd,nullptr,FALSE);
                    return 0;
                }
                for (size_t i = 0; i < view->visibleEvents.size(); ++i) {
                    if (PtInRect(&view->visibleEvents[i], p)) {
                        const size_t row = static_cast<size_t>(view->firstEvent) + i;
                        if (row >= view->eventIndices.size()) return 0;
                        const size_t index = view->eventIndices[row];
                        if (index < view->summary.timeline.size()) {
                            gui_win32::dialogs::message(hwnd, view->summary.timeline[index].c_str(),
                                        (gui_win32::gameWindowTitle() + L" - Detalle del acontecimiento").c_str(),
                                        MB_OK | MB_ICONINFORMATION);
                        }
                        return 0;
                    }
                }
                if (PtInRect(&view->priorEvents, p)) {
                    view->firstEvent = std::max(0, view->firstEvent - 7);
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (PtInRect(&view->nextEvents, p)) {
                    if (view->firstEvent+7 < static_cast<int>(view->eventIndices.size())) view->firstEvent += 7;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            }
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE && !(lp & (1L<<30))) { DestroyWindow(hwnd); return 0; }
            break;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(hwnd, &ps);
            RECT rect{};
            GetClientRect(hwnd, &rect);
            if (view && !IsRectEmpty(&rect)) {
                // Presentar el fondo y todos los paneles en el mismo fotograma.
                HDC buffer = CreateCompatibleDC(dc);
                HBITMAP frame = buffer ? CreateCompatibleBitmap(dc, rect.right, rect.bottom) : nullptr;
                HGDIOBJ previous = frame ? SelectObject(buffer, frame) : nullptr;
                if (previous && previous != HGDI_ERROR) {
                    draw(*view, buffer, rect.right, rect.bottom);
                    SetViewportOrgEx(buffer, 0, 0, nullptr);
                    BitBlt(dc, 0, 0, rect.right, rect.bottom, buffer, 0, 0, SRCCOPY);
                    SelectObject(buffer, previous);
                } else {
                    draw(*view, dc, rect.right, rect.bottom);
                }
                if (frame) DeleteObject(frame);
                if (buffer) DeleteDC(buffer);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_NCDESTROY:
            if (view) KillTimer(hwnd,view->gallery.timer);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

inline bool show(HWND parent, const Summary& summary) {
    static const wchar_t* name = L"FootballitoFinalMatchDashboard1390";
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = name;
    if (!GetClassInfoW(instance, name, &wc)) {
        wc = WNDCLASSW{};
        wc.lpfnWndProc = windowProc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.lpszClassName = name;
        if (!RegisterClassW(&wc)) return false;
    }
    ViewState view{};
    view.summary = summary;
    const int sw = GetSystemMetrics(SM_CXSCREEN);
    const int sh = GetSystemMetrics(SM_CYSCREEN);
    const int width = std::min(sw,std::max(1040, sw - 80));
    const int height = std::min(sh,std::max(660, sh - 90));
    const int x = std::max(0, (sw - width) / 2);
    const int y = std::max(0, (sh - height) / 2);
    HWND hwnd = CreateWindowExW(
        0, name, (gui_win32::gameWindowTitle() + L" - Resumen final del partido").c_str(),
        WS_POPUP | WS_VSCROLL, x, y, width, height,
        parent, nullptr, instance, &view);
    if (!hwnd) return false;
    const BOOL wasEnabled = parent && IsWindow(parent) && IsWindowEnabled(parent);
    if (wasEnabled) EnableWindow(parent, FALSE);
    gui_win32::dialogs::styleWindow(hwnd, gui_win32::dialogs::Panel::Summary);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    UpdateWindow(hwnd);
    MSG msg{};
    while (IsWindow(hwnd)) {
        const BOOL status = GetMessageW(&msg, nullptr, 0, 0);
        if (status <= 0) {
            if (status == 0) PostQuitMessage(static_cast<int>(msg.wParam));
            if (IsWindow(hwnd)) DestroyWindow(hwnd);
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (wasEnabled && IsWindow(parent)) {
        EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
    }
    return true;
}

} // namespace footballito_final_dashboard
