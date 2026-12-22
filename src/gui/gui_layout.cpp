#include "footballito_match_modern_1454q5.h"
#include "footballito_match_playback_1454q14a.h" // FOOTBALLITO_PLAYBACK_ARCH_1454Q14A
#include "footballito_match_playback_1454q14d4.h" // FOOTBALLITO_PLAYBACK_1454Q14D4
#include "footballito_match_presentation_1454q14e.h" // FOOTBALLITO_PRESENTATION_1454Q14E
#include "career/league_fixture_dates.h"
#include "career/club_management.h"
#include "career/board_objective.h"
#include "gui/gui_internal.h"
#include "gui/match_center_layout.h"
#include "gui/gui_dialogs.h"
#include "gui/gui_audio.h"
#include "gui/gui_view_builders.h"
#include "app_version.h"

#ifdef _WIN32

#include "engine/game_settings.h"
#include "finance/finance_system.h"
#include "utils/utils.h"

#include <algorithm>
#include <array>
#include <map>
#include <sstream>

#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif

namespace gui_win32 {

struct MatchVisualPlayback {
    footballito_match_playback_1454q14d4::Controller scenes;
    footballito_match_presentation_1454q14e::Cache presentation;
    footballito_match_motion_1454q14c::MotionState motion;
    footballito_match_motion_1454q14c::MotionState replayMotion;
};

bool drawDashboardClubCrest(
    HDC hdc,
    const RECT& rect,
    const std::string& teamName);

namespace {

struct ActionButtonRef {
    HWND hwnd;
    int width;
};

struct DashboardSpotlightCard {
    std::wstring label;
    std::wstring value;
    std::wstring detail;
    std::wstring actionHint;
    COLORREF accent = RGB(71, 126, 212);
    int pulse = 0;
    InsightAction action = InsightAction::None;
};

constexpr int kWindowPadding = 12;
constexpr int kSideRailWideWidth = 182;
constexpr int kSideRailCompactWidth = 168;
constexpr int kContentGap = 16;
constexpr int kMetricGap = 14;
constexpr int kMetricHeight = 58;
constexpr int kShellPadding = 16;
constexpr int kPageSectionGap = 18;
constexpr int kPanelGap = 16;
constexpr int kPanelTitleHeight = 24;
constexpr int kPanelHeaderGap = 8;
constexpr int kPanelContentPadding = 12;
constexpr int kPanelRowGap = 18;
constexpr int kPanelLabelHeight = kPanelTitleHeight;
constexpr int kPanelBodyOffset = kPanelTitleHeight + kPanelHeaderGap;
constexpr int kPanelSectionGap = kPanelGap;
constexpr int kStatusHeight = 28;
constexpr int kClubCardRightInset = 16;
constexpr int kClubCardLeftInset = 360;
constexpr int kClubFieldsRightInset = kClubCardLeftInset + 28;
constexpr int kHeaderFieldHeight = 32;
constexpr int kHeaderHintHeight = 18;
constexpr int kHeaderButtonHeight = 34;
constexpr int kHeaderRowGap = 8;
constexpr int kMetricCount = 5;
constexpr int kDashboardSpotlightWideReserve = 96;
constexpr int kDashboardSpotlightCompactReserve = 150;
constexpr int kInsightStripWideReserve = 88;
constexpr int kInsightStripCompactReserve = 82;
constexpr int kPageHeaderHeight = 94;
constexpr int kBreadcrumbHeight = 20;
constexpr int kPageTitleHeight = 32;
constexpr int kPageInfoHeight = 24;
constexpr int kActionButtonHeight = 28;
constexpr int kActionRowGap = 8;
constexpr int kRightRailMinWidth = 240;
constexpr int kCenterColumnMinWidth = 360;
constexpr int kContextCardHeight = 154;
constexpr int kComboPopupHeight = 260;

struct HeaderLayoutProfile {
    bool compact = false;
    int sideWidth = kSideRailWideWidth;
    int topBarHeight = 138;
    int controlsBottom = 48;
    int buttonsTop = 16;
    int buttonsBottom = 50;
    int buttonColumns = 7;
    int metricTop = 66;
    int metricColumns = kMetricCount;
    int metricRows = 1;
    bool shareTopRow = true;
    bool splitControls = false;
    bool stackedControls = false;
};

struct PageLayoutProfile {
    int preferredInfoWidth = 340;
    int minInfoWidth = 300;
    int summaryPercent = 40;
    int summaryMinWidth = 320;
    int topPanelHeight = 196;
    int midPanelHeight = 226;
    int footerMinHeight = 150;
    int dashboardDetailHeight = 148;
    int nonDashboardDetailExtra = 132;
};

int rectWidth(const RECT& rect) {
    return std::max(0L, rect.right - rect.left);
}

int rectHeight(const RECT& rect) {
    return std::max(0L, rect.bottom - rect.top);
}

RECT makeRect(int left, int top, int width, int height) {
    RECT rect{left, top, left + std::max(0, width), top + std::max(0, height)};
    return rect;
}

RECT shrinkRect(const RECT& rect, int horizontal, int vertical) {
    RECT out = rect;
    out.left += horizontal;
    out.right -= horizontal;
    out.top += vertical;
    out.bottom -= vertical;
    if (out.right < out.left) out.right = out.left;
    if (out.bottom < out.top) out.bottom = out.top;
    return out;
}

RECT offsetRectCopy(const RECT& rect, int dx, int dy) {
    RECT out = rect;
    OffsetRect(&out, dx, dy);
    return out;
}

void ensureMainMenuBackgroundLoaded(AppState& state) {
    if (state.mainMenuBackground) return;

    const std::string backgroundPath =
        resolveProjectPath("assets/gui/main_menu_background.bmp");

    state.mainMenuBackground = reinterpret_cast<HBITMAP>(
        LoadImageW(nullptr,
                   utf8ToWide(backgroundPath).c_str(),
                   IMAGE_BITMAP,
                   0,
                   0,
                   LR_LOADFROMFILE | LR_CREATEDIBSECTION));
}

void drawMainMenuBackground(AppState& state, HDC hdc, const RECT& client) {
    ensureMainMenuBackgroundLoaded(state);
    if (!state.mainMenuBackground) return;

    BITMAP bitmap{};
    if (GetObject(state.mainMenuBackground, sizeof(bitmap), &bitmap) == 0) return;

    HDC memoryDc = CreateCompatibleDC(hdc);
    if (!memoryDc) return;

    HGDIOBJ oldBitmap = SelectObject(memoryDc, state.mainMenuBackground);
    SetStretchBltMode(hdc, HALFTONE);
    StretchBlt(hdc,
               client.left,
               client.top,
               std::max(1L, client.right - client.left),
               std::max(1L, client.bottom - client.top),
               memoryDc,
               0,
               0,
               bitmap.bmWidth,
               bitmap.bmHeight,
               SRCCOPY);
    SelectObject(memoryDc, oldBitmap);
    DeleteDC(memoryDc);
}

struct RectCursor {
    RECT remaining{};
};

RECT takeTop(RectCursor& cursor, int height, int gap = 0) {
    height = std::max(0, std::min(height, rectHeight(cursor.remaining)));
    RECT taken{cursor.remaining.left, cursor.remaining.top, cursor.remaining.right, cursor.remaining.top + height};
    cursor.remaining.top = std::min(cursor.remaining.bottom, taken.bottom + std::max(0, gap));
    return taken;
}

RECT takeRight(RectCursor& cursor, int width, int gap = 0) {
    width = std::max(0, std::min(width, rectWidth(cursor.remaining)));
    RECT taken{cursor.remaining.right - width, cursor.remaining.top, cursor.remaining.right, cursor.remaining.bottom};
    cursor.remaining.right = std::max(cursor.remaining.left, taken.left - std::max(0, gap));
    return taken;
}

PanelBounds buildPanelBounds(const RECT& outer, int titleHeight, int contentPadding, int titleGap) {
    PanelBounds panel;
    panel.outer = outer;
    panel.visible = rectWidth(outer) > 0 && rectHeight(outer) > 0;
    RECT inner = shrinkRect(outer, contentPadding, contentPadding);
    RectCursor cursor{inner};
    panel.title = takeTop(cursor, titleHeight, titleGap);
    panel.body = cursor.remaining;
    return panel;
}

RECT controlRectForCombo(const RECT& fieldRect, int popupHeight) {
    RECT combo = fieldRect;
    combo.bottom = combo.top + popupHeight;
    return combo;
}

RECT viewportRect(const AppState& state, const RECT& docRect, bool scrollable) {
    return scrollable ? offsetRectCopy(docRect, 0, -state.pageScrollY) : docRect;
}

// WM_WINDOWPOSCHANGED puede provocar un repintado antes de que termine el movimiento.
// Hasta entonces solo se puede dibujar lo permitido en ambas posiciones.
void restrictClipBeforeMove(HWND control, const RECT& destination, RECT visible) {
    OffsetRect(&visible, -destination.left, -destination.top);
    RECT current{};
    const int kind = GetWindowRgnBox(control, &current);
    if (kind == NULLREGION) return;
    if (kind == SIMPLEREGION) {
        IntersectRect(&visible, &visible, &current);
        if (EqualRect(&visible, &current)) return;
    }
    HRGN region = CreateRectRgnIndirect(&visible);
    if (region && !SetWindowRgn(control, region, FALSE)) DeleteObject(region);
}

PanelBounds projectPanelBounds(const AppState& state, const PanelBounds& panel, bool scrollable) {
    PanelBounds projected = panel;
    projected.outer = viewportRect(state, panel.outer, scrollable);
    projected.title = viewportRect(state, panel.title, scrollable);
    projected.body = viewportRect(state, panel.body, scrollable);
    return projected;
}

bool rectHasArea(const RECT& rect) {
    return rectWidth(rect) > 0 && rectHeight(rect) > 0;
}

class ScopedClipRect {
public:
    ScopedClipRect(HDC hdc, const RECT& rect) : hdc_(hdc), savedDc_(SaveDC(hdc)) {
        IntersectClipRect(hdc_, rect.left, rect.top, rect.right, rect.bottom);
    }

    ~ScopedClipRect() {
        RestoreDC(hdc_, savedDc_);
    }

private:
    HDC hdc_;
    int savedDc_ = 0;
};

bool compactCareerView(const AppState& state, const RECT& client) {
    return state.settings.visualProfile == VisualProfile::Compact ||
           client.bottom < scaleByDpi(state, 740) || client.right < scaleByDpi(state, 1180);
}

HeaderLayoutProfile buildHeaderLayout(const AppState& state, const RECT& client) {
    HeaderLayoutProfile layout;
    const int width = client.right - client.left;
    layout.sideWidth = width < 1240 ? kSideRailCompactWidth : kSideRailWideWidth;
    // El escudo ocupa el extremo derecho de la primera fila.
    const bool clubStyle = usesClubPageStyle(state.currentPage);
    layout.compact = clubStyle && state.career.myTeam && compactCareerView(state, client);
    if (layout.compact) {
        layout.sideWidth = 148;
        layout.buttonsTop = 70;
        layout.controlsBottom = 62;
        layout.shareTopRow = false;
        layout.buttonColumns = width < scaleByDpi(state, 860) ? 4 : 7;
        layout.buttonsBottom = layout.buttonsTop + (layout.buttonColumns == 4 ? 66 : 30);
        layout.topBarHeight = layout.buttonsBottom + 16;
        return layout;
    }
    layout.shareTopRow = !clubStyle && width >= 2260;
    layout.splitControls = width < 1540 || (clubStyle && width < scaleByDpi(state, 1500));
    layout.stackedControls = width < 1180 || (clubStyle && width < scaleByDpi(state, 960));

    if (layout.stackedControls) {
        layout.controlsBottom = 16 + kHeaderFieldHeight * 3 + kHeaderRowGap * 2 + kHeaderHintHeight + 6;
    } else if (layout.splitControls) {
        layout.controlsBottom = 16 + kHeaderFieldHeight * 2 + kHeaderRowGap + kHeaderHintHeight + 6;
    } else {
        layout.controlsBottom = 16 + kHeaderFieldHeight + kHeaderHintHeight + 6;
    }

    layout.buttonsTop = layout.shareTopRow ? 16 : layout.controlsBottom + 10;
    const int availableButtonRow = std::max(320, width - kWindowPadding * 2);
    const int fullButtonRowWidth = 156 + 112 + 112 + 126 + 138 + 154 + 94 + 10 * 6;
    const bool buttonsFit = clubStyle
        ? width >= scaleByDpi(state, fullButtonRowWidth + 2 * kWindowPadding)
        : availableButtonRow >= fullButtonRowWidth;
    const int buttonRows = buttonsFit ? 1 : 2;
    layout.buttonsBottom = layout.buttonsTop + kHeaderButtonHeight + (buttonRows - 1) * (kHeaderButtonHeight + kHeaderRowGap);

    if (width < 980) layout.metricColumns = 2;
    else if (width < 1280) layout.metricColumns = 3;
    else layout.metricColumns = kMetricCount;
    layout.metricRows = (kMetricCount + layout.metricColumns - 1) / layout.metricColumns;
    layout.metricTop = std::max(layout.controlsBottom, layout.buttonsBottom) + 16;
    layout.topBarHeight = layout.metricTop + layout.metricRows * kMetricHeight + (layout.metricRows - 1) * kMetricGap + 14;
    return layout;
}

PageLayoutProfile buildPageLayoutProfile(GuiPage page) {
    switch (page) {
        case GuiPage::MainMenu:
        case GuiPage::Settings:
        case GuiPage::Credits:
        case GuiPage::Saves:
            return {360, 320, 52, 360, 220, 220, 160, 148, 140};
        case GuiPage::NewCareer:
        case GuiPage::Dashboard:
            return {340, 300, 56, 348, 226, 166, 160, 148, 132};
        case GuiPage::Squad:
        case GuiPage::Youth:
            return {364, 320, 38, 312, 192, 258, 152, 148, 144};
        case GuiPage::Tactics:
            return {360, 320, 40, 336, 208, 240, 154, 152, 144};
        case GuiPage::Calendar:
            return {350, 310, 40, 320, 194, 220, 150, 148, 136};
        case GuiPage::League:
            return {350, 310, 42, 320, 194, 216, 150, 148, 136};
        case GuiPage::Transfers:
            return {340, 340, 30, 300, 202, 252, 160, 156, 150};
        case GuiPage::Finances:
            return {376, 330, 36, 308, 198, 238, 160, 152, 148};
        case GuiPage::Board:
            return {360, 320, 38, 312, 206, 236, 160, 152, 146};
        case GuiPage::News:
            return {404, 350, 32, 292, 194, 228, 166, 154, 150};
    }
    return PageLayoutProfile{};
}

bool pageUsesInsightStrip(const AppState& state) {
    if (state.currentPage == GuiPage::Dashboard) return true;
    if (!state.career.myTeam) return false;
    return state.currentPage == GuiPage::Transfers ||
           state.currentPage == GuiPage::Finances ||
           state.currentPage == GuiPage::Board;
}

const Team* previewSetupTeam(const AppState& state) {
    if (state.gameSetup.division.empty() || state.gameSetup.club.empty()) return nullptr;
    for (const auto& team : state.career.allTeams) {
        if (team.division == state.gameSetup.division && team.name == state.gameSetup.club) return &team;
    }
    return nullptr;
}

COLORREF setupStepAccent(bool completed, bool current) {
    if (completed) return kThemeAccentGreen;
    if (current) return kThemeWarning;
    return kThemeDanger;
}

int pulseFromRatio(long long current, long long good, long long dangerFloor) {
    if (current <= dangerFloor) return 6;
    if (current >= good) return 100;
    const long long span = std::max(1LL, good - dangerFloor);
    return clampValue(static_cast<int>((current - dangerFloor) * 100 / span), 0, 100);
}

std::vector<DashboardMetric> defaultMetrics() {
    return {
        {"Club", "Sin carrera", kThemeAccentBlue},
        {"Fecha", "Temporada 0 / Semana 0", kThemeAccent},
        {"Presupuesto", "$0", kThemeAccentGreen},
        {"Reputacion", "0", kThemeAccentBlue},
        {"Alertas", "0", kThemeWarning}
    };
}

// En una carrera activa los selectores de division y club estan bloqueados.
// La fila compacta muestra ambos junto al escudo y conserva el manager editable.
RECT compactManagerField(const AppState& state, const RECT& client) {
    const auto s = [&](int value) { return scaleByDpi(state, value); };
    const int left = std::min(s(360), static_cast<int>(client.right) / 4);
    const int width = std::min(s(238), static_cast<int>(client.right) / 6);
    return makeRect(left, s(34), width, s(26));
}

void drawCompactClubHeader(AppState& state, HDC dc, const RECT& client) {
    const auto s = [&](int value) { return scaleByDpi(state, value); };
    const auto manager = compactManagerField(state, client);
    const auto& team = *state.career.myTeam;
    const int saved = SaveDC(dc);
    if (!saved) return;
    SetBkMode(dc, TRANSPARENT);
    auto text = [&](const std::string& value, RECT area, HFONT font, COLORREF color) {
        SelectObject(dc, font);
        SetTextColor(dc, color);
        DrawTextW(dc, utf8ToWide(value).c_str(), -1, &area,
                  DT_LEFT | DT_VCENTER | DT_NOPREFIX | DT_SINGLELINE | DT_END_ELLIPSIS);
    };
    const RECT crest{s(16), s(13), s(65), s(62)};
    drawDashboardClubCrest(dc, crest, team.name);
    text(team.name, {s(72), s(14), manager.left - s(8), s(38)}, state.sectionFont, kThemeText);
    text(divisionDisplay(team.division), {s(72), s(38), manager.left - s(8), s(60)},
         state.font, RGB(106, 214, 174));

    const auto& metrics = state.currentModel.metrics;
    const int left = manager.right + s(14);
    const int gap = s(8);
    const int span = client.right - s(18) - left + gap;
    for (int index = 0; index < 4 && index + 1 < static_cast<int>(metrics.size()); ++index) {
        const auto& metric = metrics[index + 1];
        const RECT card{left + span * index / 4, s(14),
                        left + span * (index + 1) / 4 - gap, s(62)};
        drawRoundedPanel(dc, card, RGB(12, 32, 46), RGB(40, 65, 80), s(9));
        RECT accent{card.left + s(2), card.top + s(6), card.left + s(5), card.bottom - s(6)};
        SetDCBrushColor(dc, metric.accent);
        FillRect(dc, &accent, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        auto label = metric.label;
        auto value = metric.value;
        if (label == "Fecha") {
            label = footballito_calendar::isPreseason(state.career)
                ? (rectWidth(card) < s(125) ? "Pretemp." : "Pretemporada")
                : "T" + std::to_string(state.career.currentSeason) +
                  " / Sem " + std::to_string(state.career.currentWeek);
            value = footballito_calendar::leagueDateLabel(state.career.currentDate);
            if (rectWidth(card) < s(150) && footballito_calendar::isValidDate(state.career.currentDate)) {
                value.resize(value.rfind('/'));
            }
        }
        text(label, {card.left+s(12), s(16), card.right-s(5), s(36)}, state.font, kThemeMuted);
        text(value, {card.left+s(12), s(36), card.right-s(5), s(60)},
             span < s(580) ? state.font : state.sectionFont, kThemeText);
    }
    RestoreDC(dc, saved);
}

void drawTopMetrics(AppState& state, HDC hdc, const RECT& client) {
    const HeaderLayoutProfile header = buildHeaderLayout(state, client);
    const auto s = [&](int value) { return scaleByDpi(state, value); };
    std::vector<DashboardMetric> metrics = state.currentModel.metrics.empty() ? defaultMetrics() : state.currentModel.metrics;
    const int left = s(kWindowPadding + 6);
    const int gap = s(kMetricGap);
    const int width = std::max(s(header.metricColumns <= 2 ? 220 : 158),
                               static_cast<int>((client.right - left * 2 - gap * (header.metricColumns - 1)) / header.metricColumns));
    const int height = s(kMetricHeight);

    for (size_t i = 0; i < metrics.size() && i < 5; ++i) {
        const int row = static_cast<int>(i) / header.metricColumns;
        const int column = static_cast<int>(i) % header.metricColumns;
        const int top = s(header.metricTop) + row * (height + gap);
        RECT card{left + column * (width + gap), top, left + column * (width + gap) + width, top + height};
        if (usesClubPageStyle(state.currentPage)) {
            drawRoundedPanel(
                hdc,
                card,
                RGB(10, 30, 44),
                metrics[i].accent,
                s(12));

            const int saved = SaveDC(hdc);

            if (saved > 0) {
                RECT accent{
                    card.left + s(1),
                    card.top + s(3),
                    card.left + s(5),
                    card.bottom - s(3)
                };

                HBRUSH accentBrush =
                    CreateSolidBrush(metrics[i].accent);

                if (accentBrush) {
                    FillRect(hdc, &accent, accentBrush);
                    DeleteObject(accentBrush);
                }

                RECT iconRect{
                    card.left + s(12),
                    card.top + s(11),
                    card.left + s(53),
                    card.bottom - s(11)
                };

                drawRoundedPanel(
                    hdc,
                    iconRect,
                    RGB(13, 44, 61),
                    metrics[i].accent,
                    s(9));

                // FOOTBALLITO_SQUAD_VECTOR_ICONS_247
                // Iconos GDI escalables sin fuentes externas.
                const int cx = (iconRect.left + iconRect.right) / 2;
                const int cy = (iconRect.top + iconRect.bottom) / 2;

                HPEN iconPen = CreatePen(
                    PS_SOLID,
                    std::max(1, s(2)),
                    metrics[i].accent);

                HGDIOBJ oldPen = nullptr;

                if (iconPen) {
                    oldPen = SelectObject(hdc, iconPen);
                }

                HGDIOBJ oldBrush = SelectObject(
                    hdc,
                    GetStockObject(NULL_BRUSH));

                switch (i) {
                    case 0: {
                        // Club: grupo de jugadores.
                        Ellipse(hdc,
                            cx - s(4), cy - s(12),
                            cx + s(4), cy - s(4));

                        Ellipse(hdc,
                            cx - s(12), cy - s(5),
                            cx - s(6), cy + s(1));

                        Ellipse(hdc,
                            cx + s(6), cy - s(5),
                            cx + s(12), cy + s(1));

                        MoveToEx(hdc, cx - s(8), cy + s(11), nullptr);
                        LineTo(hdc, cx - s(8), cy + s(4));
                        LineTo(hdc, cx - s(4), cy);
                        LineTo(hdc, cx + s(4), cy);
                        LineTo(hdc, cx + s(8), cy + s(4));
                        LineTo(hdc, cx + s(8), cy + s(11));

                        MoveToEx(hdc, cx - s(14), cy + s(9), nullptr);
                        LineTo(hdc, cx - s(14), cy + s(4));

                        MoveToEx(hdc, cx + s(14), cy + s(9), nullptr);
                        LineTo(hdc, cx + s(14), cy + s(4));
                        break;
                    }

                    case 1: {
                        // Fecha: calendario.
                        RoundRect(hdc,
                            cx - s(12), cy - s(10),
                            cx + s(12), cy + s(12),
                            s(3), s(3));

                        MoveToEx(hdc, cx - s(12), cy - s(3), nullptr);
                        LineTo(hdc, cx + s(12), cy - s(3));

                        MoveToEx(hdc, cx - s(6), cy - s(13), nullptr);
                        LineTo(hdc, cx - s(6), cy - s(7));

                        MoveToEx(hdc, cx + s(6), cy - s(13), nullptr);
                        LineTo(hdc, cx + s(6), cy - s(7));

                        for (int x = -5; x <= 5; x += 10) {
                            for (int y = 3; y <= 8; y += 5) {
                                Rectangle(hdc,
                                    cx + s(x) - s(1),
                                    cy + s(y) - s(1),
                                    cx + s(x) + s(2),
                                    cy + s(y) + s(2));
                            }
                        }
                        break;
                    }

                    case 2: {
                        // Presupuesto: moneda.
                        Ellipse(hdc,
                            cx - s(12), cy - s(12),
                            cx + s(12), cy + s(12));

                        MoveToEx(hdc, cx, cy - s(9), nullptr);
                        LineTo(hdc, cx, cy + s(9));

                        MoveToEx(hdc, cx + s(6), cy - s(5), nullptr);
                        LineTo(hdc, cx - s(5), cy - s(5));
                        LineTo(hdc, cx - s(6), cy);
                        LineTo(hdc, cx + s(5), cy + s(2));
                        LineTo(hdc, cx + s(5), cy + s(6));
                        LineTo(hdc, cx - s(6), cy + s(6));
                        break;
                    }

                    case 3: {
                        // Reputacion: estrella.
                        POINT star[10] = {
                            {cx, cy - s(13)},
                            {cx + s(4), cy - s(4)},
                            {cx + s(13), cy - s(4)},
                            {cx + s(6), cy + s(2)},
                            {cx + s(9), cy + s(12)},
                            {cx, cy + s(6)},
                            {cx - s(9), cy + s(12)},
                            {cx - s(6), cy + s(2)},
                            {cx - s(13), cy - s(4)},
                            {cx - s(4), cy - s(4)}
                        };
                        Polygon(hdc, star, 10);
                        break;
                    }

                    case 4: {
                        // Alertas: campana.
                        Ellipse(hdc,
                            cx - s(3), cy - s(13),
                            cx + s(3), cy - s(7));

                        MoveToEx(hdc, cx - s(3), cy - s(9), nullptr);
                        LineTo(hdc, cx - s(8), cy - s(4));
                        LineTo(hdc, cx - s(8), cy + s(6));
                        LineTo(hdc, cx - s(12), cy + s(9));
                        LineTo(hdc, cx + s(12), cy + s(9));
                        LineTo(hdc, cx + s(8), cy + s(6));
                        LineTo(hdc, cx + s(8), cy - s(4));
                        LineTo(hdc, cx + s(3), cy - s(9));

                        Ellipse(hdc,
                            cx - s(3), cy + s(9),
                            cx + s(3), cy + s(13));
                        break;
                    }

                    default:
                        break;
                }

                if (oldBrush) {
                    SelectObject(hdc, oldBrush);
                }

                if (iconPen) {
                    if (oldPen) {
                        SelectObject(hdc, oldPen);
                    }
                    DeleteObject(iconPen);
                }

                SetBkMode(hdc, TRANSPARENT);

                RECT labelRect{
                    card.left + s(65),
                    card.top + s(7),
                    card.right - s(9),
                    card.top + s(29)
                };

                RECT valueRect{
                    card.left + s(65),
                    card.top + s(27),
                    card.right - s(9),
                    card.bottom - s(6)
                };

                SelectObject(
                    hdc,
                    state.font
                        ? state.font
                        : static_cast<HFONT>(
                            GetStockObject(DEFAULT_GUI_FONT)));

                SetTextColor(hdc, RGB(169, 196, 207));

                DrawTextW(
                    hdc,
                    utf8ToWide(metrics[i].label).c_str(),
                    -1,
                    &labelRect,
                    DT_LEFT | DT_VCENTER |
                    DT_SINGLELINE | DT_END_ELLIPSIS);

                SelectObject(
                    hdc,
                    state.sectionFont
                        ? state.sectionFont
                        : static_cast<HFONT>(
                            GetStockObject(DEFAULT_GUI_FONT)));

                SetTextColor(hdc, RGB(244, 249, 251));

                DrawTextW(
                    hdc,
                    utf8ToWide(metrics[i].value).c_str(),
                    -1,
                    &valueRect,
                    DT_LEFT | DT_VCENTER |
                    DT_SINGLELINE | DT_END_ELLIPSIS);

                RestoreDC(hdc, saved);
            }

        } else {

            drawRoundedPanel(hdc, card, RGB(11, 24, 33), RGB(35, 58, 74), s(14));

            RECT accent = card;
            accent.bottom = accent.top + s(6);
            HBRUSH accentBrush = CreateSolidBrush(metrics[i].accent);
            FillRect(hdc, &accent, accentBrush);
            DeleteObject(accentBrush);

            RECT labelRect{card.left + s(14), card.top + s(10), card.right - s(14), card.top + s(28)};
            RECT valueRect{card.left + s(14), card.top + s(28), card.right - s(14), card.bottom - s(10)};
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, kThemeMuted);
            HGDIOBJ oldFont = SelectObject(hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
            DrawTextW(hdc, utf8ToWide(metrics[i].label).c_str(), -1, &labelRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
            SetTextColor(hdc, kThemeText);
            DrawTextW(hdc, utf8ToWide(metrics[i].value).c_str(), -1, &valueRect, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS);
            SelectObject(hdc, oldFont);
        }
    }
}

int dashboardMetricColumnCount(const AppState& state, int width, bool compact) {
    if (width < scaleByDpi(state, 620)) return 2;
    return width < scaleByDpi(state, compact ? 760 : 1040) ? 3 : 5;
}

void drawCareerDashboardMetrics(AppState& state, HDC hdc, const RECT& client) {
    const auto s = [&](int value) { return scaleByDpi(state, value); };
    const bool compact = compactCareerView(state, client);
    const int padding = s(compact ? 14 : 24);
    const bool wideDashboard = client.right >= s(1380) && client.bottom >= s(650);
    const int sidebarWidth = wideDashboard ? s(196) : 0;
    const int sidebarGap = wideDashboard ? s(18) : 0;
    const int innerWidth = std::max(s(320),
        static_cast<int>(client.right) - padding * 2 - sidebarWidth - sidebarGap);
    const int contentWidth = std::min(innerWidth,
        clampValue(innerWidth, s(760), s(1680)));
    const int contentLeft = padding + sidebarWidth + sidebarGap +
        std::max(0, (innerWidth - contentWidth) / 2);
    const int contentTop = s(compact ? 10 : 32);
    const int titleHeight = s(compact ? 34 : 40);
    const int infoHeight = s(24);
    const int metricGap = s(12);
    const int metricHeight = s(64);
    const int metricColumns = dashboardMetricColumnCount(state, contentWidth, compact);
    const int metricWidth = std::max(
        s(120),
        (contentWidth - metricGap * (metricColumns - 1)) / metricColumns);
    const int metricsTop = contentTop + titleHeight + infoHeight + s(compact && !wideDashboard ? 8 : 14);

    const std::vector<DashboardMetric> metrics =
        state.currentModel.metrics.empty() ? defaultMetrics() : state.currentModel.metrics;

    // FOOTBALLITO_DASHBOARD_HEADER_BACKDROP_214B
    if (wideDashboard) {
        static HBITMAP dashboardBanner = static_cast<HBITMAP>(
            LoadImageW(
                nullptr,
                L"assets\\gui\\main_menu_background.bmp",
                IMAGE_BITMAP,
                0,
                0,
                LR_LOADFROMFILE | LR_CREATEDIBSECTION
            )
        );

        if (dashboardBanner) {
            BITMAP bitmap{};

            if (GetObjectW(
                    dashboardBanner,
                    sizeof(bitmap),
                    &bitmap) == sizeof(bitmap)) {

                const int imageWidth =
                    static_cast<int>(bitmap.bmWidth);

                const int imageHeight =
                    static_cast<int>(bitmap.bmHeight);

                RECT banner{
                    contentLeft + contentWidth * 55 / 100,
                    contentTop,
                    contentLeft + contentWidth,
                    contentTop + s(66)
                };

                const int destWidth =
                    banner.right - banner.left;

                const int destHeight =
                    banner.bottom - banner.top;

                if (imageWidth > 0 &&
                    imageHeight > 0 &&
                    destWidth > 0 &&
                    destHeight > 0) {

                    HDC imageDc = CreateCompatibleDC(hdc);

                    if (imageDc) {
                        HGDIOBJ oldBitmap = SelectObject(
                            imageDc,
                            dashboardBanner
                        );

                        if (oldBitmap && oldBitmap != HGDI_ERROR) {
                            // Usar int en todos los calculos.
                            const int sourceHeight = std::max(
                                1,
                                std::min(
                                    imageHeight,
                                    static_cast<int>(
                                        static_cast<long long>(imageWidth) *
                                        destHeight / destWidth
                                    )
                                )
                            );

                            const int sourceTop = std::max(
                                0,
                                (imageHeight - sourceHeight) / 2
                            );

                            const int oldMode =
                                SetStretchBltMode(hdc, HALFTONE);

                            StretchBlt(
                                hdc,
                                banner.left,
                                banner.top,
                                destWidth,
                                destHeight,
                                imageDc,
                                0,
                                sourceTop,
                                imageWidth,
                                sourceHeight,
                                SRCCOPY
                            );

                            SetStretchBltMode(hdc, oldMode);
                            SelectObject(imageDc, oldBitmap);
                        }

                        DeleteDC(imageDc);
                    }
                }
            }
        }
    }

    if (wideDashboard) {
        RECT rail{
            padding - s(8), s(14),
            padding + sidebarWidth - s(3),
            static_cast<int>(client.bottom) - s(14)
        };

        drawRoundedPanel(
            hdc, rail,
            RGB(9, 23, 33),
            RGB(36, 72, 77),
            s(16)
        );

        RECT brand{
            rail.left + s(16),
            rail.top + s(15),
            rail.right - s(8),
            rail.top + s(54)
        };

        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(100, 221, 168));

        HGDIOBJ oldFont = SelectObject(
            hdc,
            state.sectionFont ? state.sectionFont :
                static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT))
        );

        DrawTextW(
            hdc, gameWindowTitle().c_str(), -1, &brand,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE
        );

        SelectObject(
            hdc,
            state.font ? state.font :
                static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT))
        );

        SetTextColor(hdc, RGB(161, 184, 193));

        RECT subtitle{
            rail.left + s(16),
            rail.top + s(57),
            rail.right - s(10),
            rail.top + s(99)
        };

        DrawTextW(
            hdc, L"TU HISTORIA, TU CLUB", -1, &subtitle,
            DT_LEFT | DT_TOP | DT_WORDBREAK
        );

        SelectObject(hdc, oldFont);
    }

    // FOOTBALLITO_DASHBOARD_CLUB_CREST_208
    if (wideDashboard && state.career.myTeam) {
        const std::string& teamName = state.career.myTeam->name;

        RECT headerFrame{
            contentLeft,
            contentTop + s(1),
            contentLeft + s(66),
            contentTop + s(67)
        };

        drawRoundedPanel(
            hdc, headerFrame,
            RGB(12, 34, 50),
            RGB(58, 126, 167),
            s(16)
        );

        RECT headerCrest{
            headerFrame.left + s(5),
            headerFrame.top + s(5),
            headerFrame.right - s(5),
            headerFrame.bottom - s(5)
        };

        drawDashboardClubCrest(hdc, headerCrest, teamName);

        // Mostrar tambien el escudo en el resumen del club.
        if (contentWidth >= s(1260) &&
            state.summaryEdit &&
            IsWindow(state.summaryEdit) &&
            IsWindowVisible(state.summaryEdit)) {

            RECT textBounds{};

            if (GetWindowRect(state.summaryEdit, &textBounds)) {
                HWND parent = GetParent(state.summaryEdit);

                if (parent) {
                    MapWindowPoints(
                        nullptr,
                        parent,
                        reinterpret_cast<POINT*>(&textBounds),
                        2
                    );

                    RECT summaryFrame{
                        textBounds.left - s(99),
                        textBounds.top + s(12),
                        textBounds.left - s(10),
                        textBounds.top + s(101)
                    };

                    drawRoundedPanel(
                        hdc, summaryFrame,
                        RGB(11, 29, 43),
                        RGB(53, 115, 151),
                        s(14)
                    );

                    RECT summaryCrest{
                        summaryFrame.left + s(5),
                        summaryFrame.top + s(5),
                        summaryFrame.right - s(5),
                        summaryFrame.bottom - s(5)
                    };

                    drawDashboardClubCrest(
                        hdc, summaryCrest, teamName
                    );
                }
            }
        }
    }

    // FOOTBALLITO_DASHBOARD_PANEL_FRAMES_214B
    if (wideDashboard) {
        struct DashboardPanelChrome {
            HWND heading;
            HWND body;
            COLORREF accent;
        };

        const std::array<DashboardPanelChrome, 5> panels{{
            {state.summaryLabel, state.summaryEdit, RGB(64, 181, 143)},
            {state.transferLabel, state.transferList, RGB(62, 160, 221)},
            {state.tableLabel, state.tableList, RGB(223, 172, 70)},
            {state.detailLabel, state.detailEdit, RGB(83, 157, 226)},
            {state.squadLabel, state.squadList, RGB(88, 199, 153)}
        }};

        for (const auto& panel : panels) {
            if (!panel.heading || !panel.body ||
                !IsWindow(panel.heading) ||
                !IsWindow(panel.body) ||
                !IsWindowVisible(panel.heading) ||
                !IsWindowVisible(panel.body)) {
                continue;
            }

            HWND parent = GetParent(panel.heading);

            if (!parent || parent != GetParent(panel.body)) {
                continue;
            }

            RECT headingRect{};
            RECT bodyRect{};

            if (!GetWindowRect(panel.heading, &headingRect) ||
                !GetWindowRect(panel.body, &bodyRect)) {
                continue;
            }

            MapWindowPoints(
                nullptr,
                parent,
                reinterpret_cast<POINT*>(&headingRect),
                2
            );

            MapWindowPoints(
                nullptr,
                parent,
                reinterpret_cast<POINT*>(&bodyRect),
                2
            );

            RECT outline{
                std::min(headingRect.left, bodyRect.left) - s(3),
                headingRect.top - s(3),
                std::max(headingRect.right, bodyRect.right) + s(3),
                bodyRect.bottom + s(3)
            };

            if (outline.right <= outline.left ||
                outline.bottom <= outline.top) {
                continue;
            }

            HPEN pen = CreatePen(
                PS_SOLID,
                std::max(1, s(1)),
                RGB(45, 96, 129)
            );

            if (!pen) {
                continue;
            }

            HGDIOBJ oldPen = SelectObject(hdc, pen);
            HGDIOBJ oldBrush = SelectObject(
                hdc, GetStockObject(HOLLOW_BRUSH)
            );

            RoundRect(
                hdc,
                outline.left,
                outline.top,
                outline.right,
                outline.bottom,
                s(14),
                s(14)
            );

            SelectObject(hdc, oldPen);
            SelectObject(hdc, oldBrush);
            DeleteObject(pen);

            RECT underline{
                headingRect.left + s(2),
                headingRect.bottom + s(2),
                std::min(
                    headingRect.right,
                    headingRect.left + s(76)
                ),
                headingRect.bottom + s(5)
            };

            if (underline.bottom < bodyRect.top &&
                underline.right > underline.left) {

                HBRUSH brush = CreateSolidBrush(panel.accent);

                if (brush) {
                    FillRect(hdc, &underline, brush);
                    DeleteObject(brush);
                }
            }
        }
    }

    for (size_t i = 0; i < metrics.size() && i < 5; ++i) {
        const int row = static_cast<int>(i) / metricColumns;
        const int column = static_cast<int>(i) % metricColumns;
        RECT card{
            contentLeft + column * (metricWidth + metricGap),
            metricsTop + row * (metricHeight + metricGap),
            contentLeft + column * (metricWidth + metricGap) + metricWidth,
            metricsTop + row * (metricHeight + metricGap) + metricHeight
        };

        drawRoundedPanel(hdc, card, RGB(11, 30, 47), metrics[i].accent, s(14));

        RECT accent = card;
        accent.right = accent.left + s(5);
        HBRUSH accentBrush = CreateSolidBrush(metrics[i].accent);
        FillRect(hdc, &accent, accentBrush);
        DeleteObject(accentBrush);

        // FOOTBALLITO_DASHBOARD_METRIC_ICONS_212
        const bool showMetricIcon = metricWidth >= s(195);

        if (showMetricIcon) {
            RECT iconPanel{
                card.left + s(12),
                card.top + s(13),
                card.left + s(48),
                card.top + s(49)
            };

            drawRoundedPanel(
                hdc,
                iconPanel,
                RGB(13, 42, 57),
                metrics[i].accent,
                s(10)
            );

            const int cx = (iconPanel.left + iconPanel.right) / 2;
            const int cy = (iconPanel.top + iconPanel.bottom) / 2;

            const int savedDc = SaveDC(hdc);

            HPEN iconPen = CreatePen(
                PS_SOLID,
                std::max(1, s(2)),
                metrics[i].accent
            );

            SelectObject(hdc, iconPen);
            SelectObject(hdc, GetStockObject(HOLLOW_BRUSH));

            const auto line = [&](int x1, int y1, int x2, int y2) {
                MoveToEx(hdc, cx + s(x1), cy + s(y1), nullptr);
                LineTo(hdc, cx + s(x2), cy + s(y2));
            };

            if (i == 0) {
                // Club: grupo de personas
                Ellipse(
                    hdc,
                    cx - s(9), cy - s(10),
                    cx - s(2), cy - s(3)
                );

                Ellipse(
                    hdc,
                    cx + s(2), cy - s(10),
                    cx + s(9), cy - s(3)
                );

                line(-11, 9, -11, 1);
                line(-11, 1, -5, -2);
                line(-5, -2, -1, 2);
                line(-1, 2, -1, 9);
                line(1, 9, 1, 2);
                line(1, 2, 5, -2);
                line(5, -2, 11, 1);
                line(11, 1, 11, 9);
            }
            else if (i == 1) {
                // Presupuesto: monedas
                Ellipse(
                    hdc,
                    cx - s(10), cy - s(10),
                    cx + s(10), cy - s(3)
                );

                Ellipse(
                    hdc,
                    cx - s(10), cy - s(3),
                    cx + s(10), cy + s(4)
                );

                Ellipse(
                    hdc,
                    cx - s(10), cy + s(4),
                    cx + s(10), cy + s(11)
                );

                line(-10, -7, -10, 7);
                line(10, -7, 10, 7);
            }
            else if (i == 2) {
                // Edad media: persona
                Ellipse(
                    hdc,
                    cx - s(5), cy - s(11),
                    cx + s(5), cy - s(1)
                );

                line(-11, 10, -10, 4);
                line(-10, 4, -5, 0);
                line(-5, 0, 5, 0);
                line(5, 0, 10, 4);
                line(10, 4, 11, 10);
                line(-11, 10, 11, 10);
            }
            else if (i == 3) {
                // Forma media: barras de rendimiento
                Rectangle(
                    hdc,
                    cx - s(11), cy + s(2),
                    cx - s(6), cy + s(11)
                );

                Rectangle(
                    hdc,
                    cx - s(2), cy - s(4),
                    cx + s(3), cy + s(11)
                );

                Rectangle(
                    hdc,
                    cx + s(7), cy - s(11),
                    cx + s(12), cy + s(11)
                );
            }
            else if (i == 4) {
                // Alertas: campana
                Ellipse(
                    hdc,
                    cx - s(8), cy - s(10),
                    cx + s(8), cy + s(6)
                );

                line(-10, 7, 10, 7);
                line(-10, 7, -7, 3);
                line(10, 7, 7, 3);
                line(-3, 10, 3, 10);
                line(0, -13, 0, -10);
            }

            if (savedDc > 0) {
                RestoreDC(hdc, savedDc);
            }

            DeleteObject(iconPen);
        }

        const int metricTextInset = showMetricIcon ? s(59) : s(14);

        RECT labelRect{
            card.left + metricTextInset,
            card.top + s(10),
            card.right - s(10),
            card.top + s(28)
        };

        RECT valueRect{
            card.left + metricTextInset,
            card.top + s(28),
            card.right - s(10),
            card.bottom - s(10)
        };
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, kThemeMuted);
        HGDIOBJ oldFont =
            SelectObject(hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
        DrawTextW(hdc,
                  utf8ToWide(metrics[i].label).c_str(),
                  -1,
                  &labelRect,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
        SetTextColor(hdc, kThemeText);
        DrawTextW(hdc,
                  utf8ToWide(metrics[i].value).c_str(),
                  -1,
                  &valueRect,
                  DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, oldFont);
    }
}
std::vector<DashboardSpotlightCard> buildDashboardSpotlightCards(const AppState& state) {
    std::vector<DashboardSpotlightCard> cards;

    if (!state.career.myTeam) {
        const Team* setupTeam = previewSetupTeam(state);
        const bool divisionReady = !state.gameSetup.division.empty();
        const bool clubReady = setupTeam != nullptr;
        const bool managerReady = !state.gameSetup.manager.empty();
        const bool currentDivision = state.gameSetup.currentStep == 1;
        const bool currentClub = state.gameSetup.currentStep == 2;
        const bool currentManager = state.gameSetup.currentStep == 3 && !state.gameSetup.ready;
        cards.push_back({L"Paso 1 - Universo",
                         utf8ToWide(divisionReady ? divisionDisplay(state.gameSetup.division) : "Elige division"),
                         utf8ToWide(divisionReady ? "Division lista. Ya puedes pasar al club."
                                                  : "Selecciona la division para habilitar clubes y presupuesto."),
                         L"Click: elegir division",
                         setupStepAccent(divisionReady, currentDivision),
                         divisionReady ? 100 : 24,
                         InsightAction::FocusDivision});
        cards.push_back({L"Paso 2 - Proyecto",
                         utf8ToWide(clubReady ? setupTeam->name : "Club pendiente"),
                         utf8ToWide(clubReady ? ("Presupuesto " + formatMoneyValue(setupTeam->budget))
                                              : "Elige un club para ver presupuesto, contexto y estilo deportivo."),
                         L"Click: elegir club",
                         setupStepAccent(clubReady, currentClub),
                         clubReady ? 100 : (divisionReady ? 58 : 18),
                         InsightAction::FocusClub});
        cards.push_back({L"Paso 3 - Lanzamiento",
                         utf8ToWide(managerReady ? state.gameSetup.manager : "Manager pendiente"),
                         utf8ToWide(state.gameSetup.ready
                                        ? "Checklist completa. Nueva partida ya se puede iniciar."
                                        : (state.gameSetup.managerError.empty()
                                               ? "Escribe el nombre del manager para cerrar el flujo."
                                               : state.gameSetup.managerError)),
                         utf8ToWide(state.gameSetup.ready ? "Click: crear carrera" : "Click: escribir manager"),
                         setupStepAccent(managerReady, currentManager),
                         state.gameSetup.ready ? 100 : (managerReady ? 78 : 24),
                         state.gameSetup.ready ? InsightAction::StartCareer : InsightAction::FocusManager});
        return cards;
    }

    const Team& team = *state.career.myTeam;
    int injured = 0;
    int lowMorale = 0;
    int lowFitness = 0;
    for (const auto& player : team.players) {
        if (player.injured) injured++;
        if (player.happiness < 45) lowMorale++;
        if (!player.injured && player.fitness < 62) lowFitness++;
    }

    const int fieldSize = std::max(1, state.career.currentCompetitiveFieldSize());
    const int rank = std::max(1, state.career.currentCompetitiveRank());
    const int rankPulse = clampValue(100 - ((rank - 1) * 100 / std::max(1, fieldSize - 1)), 0, 100);
    const int squadPulse = clampValue(team.morale - injured * 7 - lowFitness * 3, 0, 100);
    const bool deskRankingObjective = boardObjectiveIsRanking(
        state.career.effectiveBoardMonthlyObjectiveType());
    const int deskPulse = state.career.boardMonthlyTarget > 0
        ? (deskRankingObjective
            ? (state.career.boardMonthlyProgress > 0
                ? clampValue(100 - std::max(0, state.career.boardMonthlyProgress - state.career.boardMonthlyTarget) * 18, 0, 100)
                : 0)
            : clampValue(state.career.boardMonthlyProgress * 100 / std::max(1, state.career.boardMonthlyTarget), 0, 100))
        : clampValue(state.career.boardConfidence, 0, 100);

    std::ostringstream competitiveValue;
    competitiveValue << "#" << rank << " de " << fieldSize;
    std::ostringstream competitiveDetail;
    competitiveDetail << "Puntos " << team.points
                      << " | DG " << (team.goalsFor - team.goalsAgainst)
                      << "\nObjetivo: "
                      << (state.career.boardMonthlyObjective.empty() ? "sin objetivo mensual" : state.career.boardMonthlyObjective);

    std::ostringstream squadValue;
    squadValue << "Moral " << team.morale << " | LES " << injured;
    std::ostringstream squadDetail;
    squadDetail << "Bajos de forma " << lowFitness
                << " | animos delicados " << lowMorale
                << "\nEntreno: " << team.trainingFocus;

    std::ostringstream deskDetail;
    deskDetail << "Shortlist " << state.career.scoutingShortlist.size()
               << " | directiva " << state.career.boardConfidence << "/100"
               << "\n" << (team.transferPolicy.empty() ? "Politica mixta" : team.transferPolicy);

    COLORREF squadAccent = injured >= 3 || lowFitness >= 4 ? kThemeWarning : kThemeAccentGreen;
    COLORREF deskAccent = team.budget < 0 ? kThemeDanger : kThemeAccent;
    cards.push_back({L"Pulso competitivo",
                     utf8ToWide(competitiveValue.str()),
                     utf8ToWide(competitiveDetail.str()),
                     L"Click: abrir liga",
                     kThemeAccentBlue,
                     rankPulse,
                     InsightAction::OpenLeague});
    cards.push_back({L"Vestuario y salud",
                     utf8ToWide(squadValue.str()),
                     utf8ToWide(squadDetail.str()),
                     L"Click: abrir plantilla",
                     squadAccent,
                     squadPulse,
                     InsightAction::OpenSquad});
    cards.push_back({L"Mesa del manager",
                     utf8ToWide(formatMoneyValue(team.budget)),
                     utf8ToWide(deskDetail.str()),
                     L"Click: abrir directiva",
                     deskAccent,
                     deskPulse,
                     InsightAction::OpenBoard});
    return cards;
}

std::vector<DashboardSpotlightCard> buildContextInsightCards(const AppState& state) {
    std::vector<DashboardSpotlightCard> cards;
    if (!state.career.myTeam) return cards;

    const Team& team = *state.career.myTeam;
    if (state.currentPage == GuiPage::Transfers) {
        int expiringContracts = 0;
        int wantsOut = 0;
        int injured = 0;
        int salaryHeavy = 0;
        for (const auto& player : team.players) {
            if (player.contractWeeks <= 12) ++expiringContracts;
            if (player.wantsToLeave) ++wantsOut;
            if (player.injured) ++injured;
            if (player.wage > std::max(25000LL, team.sponsorWeekly / 3)) ++salaryHeavy;
        }

        const int marketPressure = clampValue(expiringContracts * 11 + wantsOut * 15 +
                                              static_cast<int>(state.career.pendingTransfers.size()) * 9 + injured * 6,
                                              0,
                                              100);
        const int squadRisk = clampValue(salaryHeavy * 12 + injured * 8, 0, 100);
        cards.push_back({L"Presion de mercado",
                         utf8ToWide(std::to_string(expiringContracts + wantsOut) + " focos"),
                         utf8ToWide("Pendientes " + std::to_string(state.career.pendingTransfers.size()) +
                                    " | lesionados " + std::to_string(injured) +
                                    "\nContratos cortos " + std::to_string(expiringContracts) +
                                    " | salidas " + std::to_string(wantsOut)),
                         L"Click: actualizar radar",
                         marketPressure >= 65 ? kThemeWarning : kThemeAccentBlue,
                         marketPressure,
                         InsightAction::RefreshMarketPulse});
        cards.push_back({L"Caja y scouting",
                         utf8ToWide(formatMoneyValue(team.budget)),
                         utf8ToWide("Shortlist " + std::to_string(state.career.scoutingShortlist.size()) +
                                    " | jefe scouting " + std::to_string(team.scoutingChief) +
                                    "\nRed " + (team.scoutingRegions.empty() ? std::string("-") : joinStringValues(team.scoutingRegions, ", "))),
                         L"Click: lanzar scouting",
                         team.budget < 0 ? kThemeDanger : kThemeAccentGreen,
                         pulseFromRatio(team.budget, std::max(220000LL, team.sponsorWeekly * 5), -50000LL),
                         InsightAction::RunScouting});
        cards.push_back({L"Riesgo de plantilla",
                         utf8ToWide(std::to_string(squadRisk / 10) + "/10"),
                         utf8ToWide("Sueldos altos " + std::to_string(salaryHeavy) +
                                    " | lesionados " + std::to_string(injured) +
                                    "\nCompra con salida previa si la masa salarial ya esta tensa."),
                         L"Click: abrir salarios",
                         squadRisk >= 60 ? kThemeDanger : kThemeAccent,
                         100 - std::min(92, squadRisk),
                         InsightAction::OpenFinanceSalaries});
        return cards;
    }

    if (state.currentPage == GuiPage::Finances) {
        const WeeklyFinanceReport finance = finance_system::projectWeeklyReport(team);
        const int infraAverage = (team.youthFacilityLevel + team.trainingFacilityLevel + team.stadiumLevel +
                                  team.scoutingChief + team.performanceAnalyst + team.medicalTeam) / 6;
        const long long safeSponsor = std::max(1LL, finance.sponsorIncome);
        const int payrollLoad = clampValue(static_cast<int>(finance.wageBill * 100 / safeSponsor), 0, 180);
        cards.push_back({L"Caja operativa",
                         utf8ToWide(formatMoneyValue(finance.netCashFlow)),
                         utf8ToWide("Buffer " + formatMoneyValue(finance.transferBuffer) +
                                    " | deuda " + formatMoneyValue(team.debt) +
                                    "\nSponsor " + formatMoneyValue(finance.sponsorIncome) +
                                    " | bonos " + formatMoneyValue(finance.bonusIncome)),
                         L"Click: ver resumen",
                         finance.netCashFlow < 0 ? kThemeDanger : kThemeAccentGreen,
                         pulseFromRatio(finance.transferBuffer, std::max(180000LL, team.sponsorWeekly * 4), -80000LL),
                         InsightAction::OpenFinanceSummary});
        cards.push_back({L"Estructura salarial",
                         utf8ToWide(formatMoneyValue(finance.wageBill)),
                         utf8ToWide("Carga " + std::to_string(payrollLoad) + "% del sponsor semanal" +
                                    "\nRiesgo " + finance.riskLevel +
                                    " | taquilla " + formatMoneyValue(club_management::estimate(state.career,team).income)),
                         L"Click: ver salarios",
                         payrollLoad > 110 ? kThemeWarning : kThemeAccentBlue,
                         clampValue(118 - payrollLoad, 8, 100),
                         InsightAction::OpenFinanceSalaries});
        cards.push_back({L"Infraestructura",
                         utf8ToWide(std::to_string(infraAverage) + "/100"),
                         utf8ToWide("Cantera " + std::to_string(team.youthFacilityLevel) +
                                    " | entreno " + std::to_string(team.trainingFacilityLevel) +
                                    "\nEstadio " + std::to_string(team.stadiumLevel) +
                                    " | analisis " + std::to_string(team.performanceAnalyst)),
                         L"Click: ver infraestructura",
                         infraAverage >= 60 ? kThemeAccent : kThemeAccentBlue,
                         clampValue(infraAverage, 0, 100),
                         InsightAction::OpenFinanceInfrastructure});
        return cards;
    }

    if (state.currentPage == GuiPage::Board) {
        const int rank = std::max(1, state.career.currentCompetitiveRank());
        const int fieldSize = std::max(1, state.career.currentCompetitiveFieldSize());
        const int boardPulse = clampValue(state.career.boardConfidence, 0, 100);
        const bool boardRankingObjective = boardObjectiveIsRanking(
            state.career.effectiveBoardMonthlyObjectiveType());
        const int objectivePulse = state.career.boardMonthlyTarget > 0
            ? (boardRankingObjective
                ? (state.career.boardMonthlyProgress > 0
                    ? clampValue(100 - std::max(0, state.career.boardMonthlyProgress - state.career.boardMonthlyTarget) * 18, 0, 100)
                    : 0)
                : clampValue(state.career.boardMonthlyProgress * 100 / std::max(1, state.career.boardMonthlyTarget), 0, 100))
            : std::max(35, boardPulse);
        const int jobPulse = clampValue((team.jobSecurity + boardPulse) / 2, 0, 100);
        cards.push_back({L"Confianza directiva",
                         utf8ToWide(std::to_string(state.career.boardConfidence) + "/100"),
                         utf8ToWide("Esperan puesto " + std::to_string(state.career.boardExpectedFinish) +
                                    " | actual #" + std::to_string(rank) +
                                    "\nAdvertencias " + std::to_string(state.career.boardWarningWeeks) +
                                    " | campo " + std::to_string(fieldSize)),
                         L"Click: ver resumen",
                         state.career.boardConfidence < 35 ? kThemeDanger : kThemeAccentGreen,
                         boardPulse,
                         InsightAction::OpenBoardSummary});
        cards.push_back({L"Objetivo mensual",
                         utf8ToWide(state.career.boardMonthlyTarget > 0
                                        ? std::to_string(state.career.boardMonthlyProgress) + "/" + std::to_string(state.career.boardMonthlyTarget)
                                        : "Sin target"),
                         utf8ToWide((state.career.boardMonthlyObjective.empty() ? std::string("Sin objetivo dinamico")
                                                                                 : state.career.boardMonthlyObjective) +
                                    "\nDeadline sem " + std::to_string(state.career.boardMonthlyDeadlineWeek)),
                         L"Click: ver objetivos",
                         objectivePulse < 45 ? kThemeWarning : kThemeAccentBlue,
                         objectivePulse,
                         InsightAction::OpenBoardObjectives});
        cards.push_back({L"Presion del cargo",
                         utf8ToWide(std::to_string(team.jobSecurity) + "/100"),
                         utf8ToWide("Prestigio " + std::to_string(team.clubPrestige) +
                                    " | DT " + team.headCoachName +
                                    "\nPolitica " + (team.transferPolicy.empty() ? std::string("Mixta") : team.transferPolicy)),
                         L"Click: ver historial",
                         team.jobSecurity < 35 ? kThemeDanger : kThemeAccent,
                         jobPulse,
                         InsightAction::OpenBoardHistory});
    }

    return cards;
}

void rememberInsightHotspot(AppState& state, const RECT& rect, const DashboardSpotlightCard& card) {
    if (card.action == InsightAction::None) return;
    InsightHotspot hotspot;
    hotspot.rect = rect;
    hotspot.action = card.action;
    hotspot.hint = card.actionHint;
    state.insightHotspots.push_back(hotspot);
}

void drawInsightCard(AppState& state, HDC hdc, const RECT& cardRect, const DashboardSpotlightCard& card) {
    const auto s = [&](int value) { return scaleByDpi(state, value); };
    const bool hasAction = card.action != InsightAction::None && !card.actionHint.empty();

    drawRoundedPanel(hdc, cardRect, RGB(13, 26, 35), RGB(37, 62, 78), s(16));

    RECT accent = cardRect;
    accent.bottom = accent.top + s(6);
    HBRUSH accentBrush = CreateSolidBrush(card.accent);
    FillRect(hdc, &accent, accentBrush);
    DeleteObject(accentBrush);

    RECT labelRect{cardRect.left + s(14), cardRect.top + s(8), cardRect.right - s(14), cardRect.top + s(26)};
    RECT actionRect{labelRect.left, cardRect.bottom - s(33), labelRect.right, cardRect.bottom - s(16)};
    RECT trackRect{labelRect.left, cardRect.bottom - s(12), labelRect.right, cardRect.bottom - s(6)};
    const LONG contentBottom = hasAction ? actionRect.top : trackRect.top - s(3);
    RECT valueRect{labelRect.left, labelRect.bottom, labelRect.right, std::min(contentBottom, labelRect.bottom + s(26))};
    RECT detailRect{labelRect.left, valueRect.bottom + s(2), labelRect.right, contentBottom};

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, kThemeMuted);
    HGDIOBJ oldFont = SelectObject(hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
    DrawTextW(hdc, card.label.c_str(), -1, &labelRect, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);

    SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
    SetTextColor(hdc, kThemeText);
    DrawTextW(hdc, card.value.c_str(), -1, &valueRect, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);

    SelectObject(hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
    SetTextColor(hdc, RGB(204, 219, 228));
    if (detailRect.bottom - detailRect.top >= s(16)) {
        DrawTextW(hdc, card.detail.c_str(), -1, &detailRect, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
    }

    if (hasAction) {
        SetTextColor(hdc, card.accent);
        DrawTextW(hdc, card.actionHint.c_str(), -1, &actionRect, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        rememberInsightHotspot(state, cardRect, card);
    }

    drawRoundedPanel(hdc, trackRect, RGB(19, 35, 45), RGB(39, 61, 74), s(8));
    RECT fill = trackRect;
    fill.left += 1;
    fill.top += 1;
    fill.bottom -= 1;
    const int pulseWidth = std::max(s(8),
                                    static_cast<int>((trackRect.right - trackRect.left - 2) *
                                                     clampValue(card.pulse, 0, 100) / 100));
    fill.right = std::min(trackRect.right - 1, fill.left + pulseWidth);
    drawRoundedPanel(hdc, fill, card.accent, card.accent, s(7));
    SelectObject(hdc, oldFont);
}

void drawDashboardSpotlights(AppState& state, HDC hdc, const RECT& band) {
    if (IsRectEmpty(&band)) return;

    const auto s = [&](int value) { return scaleByDpi(state, value); };
    const std::vector<DashboardSpotlightCard> cards = buildDashboardSpotlightCards(state);
    if (cards.empty()) return;

    const int width = band.right - band.left;
    const int height = band.bottom - band.top;
    const int gap = s(14);
    const int columns = width < s(900) ? 2 : 3;
    const int rows = static_cast<int>((cards.size() + columns - 1) / columns);
    const int cardWidth = std::max(s(210), (width - gap * (columns - 1)) / columns);
    const int cardHeight = std::max(s(64), (height - gap * (rows - 1)) / rows);

    for (size_t i = 0; i < cards.size(); ++i) {
        const int row = static_cast<int>(i) / columns;
        const int column = static_cast<int>(i) % columns;
        RECT card{
            band.left + column * (cardWidth + gap),
            band.top + row * (cardHeight + gap),
            std::min(band.right, band.left + column * (cardWidth + gap) + cardWidth),
            std::min(band.bottom, band.top + row * (cardHeight + gap) + cardHeight)
        };
        drawInsightCard(state, hdc, card, cards[i]);
    }
}

int contextInsightColumns(const AppState& state, int width) {
    if (width >= scaleByDpi(state, 650)) return 3;
    return width >= scaleByDpi(state, 465) ? 2 : 1;
}

void drawContextSpotlights(AppState& state, HDC hdc, const RECT& band) {
    if (IsRectEmpty(&band)) return;

    const auto s = [&](int value) { return scaleByDpi(state, value); };
    const std::vector<DashboardSpotlightCard> cards = buildContextInsightCards(state);
    if (cards.empty()) return;

    const int width = band.right - band.left;
    const int height = band.bottom - band.top;
    const int gap = s(14);
    const int columns = contextInsightColumns(state, width);
    const int rows = static_cast<int>((cards.size() + columns - 1) / columns);
    const int cardWidth = std::max(s(196), (width - gap * (columns - 1)) / columns);
    const int cardHeight = std::max(s(62), (height - gap * (rows - 1)) / rows);

    for (size_t i = 0; i < cards.size(); ++i) {
        const int row = static_cast<int>(i) / columns;
        const int column = static_cast<int>(i) % columns;
        RECT card{
            band.left + column * (cardWidth + gap),
            band.top + row * (cardHeight + gap),
            std::min(band.right, band.left + column * (cardWidth + gap) + cardWidth),
            std::min(band.bottom, band.top + row * (cardHeight + gap) + cardHeight)
        };
        drawInsightCard(state, hdc, card, cards[i]);
    }
}

std::wstring shortPlayerLabel(const std::string& name) {
    // Acortar después de convertir para conservar las iniciales acentuadas.
    const auto label = utf8ToWide(trim(name));
    const auto space = label.find_last_of(L' ');
    if (space == std::wstring::npos) return label;
    return label.substr(0, 1) + L". " + label.substr(space + 1);
}

void drawTacticsBoard(const AppState& state, HDC hdc) {
    if (!state.career.myTeam) return;
    const Team& team = *state.career.myTeam;
    const auto board = tacticsBoardLayout(state);
    if (!rectHasArea(board.field)) return;
    const auto s = [&](int n) { return scaleByDpi(state, n); };
    const int saved = SaveDC(hdc);
    if (!saved) return;
    SetBkMode(hdc, TRANSPARENT);
    auto label = [&](RECT rect, const std::wstring& text, COLORREF color, UINT align, HFONT font) {
        if (!rectHasArea(rect)) return;
        SelectObject(hdc, font);
        SetTextColor(hdc, color);
        DrawTextW(hdc, text.c_str(), -1, &rect,
                  align | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    };
    const auto& pointer = state.tacticsPointer;
    const int source = pointer.selected >= 0 && !pointer.dragging ? pointer.selected : pointer.pressed;
    const int preview = pointer.target != source ? pointer.target : -1;
    const auto advice = buildTacticsAdvice(state, source, preview);
    const auto& cards = advice.cards;
    const int suggested = preview < 0 && !pointer.dragging ? advice.suggested : -1;
    const COLORREF mint = RGB(104, 228, 195), gold = RGB(255, 207, 98), white = RGB(242, 249, 249);
    const COLORREF warning = RGB(255, 153, 121), blue = RGB(127, 205, 255);
    const auto number = [](int n) { return std::to_wstring(n); };
    const auto* player = source >= 0 ? cards[source].player : nullptr;
    const auto* other = preview >= 0 ? cards[preview].player : nullptr;
    const bool narrow = rectWidth(board.header) < s(520);
    std::wstring title = utf8ToWide(tacticsFormation(state));
    if (player) {
        title = utf8ToWide(player->name);
        if (other) {
            if (narrow) title = shortPlayerLabel(player->name);
            title += L"   \u2194   " + (narrow ? shortPlayerLabel(other->name) : utf8ToWide(other->name));
        } else {
            title += L"   |   " + utf8ToWide(normalizePosition(player->position)) +
                     L"   Media " + number(player->skill) + L"   Físico " + number(player->fitness);
            if (cards[source].tired) title += L"   ·   Cansado";
            if (cards[source].misplaced) title += L"   ·   Fuera de posición";
        }
    } else if (state.tacticLineupDraftDirty) {
        title += rectWidth(board.header) < s(250) ? L"   |   Borrador" : L"    |    Cambios sin aplicar";
    } else {
        title += L"    |    " + utf8ToWide(tacticMentalityLabel(team)) +
                 L"    |    " + number(advice.starters) + L" titulares" +
                 L"    |    Presi\u00f3n " + number(team.pressingIntensity) + L"/5";
    }
    label(board.header, title, player || state.tacticLineupDraftDirty ? gold : mint, DT_LEFT, state.sectionFont);

    std::wstring hint;
    COLORREF hintColor = mint;
    if (!player) {
        hint = L"Media del XI  " + number(advice.averageSkill) + L"     Físico  " + number(advice.averageFitness);
        if (advice.unavailable) hint += L"    |    No disponibles  " + number(advice.unavailable);
        if (advice.tired) hint += L"    |    Con fatiga  " + number(advice.tired);
        if (advice.misplaced) hint += L"    |    Fuera de posición  " + number(advice.misplaced);
        if (advice.unavailable || advice.misplaced || advice.tired) hintColor = gold;
        else hint += L"    |    Elige un titular para ver su relevo";
    } else if (!cards[source].available || (other && !cards[preview].available)) {
        hint = L"Jugador no disponible. Revisa la convocatoria antes de aplicar.";
        hintColor = warning;
    } else if (preview >= 0 && !other) {
        hint = L"Puesto libre";
    } else if (other && ((source < 11) == (preview < 11))) {
        hint = source < 11 ? L"Intercambio de puestos" : L"Reordenar suplentes";
        if (advice.swapMisplaced) {
            hint += L"    |    Al menos un jugador quedaría fuera de posición";
            hintColor = warning;
        }
    } else if (other || suggested >= 0) {
        const int starter = source < 11 ? source : preview;
        const int bench = suggested >= 0 ? suggested : (source < 11 ? preview : source);
        const Player& out = *cards[starter].player;
        const Player& in = *cards[bench].player;
        if (suggested >= 0) {
            hint = L"Relevo sugerido   " + shortPlayerLabel(in.name);
            hintColor = blue;
        } else {
            hint = utf8ToWide(cards[starter].slot);
        }
        hint += L"    |    Media " + number(out.skill) + L" \u2192 " + number(in.skill) +
                L"     Físico " + number(out.fitness) + L" \u2192 " + number(in.fitness);
        if (advice.swapMisplaced) hint += L"    |    Fuera de posición";
        if (cards[bench].tired) hint += L"    |    Con fatiga";
        if (advice.swapMisplaced || cards[bench].tired) hintColor = warning;
        if (suggested >= 0 && rectWidth(board.advice) >= s(745)) hint += L"    |    Pulsa la tarjeta azul";
    } else if (source >= 11) {
        hint = L"Pasa el ratón por un titular para comparar el cambio.";
    } else {
        hint = L"Sin relevo descansado para " + utf8ToWide(cards[source].slot) + L" en el banco.";
    }
    drawRoundedPanel(hdc, board.advice, RGB(16, 42, 53), RGB(36, 69, 82), s(9));
    label(shrinkRect(board.advice, s(10), 0), hint, hintColor, DT_LEFT, state.font);

    drawRoundedPanel(hdc, board.field, RGB(11, 55, 43), RGB(45, 107, 81), s(12));
    const RECT pitch = shrinkRect(board.field, s(5), s(5));
    drawPitchOverlay(hdc, pitch);
    RECT pitchPlan{pitch.left + s(12), pitch.top + s(8), pitch.right - s(12), pitch.top + s(30)};
    const std::wstring plan = L"PLAN DE PARTIDO  ·  " + utf8ToWide(tacticMentalityLabel(team)) +
                              L"   |   Presi\u00f3n " + number(team.pressingIntensity) + L"/5" +
                              L"   |   Ritmo " + number(team.tempo) + L"/5" +
                              L"   |   L\u00ednea " + number(team.defensiveLine) + L"/5";
    drawRoundedPanel(hdc, pitchPlan, RGB(8, 50, 40), RGB(71, 150, 111), s(6));
    label(pitchPlan, plan, RGB(211, 244, 224), DT_LEFT, state.font);
    RECT benchTitle = board.bench;
    benchTitle.bottom = board.slots[11].top;
    label(benchTitle, L"Suplentes   " + std::to_wstring(state.tacticLineupDraftBench.size()) + L"/7",
          mint, DT_CENTER, state.sectionFont);

    for (int i = 0; i < static_cast<int>(board.slots.size()); ++i) {
        const auto& card = cards[i];
        const auto* player = card.player;
        const bool starter = i < 11;
        const bool selected = source == i;
        const bool target = preview == i;
        const bool recommended = suggested == i;
        const bool unavailable = player && !card.available;
        const bool alert = unavailable || card.tired || card.misplaced;
        const RECT box = board.slots[i];
        const COLORREF bg = selected ? RGB(115, 79, 18) : target ? RGB(10, 111, 93) :
                            recommended ? RGB(22, 83, 138) :
                            starter ? RGB(10, 35, 35) : RGB(21, 43, 58);
        const COLORREF outline = selected ? gold : target ? mint :
                                 recommended ? blue : alert ? warning :
                                 starter ? RGB(68, 128, 102) : RGB(51, 82, 101);
        drawRoundedPanel(hdc, box, bg, outline, s(10));
        std::wstring name = player ? std::to_wstring(player->shirtNumber) + L"  " + shortPlayerLabel(player->name) : L"Libre";
        if (player && state.career.myTeam && state.career.myTeam->captain==player->name) name=L"C · "+name;
        if (alert) name = L"!  " + name;
        const auto position = starter ? card.slot.substr(0, 3) :
                              player ? normalizePosition(player->position) : std::string();
        const auto accent = unavailable || card.misplaced ? warning : selected || target || recommended ? white :
                            position == "ARQ" ? RGB(126, 194, 255) : position == "DEF" ? mint :
                            position == "MED" ? gold : RGB(255, 155, 116);
        const std::wstring skill = unavailable ? L"X" : player ? std::to_wstring(player->skill) : L"--";
        RECT text = shrinkRect(box, s(4), s(1));
        if (player && rectHeight(box) >= s(22)) {
            RECT bar{box.left + s(7), box.bottom - s(5), box.right - s(7), box.bottom - s(2)};
            text.bottom = bar.top;
            const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
            SetDCBrushColor(hdc, RGB(45, 70, 80));
            FillRect(hdc, &bar, brush);
            if (!unavailable) {
                bar.right = bar.left + MulDiv(rectWidth(bar), std::clamp(player->fitness, 0, 100), 100);
                SetDCBrushColor(hdc, card.tired ? warning : mint);
                FillRect(hdc, &bar, brush);
            }
        }
        if (starter) {
            RECT role = text;
            text.bottom = role.top = (text.top + text.bottom) / 2;
            label(text, name, white, DT_CENTER, state.font);
            const auto slot = player && !player->specificPosition.empty() && player->specificPosition!=player->position
                ? card.slot + " / "+player->specificPosition : card.slot;
            const std::string duty = player && !player->roleDuty.empty() ? player->roleDuty : "Equilibrado";
            const std::string shortDuty = duty == "Defensa" ? "DEF" :
                                          duty == "Ataque" ? "ATA" :
                                          duty == "Apoyo" ? "APO" : "EQ";
            label(role, utf8ToWide(slot + " · " + shortDuty) + L"  ·  " + skill,
                  accent, DT_CENTER, state.font);
        } else {
            if (rectWidth(text) >= s(135)) {
                RECT role = text;
                role.right = role.left + s(39);
                label(role, utf8ToWide(position), accent, DT_LEFT, state.font);
                text.left = role.right;
            }
            RECT rating = text;
            rating.left = rating.right - s(24);
            text.right = rating.left;
            label(text, name, white, DT_LEFT, state.font);
            label(rating, skill, accent, DT_RIGHT, state.font);
        }
    }
    RestoreDC(hdc, saved);
}

void setLabelFont(HWND hwnd, HFONT font) {
    if (hwnd && font) {
        SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
}

void setControlFont(HWND hwnd, HFONT font) {
    if (hwnd && font) {
        SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
}

void showActionButtonsForPage(AppState& state) {
    struct Mapping {
        HWND hwnd;
        std::vector<GuiPage> pages;
    };
    const std::vector<Mapping> mappings = {
        {state.scoutActionButton, {GuiPage::Transfers, GuiPage::Dashboard, GuiPage::Youth, GuiPage::News}},
        {state.shortlistButton, {GuiPage::Transfers}},
        {state.followShortlistButton, {GuiPage::Transfers, GuiPage::News}},
        {state.buyButton, {GuiPage::Transfers, GuiPage::Tactics}},
        {state.preContractButton, {GuiPage::Transfers}},
        {state.loanButton, {GuiPage::Transfers, GuiPage::Squad, GuiPage::Youth, GuiPage::Tactics}},
        {state.renewButton, {GuiPage::Squad, GuiPage::Finances, GuiPage::Tactics, GuiPage::Calendar, GuiPage::League}},
        {state.sellButton, {GuiPage::Squad, GuiPage::Transfers, GuiPage::Tactics}},
        {state.planButton, {GuiPage::Squad, GuiPage::Tactics, GuiPage::Calendar}},
        {state.individualTrainingButton, {GuiPage::Squad, GuiPage::Youth}},
        {state.instructionButton, {GuiPage::Tactics, GuiPage::Calendar, GuiPage::Dashboard, GuiPage::Squad, GuiPage::Youth, GuiPage::Board, GuiPage::News}},
        {state.youthUpgradeButton, {GuiPage::Youth, GuiPage::Finances, GuiPage::Board}},
        {state.trainingUpgradeButton, {GuiPage::Tactics, GuiPage::Finances, GuiPage::Board}},
        {state.scoutingUpgradeButton, {GuiPage::Transfers, GuiPage::Finances, GuiPage::Board}},
        {state.stadiumUpgradeButton, {GuiPage::Finances, GuiPage::Board}}
    };

    bool hasCareer = state.career.myTeam != nullptr;
    const bool actionsEnabled = !state.actionInProgress;
    for (const auto& mapping : mappings) {
        bool visible = hasCareer && std::find(mapping.pages.begin(), mapping.pages.end(), state.currentPage) != mapping.pages.end();
        if (mapping.hwnd == state.planButton && state.currentPage == GuiPage::Calendar) {
            visible = visible && footballito_calendar::isPreseason(state.career);
        }
        setControlVisibility(state, mapping.hwnd, visible);
        // La seleccion de la tabla tambien cambia sin reconstruir la pagina.
        // syncTransferPlayerControls controla el estado de Shortlist en Fichajes.
        if (visible && mapping.hwnd == state.shortlistButton) continue;
        const bool needsTarget = state.currentPage == GuiPage::Transfers &&
            (mapping.hwnd == state.buyButton || mapping.hwnd == state.loanButton ||
             mapping.hwnd == state.preContractButton);
        const bool needsPlayer = mapping.hwnd == state.individualTrainingButton ||
            (state.currentPage == GuiPage::Youth &&
             (mapping.hwnd == state.loanButton || mapping.hwnd == state.instructionButton));
        const bool hasPlayer = !needsPlayer || !state.selectedPlayerName.empty();
        EnableWindow(mapping.hwnd, visible && actionsEnabled && hasPlayer && (!needsTarget || !state.selectedTransferPlayer.empty()));
    }
}

void setMenuButtonsVisible(AppState& state, bool visible) {
    setControlVisibility(state, state.menuContinueButton, visible);
    setControlVisibility(state, state.menuPlayButton, visible);
    setControlVisibility(state, state.menuSettingsButton, visible);
    setControlVisibility(state, state.menuLoadButton, visible);
    setControlVisibility(state, state.menuDeleteSaveButton, visible);
    setControlVisibility(state, state.menuCreditsButton, visible);
    setControlVisibility(state, state.menuExitButton, visible);
    setControlVisibility(state, state.menuBackButton, visible);
    setControlVisibility(state, state.menuVolumeButton, visible);
    setControlVisibility(state, state.menuDifficultyButton, visible);
    setControlVisibility(state, state.menuSpeedButton, visible);
    setControlVisibility(state, state.menuSimulationButton, visible);
    setControlVisibility(state, state.menuLanguageButton, visible);
    setControlVisibility(state, state.menuTextSpeedButton, visible);
    setControlVisibility(state, state.menuVisualButton, visible);
    setControlVisibility(state, state.menuMusicModeButton, visible);
    setControlVisibility(state, state.menuAudioFadeButton, visible);
    setControlVisibility(state, state.menuApplySettingsButton, visible);
    setControlVisibility(state, state.menuResetSettingsButton, visible);
}

void updateFrontendMenuButtonLabels(AppState& state) {
    if (state.menuContinueButton) setWindowTextUtf8(state.menuContinueButton, "Continuar");
    if (state.menuPlayButton) setWindowTextUtf8(state.menuPlayButton, "Jugar");
    if (state.menuSettingsButton) setWindowTextUtf8(state.menuSettingsButton, "Opciones");
    if (state.menuLoadButton) setWindowTextUtf8(state.menuLoadButton, state.currentPage == GuiPage::Saves ? "Abrir seleccionado" : "Cargar partida");
    if (state.menuDeleteSaveButton) setWindowTextUtf8(state.menuDeleteSaveButton, state.currentPage == GuiPage::Saves ? "Borrar seleccionado" : "Borrar guardado");
    if (state.menuCreditsButton) setWindowTextUtf8(state.menuCreditsButton, "Creditos");
    if (state.menuExitButton) setWindowTextUtf8(state.menuExitButton, "Salir");
    if (state.menuBackButton) setWindowTextUtf8(state.menuBackButton, "Volver");
    if (state.menuVolumeButton) {
        setWindowTextUtf8(state.menuVolumeButton, "Volumen: " + game_settings::volumeLabel(state.settings.volume));
    }
    if (state.menuDifficultyButton) {
        setWindowTextUtf8(state.menuDifficultyButton,
                          "Dificultad: " + game_settings::difficultyLabel(state.settings.difficulty));
    }
    if (state.menuSpeedButton) {
        setWindowTextUtf8(state.menuSpeedButton,
                          "Velocidad: " + game_settings::simulationSpeedLabel(state.settings.simulationSpeed));
    }
    if (state.menuSimulationButton) {
        setWindowTextUtf8(state.menuSimulationButton,
                          "Simulacion: " + game_settings::simulationModeLabel(state.settings.simulationMode));
    }
    if (state.menuLanguageButton) {
        setWindowTextUtf8(state.menuLanguageButton,
                          "Idioma: " + game_settings::languageLabel(state.settings.language));
    }
    if (state.menuTextSpeedButton) {
        setWindowTextUtf8(state.menuTextSpeedButton,
                          "Texto: " + game_settings::textSpeedLabel(state.settings.textSpeed));
    }
    if (state.menuVisualButton) {
        setWindowTextUtf8(state.menuVisualButton,
                          "Visual: " + game_settings::visualProfileLabel(state.settings.visualProfile));
    }
    if (state.menuMusicModeButton) {
        setWindowTextUtf8(state.menuMusicModeButton,
                          "Musica: " + game_settings::menuMusicModeLabel(state.settings.menuMusicMode));
    }
    if (state.menuAudioFadeButton) {
        setWindowTextUtf8(state.menuAudioFadeButton,
                          "Audio: " + game_settings::menuAudioFadeLabel(state.settings.menuAudioFade));
    }
    if (state.menuApplySettingsButton) {
        setWindowTextUtf8(state.menuApplySettingsButton, state.settingsDirty ? "Aplicar ajustes *" : "Aplicado");
    }
    if (state.menuResetSettingsButton) setWindowTextUtf8(state.menuResetSettingsButton, "Restaurar");
}

}  // namespace

// Layout helper para el menú principal rediseñado: título grande y botones verticales centrados.
void layoutMainMenuPanel(AppState& state, const RECT& client) {
    const auto s = [&](int value) { return scaleByDpi(state, value); };

    // La portada utiliza dos zonas: acciones principales a la izquierda
    // e informacion contextual pintada directamente a la derecha.
    const int clientWidth = std::max(1, static_cast<int>(client.right - client.left));
    const int clientHeight = std::max(1, static_cast<int>(client.bottom - client.top));
    const int outerPadding = clientWidth < s(1180) ? s(30) : s(54);
    const int bottomReserve = s(70);
    const int availableWidth = std::max(s(720), clientWidth - outerPadding * 2);
    const int menuPanelWidth = std::min(s(720), std::max(s(560), availableWidth * 58 / 100));
    const int buttonWidth = std::min(s(620), menuPanelWidth - s(72));
    const int menuTopReserve = clientHeight < s(760) ? s(280) : s(300);
    const int buttonGap = clientHeight < s(760) ? s(6) : s(11);
    const int usableButtonHeight = std::max(s(220), clientHeight - menuTopReserve - bottomReserve);
    const int buttonHeight = clampValue((usableButtonHeight - 5 * buttonGap) / 6, s(36), s(66));

    const int actionLeft = std::max(outerPadding, (clientWidth - buttonWidth) / 2);
    const int headerBottom = menuTopReserve;
    const int buttonsBlockHeight = 6 * buttonHeight + 5 * buttonGap;
    const int availableButtonArea = std::max(buttonsBlockHeight, usableButtonHeight);
    const int buttonsTop = headerBottom + std::max(0, (availableButtonArea - buttonsBlockHeight) / 2);

    // El titulo principal ahora se dibuja en paintWindowChrome para evitar
    // duplicarlo con la cabecera visual.
    setControlVisibility(state, state.pageTitleLabel, false);
    setControlVisibility(state, state.breadcrumbLabel, false);
    setControlVisibility(state, state.infoLabel, false);
    setControlVisibility(state, state.summaryLabel, false);
    setControlVisibility(state, state.summaryEdit, false);
    setControlVisibility(state, state.detailLabel, false);
    setControlVisibility(state, state.matchArchiveButton, false);
    setControlVisibility(state, state.detailEdit, false);
    setControlVisibility(state, state.newsLabel, false);
    setControlVisibility(state, state.newsList, false);

    struct MainMenuButtonPlacement {
        HWND hwnd;
        const char* text;
    };

    const MainMenuButtonPlacement buttons[] = {
        {state.menuPlayButton, "Nueva carrera"},
        {state.menuContinueButton, "Continuar partida"},
        {state.menuLoadButton, "Cargar partida"},
        {state.menuSettingsButton, "Opciones"},
        {state.menuCreditsButton, "Creditos"},
        {state.menuExitButton, "Salir"}
    };

    for (int i = 0; i < static_cast<int>(sizeof(buttons) / sizeof(buttons[0])); ++i) {
        if (!buttons[i].hwnd) continue;
        setWindowTextUtf8(buttons[i].hwnd, buttons[i].text);
        MoveWindow(buttons[i].hwnd,
                   actionLeft,
                   buttonsTop + i * (buttonHeight + buttonGap),
                   buttonWidth,
                   buttonHeight,
                   TRUE);
        setControlVisibility(state, buttons[i].hwnd, true);
    }

    // Las configuraciones rápidas desaparecen de la portada, pero siguen
    // disponibles dentro de la pagina Opciones.
    setControlVisibility(state, state.menuDeleteSaveButton, false);
    setControlVisibility(state, state.menuBackButton, false);
    setControlVisibility(state, state.menuVolumeButton, false);
    setControlVisibility(state, state.menuDifficultyButton, false);
    setControlVisibility(state, state.menuSpeedButton, false);
    setControlVisibility(state, state.menuSimulationButton, false);
    setControlVisibility(state, state.menuLanguageButton, false);
    setControlVisibility(state, state.menuTextSpeedButton, false);
    setControlVisibility(state, state.menuVisualButton, false);
    setControlVisibility(state, state.menuMusicModeButton, false);
    setControlVisibility(state, state.menuAudioFadeButton, false);
    setControlVisibility(state, state.menuApplySettingsButton, false);
    setControlVisibility(state, state.menuResetSettingsButton, false);

    // El menu principal no muestra texto de estado en la esquina inferior izquierda.
    setControlVisibility(state, state.statusLabel, false);
}

// Layout helper para el dashboard del modo carrera: panel de gestión con botones en grilla e info del club.
void layoutCareerDashboardLegacy(AppState& state, const RECT& client) {
    const auto s = [&](int value) { return scaleByDpi(state, value); };
    const int padding = s(20);
    const int titleHeight = s(60);
    const int subtitleHeight = s(30);
    const int infoHeight = s(120);
    const int buttonWidth = s(180);
    const int buttonHeight = s(45);
    const int buttonGap = s(15);
    const int gridCols = 3;

    const int clientCenterX = (client.left + client.right) / 2;
    const int contentWidth = std::min(s(1000), static_cast<int>(client.right - padding * 2));
    const int contentLeft = clientCenterX - contentWidth / 2;
    const int contentTop = s(40);

    // Título principal
    setWindowTextUtf8(state.pageTitleLabel, "Panel de Carrera");
    setLabelFont(state.pageTitleLabel, state.heroFont);
    setControlVisibility(state, state.pageTitleLabel, true);
    MoveWindow(state.pageTitleLabel, contentLeft, contentTop, contentWidth, titleHeight, TRUE);

    // Subtítulo: nombre del club
    std::string clubName = "Sin club asignado";
    if (state.career.myTeam) {
        clubName = state.career.myTeam->name;
    }
    setWindowTextUtf8(state.infoLabel, ("Club: " + clubName).c_str());
    setLabelFont(state.infoLabel, state.titleFont);
    setControlVisibility(state, state.infoLabel, true);
    MoveWindow(state.infoLabel, contentLeft, contentTop + titleHeight + s(10), contentWidth, subtitleHeight, TRUE);

    // Panel de info resumida del club
    std::string infoText = "Información del club:\n\n";
    if (state.career.myTeam) {
        const Team& team = *state.career.myTeam;
        infoText += "División: " + team.division + "\n";
        infoText += "Presupuesto: " + formatMoneyValue(team.budget) + "\n";
        infoText += "Moral del equipo: " + std::to_string(team.morale) + "/100\n";
        infoText += "Próximo partido: " + findNextMatchLine(state.career) + "\n";
        infoText += "Objetivo: " + (state.career.boardMonthlyObjective.empty() ? "Sin objetivo mensual" : state.career.boardMonthlyObjective);
    } else {
        infoText += "División: Sin datos disponibles\n";
        infoText += "Presupuesto: Pendiente\n";
        infoText += "Moral del equipo: No asignado\n";
        infoText += "Próximo partido: Sin datos disponibles\n";
        infoText += "Objetivo: Pendiente";
    }
    setWindowTextUtf8(state.summaryEdit, infoText.c_str());
    setControlVisibility(state, state.summaryLabel, true);
    setControlVisibility(state, state.summaryEdit, true);
    setWindowTextUtf8(state.summaryLabel, "Resumen del Club");
    MoveWindow(state.summaryLabel, contentLeft, contentTop + titleHeight + subtitleHeight + s(20), contentWidth / 2 - s(10), s(24), TRUE);
    MoveWindow(state.summaryEdit, contentLeft, contentTop + titleHeight + subtitleHeight + s(50), contentWidth / 2 - s(10), infoHeight, TRUE);

    // Grilla de botones de navegación
    const int gridTop = contentTop + titleHeight + subtitleHeight + infoHeight + s(40);
    const int gridWidth = contentWidth;
    const int gridLeft = contentLeft;
    const int totalButtonWidth = buttonWidth * gridCols + buttonGap * (gridCols - 1);
    const int gridStartLeft = gridLeft + (gridWidth - totalButtonWidth) / 2;

    // Botones en orden: Club, Plantilla, Calendario, Mercado, Finanzas, Cantera, Scouting, Directiva, Guardar, Salir
    std::vector<std::pair<HWND, std::string>> dashboardButtons = {
        {state.leagueButton, "Club"},
        {state.squadButton, "Plantilla"},
        {state.calendarButton, "Calendario"},
        {state.transfersButton, "Mercado"},
        {state.financesButton, "Finanzas"},
        {state.youthButton, "Cantera"},
        {state.tacticsButton, "Scouting"}, // Reutilizando tacticsButton para Scouting
        {state.boardButton, "Directiva"},
        {state.saveButton, "Guardar partida"},
        {state.frontMenuButton, "Salir al menú principal"}
    };

    for (size_t i = 0; i < dashboardButtons.size(); ++i) {
        int row = static_cast<int>(i) / gridCols;
        int col = static_cast<int>(i) % gridCols;
        int x = gridStartLeft + col * (buttonWidth + buttonGap);
        int y = gridTop + row * (buttonHeight + buttonGap);
        MoveWindow(dashboardButtons[i].first, x, y, buttonWidth, buttonHeight, TRUE);
        setWindowTextUtf8(dashboardButtons[i].first, dashboardButtons[i].second.c_str());
        setControlVisibility(state, dashboardButtons[i].first, true);
    }

    // Ocultar elementos no usados
    setControlVisibility(state, state.breadcrumbLabel, false);
    setControlVisibility(state, state.detailLabel, false);
    setControlVisibility(state, state.matchArchiveButton, false);
    setControlVisibility(state, state.detailEdit, false);
    setControlVisibility(state, state.newsLabel, false);
    setControlVisibility(state, state.newsList, false);
    setControlVisibility(state, state.tableLabel, false);
    setControlVisibility(state, state.tableList, false);
    setControlVisibility(state, state.squadLabel, false);
    setControlVisibility(state, state.squadList, false);
    setControlVisibility(state, state.transferLabel, false);
    setControlVisibility(state, state.transferList, false);
    setControlVisibility(state, state.dashboardButton, false); // Ya estamos en dashboard
    setControlVisibility(state, state.newsButton, false);
    setControlVisibility(state, state.simulateButton, false);
    setControlVisibility(state, state.validateButton, false);
    setControlVisibility(state, state.displayModeButton, false);
    setControlVisibility(state, state.newCareerButton, false);
    setControlVisibility(state, state.loadButton, false);
}

void layoutCareerDashboard(AppState& state, const RECT& client) {
    const auto s = [&](int value) { return scaleByDpi(state, value); };
    const bool compact = compactCareerView(state, client);
    const int padding = s(compact ? 14 : 24);
    const int gap = s(compact ? 10 : 18);
    const bool wideDashboard = client.right >= s(1380) && client.bottom >= s(650);
    const int sidebarWidth = wideDashboard ? s(196) : 0;
    const int sidebarGap = wideDashboard ? s(18) : 0;
    const int innerWidth = std::max(s(320),
        static_cast<int>(client.right) - padding * 2 - sidebarWidth - sidebarGap);
    const int contentWidth = std::min(innerWidth,
        clampValue(innerWidth, s(760), s(1680)));
    const int contentLeft = padding + sidebarWidth + sidebarGap +
        std::max(0, (innerWidth - contentWidth) / 2);
    const int contentTop = s(compact ? 10 : 32);
    const int titleHeight = s(compact ? 34 : 40);
    const int infoHeight = s(24);
    const int buttonGap = s(compact ? 6 : 10);
    const int buttonHeight = s(compact ? 34 : (wideDashboard ? 50 : 38));
    const int gridCols = contentWidth < s(610) ? 2 :
        (contentWidth < s(compact ? 930 : 1200) ? 4 : 6);
    const int buttonWidth = std::max(s(118), (contentWidth - buttonGap * (gridCols - 1)) / gridCols);

    const std::array<HWND, 38> hiddenControls = {
        state.individualTrainingButton,
        state.divisionLabel, state.teamLabel, state.managerLabel, state.managerHelpLabel,
        state.divisionCombo, state.teamCombo, state.managerEdit,
        state.filterLabel, state.filterCombo,
        state.newCareerButton, state.loadButton, state.validateButton, state.displayModeButton,
        state.breadcrumbLabel, state.newsLabel, state.newsList,
        state.scoutActionButton, state.shortlistButton, state.followShortlistButton, state.buyButton,
        state.preContractButton, state.loanButton, state.renewButton, state.sellButton, state.planButton,
        state.instructionButton, state.youthUpgradeButton, state.trainingUpgradeButton,
        state.scoutingUpgradeButton, state.stadiumUpgradeButton,
        state.menuContinueButton, state.menuPlayButton, state.menuLoadButton, state.menuBackButton,
        state.emptyNewButton, state.emptyLoadButton, state.emptyValidateButton
    };
    for (HWND hwnd : hiddenControls) setControlVisibility(state, hwnd, false);
    setMenuButtonsVisible(state, false);

    Team* team = state.career.myTeam;
    const std::string clubName = team ? team->name : std::string("Sin club");
    const int dashboardCrestSpace = wideDashboard && team ? s(76) : 0;
    const std::string divisionName = team ? divisionDisplay(team->division) : std::string("Sin division");
    const auto& dashboardDate = state.career.currentDate;

    static const char* const dashboardDayNames[] = {
        "",
        "Lunes",
        "Martes",
        "Miércoles",
        "Jueves",
        "Viernes",
        "Sábado",
        "Domingo"
    };

    static const char* const dashboardMonthNames[] = {
        "",
        "enero",
        "febrero",
        "marzo",
        "abril",
        "mayo",
        "junio",
        "julio",
        "agosto",
        "septiembre",
        "octubre",
        "noviembre",
        "diciembre"
    };

    const bool dashboardDateValid =
        footballito_calendar::isValidDate(dashboardDate);

    const int dashboardWeekday =
        footballito_calendar::dayOfWeek(dashboardDate);

    const std::string dashboardDateLabel =
        dashboardDateValid
            ? std::string(dashboardDayNames[dashboardWeekday]) +
                  " " + std::to_string(dashboardDate.day) +
                  " de " + dashboardMonthNames[dashboardDate.month] +
                  " de " + std::to_string(dashboardDate.year)
            : std::string("Fecha no válida");

    const std::string weekLabel = footballito_calendar::isPreseason(state.career)
        ? "Pretemporada"
        : "Temp " + std::to_string(state.career.currentSeason) + " / Sem " + std::to_string(state.career.currentWeek);

    setLabelFont(state.pageTitleLabel, state.titleFont);
    setWindowTextUtf8(state.pageTitleLabel, clubName);
    setControlVisibility(state, state.pageTitleLabel, true);
    const int dashboardTitleWidth = dashboardCrestSpace
        ? std::min(
              contentWidth - dashboardCrestSpace,
              std::max(s(240),
                  static_cast<int>(clubName.size()) * s(17)))
        : contentWidth;

    MoveWindow(
        state.pageTitleLabel,
        contentLeft + dashboardCrestSpace,
        contentTop,
        dashboardTitleWidth,
        titleHeight,
        TRUE
    );

    setLabelFont(state.infoLabel, state.font);
    const std::string dashboardCompactDateLabel =
        dashboardDateValid
            ? std::to_string(dashboardDate.day) + "/" +
                  std::to_string(dashboardDate.month) + "/" +
                  std::to_string(dashboardDate.year)
            : std::string("Fecha no válida");

    const std::string dashboardInfoText =
        contentWidth < s(620)
            ? dashboardCompactDateLabel + " | " + weekLabel
            : contentWidth < s(920)
                ? dashboardDateLabel + " | " + weekLabel
                : contentWidth < s(1280)
                    ? dashboardDateLabel + " | " + divisionName + " | " + weekLabel
                    : dashboardDateLabel + " | " + divisionName + " | " + weekLabel +
                          " | Reputacion " + std::to_string(state.career.managerReputation);

    setWindowTextUtf8(state.infoLabel, dashboardInfoText);
    setControlVisibility(state, state.infoLabel, true);
    MoveWindow(
        state.infoLabel,
        contentLeft + dashboardCrestSpace,
        contentTop + titleHeight + s(2),
        contentWidth - dashboardCrestSpace,
        infoHeight,
        TRUE
    );

    const int dashboardMetricColumns = dashboardMetricColumnCount(state, contentWidth, compact);
    const int dashboardMetricRows = (5 + dashboardMetricColumns - 1) / dashboardMetricColumns;
    const int dashboardMetricHeight = s(64);
    const int dashboardMetricGap = s(12);
    const int dashboardMetricsTop = contentTop + titleHeight + infoHeight + s(compact && !wideDashboard ? 8 : 14);
    const int buttonsTop = dashboardMetricsTop +
                           dashboardMetricRows * dashboardMetricHeight +
                           (dashboardMetricRows - 1) * dashboardMetricGap +
                           s(compact ? 8 : 18);
    std::vector<std::pair<HWND, std::string> > dashboardButtons = {
        {state.simulateButton,
         state.actionInProgress
             ? "Procesando..."
             : footballito_calendar::advanceButtonLabel(state.career)},
        {state.squadButton, "Plantilla"},
        {state.tacticsButton, "Tacticas"},
        {state.calendarButton, "Calendario"},
        {state.leagueButton, "Liga"},
        {state.transfersButton, "Fichajes"},
        {state.financesButton, "Finanzas"},
        {state.youthButton, "Cantera"},
        {state.boardButton, "Directiva"},
        {state.newsButton, "Noticias"},
        {state.saveButton, "Guardar"},
        {state.frontMenuButton, "Menu principal"}
    };

    for (size_t i = 0; i < dashboardButtons.size(); ++i) {
        int x = contentLeft;
        int y = buttonsTop;
        int width = buttonWidth;
        int height = buttonHeight;

        if (wideDashboard) {
            if (i == 0) {
                width = std::max(s(210), contentWidth - s(180));
            } else if (i == 10) {
                x = contentLeft + contentWidth - s(170);
                width = s(170);
            } else {
                const int navigationIndex =
                    (i == 11) ? 10 : static_cast<int>(i);

                x = padding + s(5);
                y = s(126) + navigationIndex * s(45) +
                    (i == 11 ? s(8) : 0);
                width = sidebarWidth - s(12);
                height = s(38);
            }
        } else {
            const int row = static_cast<int>(i) / gridCols;
            const int col = static_cast<int>(i) % gridCols;

            x = contentLeft + col * (buttonWidth + buttonGap);
            y = buttonsTop + row * (buttonHeight + buttonGap);
        }

        MoveWindow(
            dashboardButtons[i].first,
            x, y, width, height, TRUE
        );

        setWindowTextUtf8(
            dashboardButtons[i].first,
            dashboardButtons[i].second
        );

        setControlVisibility(
            state,
            dashboardButtons[i].first,
            true
        );

        const int controlId = static_cast<int>(
            GetDlgCtrlID(dashboardButtons[i].first)
        );

        const bool navigationAllowed = isPageButtonId(controlId);

        EnableWindow(
            dashboardButtons[i].first,
            !state.actionInProgress || navigationAllowed
        );
    }

    if (wideDashboard) {
        setWindowTextUtf8(state.dashboardButton, "Inicio");

        MoveWindow(
            state.dashboardButton,
            padding + s(5),
            s(126),
            sidebarWidth - s(12),
            s(38),
            TRUE
        );

        setControlVisibility(state, state.dashboardButton, true);
        EnableWindow(state.dashboardButton, !state.actionInProgress);
    } else {
        setControlVisibility(state, state.dashboardButton, false);
    }

    const int buttonRows = wideDashboard ? 1 :
        static_cast<int>((dashboardButtons.size() + gridCols - 1) / gridCols);
    const int panelsTop = buttonsTop + buttonRows * buttonHeight + (buttonRows - 1) * buttonGap + s(compact ? 10 : 16);
    const int statusTop = static_cast<int>(client.bottom) - s(compact ? 4 : kStatusHeight);
    const int availablePanelHeight = std::max(s(250), statusTop - panelsTop - s(14));
    const int bodySpace = statusTop - panelsTop - 2 * s(kPanelBodyOffset) - gap - s(8);
    const int topPanelHeight = compact ? std::clamp(bodySpace / 2, s(64), s(190))
                                      : clampValue(availablePanelHeight * 40 / 100, s(160), s(190));
    const int bottomPanelTop = panelsTop + s(kPanelBodyOffset) + topPanelHeight + gap;
    const int bottomPanelHeight = std::max(
        s(compact ? 60 : 110),
        statusTop - bottomPanelTop - s(kPanelBodyOffset) - s(8));
    const int leftWidth = std::max(s(340), contentWidth * (wideDashboard ? 40 : 34) / 100);
    const int rightWidth = contentWidth - leftWidth - gap;
    const int bottomColWidth = std::max(s(220), (contentWidth - gap * 2) / 3);

    std::string infoText = wideDashboard && team ? clubName + "\r\n" : "Centro del club\r\n\r\n";
    if (team) {
        int playerCount = 0;
        int totalAge = 0;
        int totalSkill = 0;
        int totalFitness = 0;
        int totalForm = 0;
        int injured = 0;
        int suspended = 0;
        int expiringContracts = 0;
        long long weeklyWages = 0;
        for (const Player& player : team->players) {
            ++playerCount;
            totalAge += player.age;
            totalSkill += player.skill;
            totalFitness += player.fitness;
            totalForm += player.currentForm;
            weeklyWages += player.wage;
            if (player.injured) ++injured;
            if (player.matchesSuspended > 0) ++suspended;
            if (player.contractWeeks > 0 && player.contractWeeks <= 8) ++expiringContracts;
        }
        const int safeCount = std::max(1, playerCount);
        const int available = std::max(0, playerCount - injured - suspended);
        infoText += "Division: " + divisionDisplay(team->division) + "\r\n";
        infoText += "Presupuesto: " + formatMoneyValue(team->budget) + "\r\n";
        infoText += "Plantel: " + std::to_string(playerCount) +
                    " | Disponibles: " + std::to_string(available) + "/" + std::to_string(playerCount) + "\r\n";
        infoText += "Edad media: " + std::to_string(totalAge / safeCount) +
                    " | Skill medio: " + std::to_string(totalSkill / safeCount) + "\r\n";
        infoText += "Fisico: " + std::to_string(totalFitness / safeCount) +
                    " | Forma: " + std::to_string(totalForm / safeCount) +
                    " | Moral: " + std::to_string(team->morale) + "/100\r\n";
        infoText += "Lesionados: " + std::to_string(injured) +
                    " | Suspendidos: " + std::to_string(suspended) +
                    " | Contratos <=8s: " + std::to_string(expiringContracts) + "\r\n";
        infoText += "Salarios/sem: " + formatMoneyValue(weeklyWages) + "\r\n";
        infoText += "Puesto: " + std::to_string(state.career.currentCompetitiveRank()) + "/" +
                    std::to_string(state.career.currentCompetitiveFieldSize()) + "\r\n";
        infoText += "Proximo: " + findNextMatchLine(state.career) + "\r\n";
        infoText += "Objetivo: " + (state.career.boardMonthlyObjective.empty()
                                      ? std::string("Sin objetivo mensual")
                                      : state.career.boardMonthlyObjective);
    } else {
        infoText += "Division: Sin datos disponibles\r\n";
        infoText += "Presupuesto: Pendiente\r\n";
        infoText += "Moral: No asignado\r\n";
        infoText += "Proximo: Sin datos disponibles\r\n";
        infoText += "Objetivo: Pendiente";
    }
    setWindowTextUtf8(state.summaryLabel, "Resumen del club");
    setWindowTextUtf8(state.summaryEdit, infoText);
    setControlVisibility(state, state.summaryLabel, true);
    setControlVisibility(state, state.summaryEdit, true);
    MoveWindow(state.summaryLabel, contentLeft, panelsTop, leftWidth, s(kPanelLabelHeight), TRUE);
    MoveWindow(state.summaryEdit, contentLeft, panelsTop + s(kPanelBodyOffset), leftWidth, topPanelHeight, TRUE);

    setControlVisibility(state, state.transferLabel, true);
    setControlVisibility(state, state.transferList, true);
    MoveWindow(state.transferLabel, contentLeft + leftWidth + gap, panelsTop, rightWidth, s(kPanelLabelHeight), TRUE);
    MoveWindow(state.transferList, contentLeft + leftWidth + gap, panelsTop + s(kPanelBodyOffset), rightWidth, topPanelHeight, TRUE);

    const int bottomTop = bottomPanelTop;
    setControlVisibility(state, state.tableLabel, true);
    setControlVisibility(state, state.tableList, true);
    MoveWindow(state.tableLabel, contentLeft, bottomTop, bottomColWidth, s(kPanelLabelHeight), TRUE);
    MoveWindow(state.tableList, contentLeft, bottomTop + s(kPanelBodyOffset), bottomColWidth, bottomPanelHeight, TRUE);

    setControlVisibility(state, state.detailLabel, true);
    setControlVisibility(state, state.detailEdit, true);
    setControlVisibility(state, state.matchArchiveButton, true);
    MoveWindow(state.detailLabel,
               contentLeft + bottomColWidth + gap,
               bottomTop,
               bottomColWidth - s(100),
               s(kPanelLabelHeight), TRUE);
    MoveWindow(state.matchArchiveButton,
               contentLeft + bottomColWidth + gap +
                   bottomColWidth - s(98),
               bottomTop,
               s(98), s(kPanelLabelHeight), TRUE);
    MoveWindow(state.detailEdit,
               contentLeft + bottomColWidth + gap,
               bottomTop + s(kPanelBodyOffset),
               bottomColWidth,
               bottomPanelHeight,
               TRUE);

    const int thirdLeft = contentLeft + (bottomColWidth + gap) * 2;
    const int thirdWidth = contentWidth - (bottomColWidth + gap) * 2;
    setControlVisibility(state, state.squadLabel, true);
    setControlVisibility(state, state.squadList, true);
    MoveWindow(state.squadLabel, thirdLeft, bottomTop, thirdWidth, s(kPanelLabelHeight), TRUE);
    MoveWindow(state.squadList, thirdLeft, bottomTop + s(kPanelBodyOffset), thirdWidth, bottomPanelHeight, TRUE);

    // FOOTBALLITO_DASHBOARD_SUMMARY_CREST_SPACE_208
    if (wideDashboard &&
        contentWidth >= s(1260) &&
        team &&
        state.summaryEdit &&
        IsWindow(state.summaryEdit)) {

        RECT summaryBounds{};

        if (GetWindowRect(state.summaryEdit, &summaryBounds)) {
            HWND parent = GetParent(state.summaryEdit);

            if (parent) {
                MapWindowPoints(
                    nullptr,
                    parent,
                    reinterpret_cast<POINT*>(&summaryBounds),
                    2
                );

                const int originalWidth =
                    summaryBounds.right - summaryBounds.left;

                const int crestSpace = s(104);

                if (originalWidth > s(340)) {
                    MoveWindow(
                        state.summaryEdit,
                        summaryBounds.left + crestSpace,
                        summaryBounds.top,
                        originalWidth - crestSpace,
                        summaryBounds.bottom - summaryBounds.top,
                        TRUE
                    );
                }
            }
        }
    }

    state.layout.statusBar = RECT{};
    setControlVisibility(state, state.statusLabel, false);
}

void rebuildFonts(AppState& state) {
    if (state.font) DeleteObject(state.font);
    if (state.titleFont) DeleteObject(state.titleFont);
    if (state.heroFont) DeleteObject(state.heroFont);
    if (state.sectionFont) DeleteObject(state.sectionFont);
    if (state.monoFont) DeleteObject(state.monoFont);

    state.font = CreateFontW(-scaleByDpi(state, 15), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Bahnschrift");
    state.titleFont = CreateFontW(-scaleByDpi(state, 24), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Bahnschrift SemiBold");
    state.heroFont = CreateFontW(-scaleByDpi(state, 42), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Bahnschrift SemiBold");
    state.sectionFont = CreateFontW(-scaleByDpi(state, 17), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Bahnschrift SemiBold");
    state.monoFont = CreateFontW(-scaleByDpi(state, 15), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
}

void applyInterfaceFonts(AppState& state) {
    setLabelFont(state.pageTitleLabel, state.titleFont);
    setLabelFont(state.summaryLabel, state.sectionFont);
    setLabelFont(state.tableLabel, state.sectionFont);
    setLabelFont(state.squadLabel, state.sectionFont);
    setLabelFont(state.transferLabel, state.sectionFont);
    setLabelFont(state.detailLabel, state.sectionFont);
    setLabelFont(state.newsLabel, state.sectionFont);
    setLabelFont(state.breadcrumbLabel, state.font);
    setLabelFont(state.infoLabel, state.font);
    setLabelFont(state.statusLabel, state.font);
    setLabelFont(state.filterLabel, state.font);
    setLabelFont(state.tacticFormationLabel, state.font);
    setLabelFont(state.tacticMentalityLabel, state.font);
    setLabelFont(state.tacticPressingLabel, state.font);
    setLabelFont(state.tacticTempoLabel, state.font);
    setLabelFont(state.tacticWidthLabel, state.font);
    setLabelFont(state.tacticLineLabel, state.font);
    setLabelFont(state.tacticMarkingLabel, state.font);
    setLabelFont(state.tacticInstructionLabel, state.font);
    setLabelFont(state.tacticLineupSlotLabel, state.font);
    setLabelFont(state.divisionLabel, state.font);
    setLabelFont(state.teamLabel, state.font);
    setLabelFont(state.managerLabel, state.font);
    setLabelFont(state.managerHelpLabel, state.font);

    const std::array<HWND, 7> inputs = {
        state.divisionCombo, state.teamCombo, state.managerEdit, state.filterCombo, state.globalSearchEdit, state.transferPageCombo, state.newsList
    };
    for (HWND hwnd : inputs) setControlFont(hwnd, state.font);

    const std::array<HWND, 2> textPanels = {state.summaryEdit, state.detailEdit};
    for (HWND hwnd : textPanels) setControlFont(hwnd, state.font);

    const std::array<HWND, 3> tablePanels = {state.tableList, state.squadList, state.transferList};
    for (HWND hwnd : tablePanels) setControlFont(hwnd, state.font);

    setLabelFont(state.transferPinLabel, state.font);
    const std::array<HWND, 53> buttons = {
        state.lineupPresetsButton, state.teamDutiesButton,
        state.pitchApplyButton, state.pitchDiscardButton,
        state.playerSheetButton,
        state.transferFiltersButton, state.transferPinButton, state.transferCompareButton,
        state.transferSearchToggle, state.transferSearchClear, state.transferPrevPage, state.transferNextPage,
        state.transferPrevPlayer, state.transferNextPlayer,
        state.newCareerButton, state.loadButton, state.saveButton, state.simulateButton, state.validateButton, state.displayModeButton, state.frontMenuButton,
        state.dashboardButton, state.squadButton, state.tacticsButton, state.calendarButton, state.leagueButton,
        state.transfersButton, state.financesButton, state.youthButton, state.boardButton, state.newsButton,
        state.menuContinueButton, state.menuPlayButton, state.menuSettingsButton, state.menuLoadButton,
        state.menuDeleteSaveButton, state.menuCreditsButton, state.menuExitButton, state.menuBackButton, state.menuVolumeButton,
        state.menuDifficultyButton, state.menuSpeedButton, state.menuSimulationButton,
        state.menuLanguageButton, state.menuTextSpeedButton, state.menuVisualButton,
        state.menuMusicModeButton, state.menuAudioFadeButton, state.menuApplySettingsButton, state.menuResetSettingsButton,
        state.emptyNewButton, state.emptyLoadButton, state.emptyValidateButton
    };
    for (HWND hwnd : buttons) setControlFont(hwnd, state.font);

    const std::array<HWND, 15> actionButtons = {
        state.individualTrainingButton,
        state.scoutActionButton, state.shortlistButton, state.followShortlistButton, state.buyButton,
        state.preContractButton, state.loanButton, state.renewButton, state.sellButton, state.planButton, state.instructionButton,
        state.youthUpgradeButton, state.trainingUpgradeButton, state.scoutingUpgradeButton, state.stadiumUpgradeButton
    };
    for (HWND hwnd : actionButtons) setControlFont(hwnd, state.font);

    const int comboFieldHeight = scaleByDpi(state, 24);
    const int comboItemHeight = scaleByDpi(state, 28);
    const std::array<HWND, 13> combos = {{
        state.transferPageCombo,
        state.divisionCombo,
        state.teamCombo,
        state.filterCombo,
        state.tacticFormationCombo,
        state.tacticMentalityCombo,
        state.tacticPressingCombo,
        state.tacticTempoCombo,
        state.tacticWidthCombo,
        state.tacticLineCombo,
        state.tacticMarkingCombo,
        state.tacticInstructionCombo,
        state.tacticLineupSlotCombo
    }};
    for (HWND combo : combos) {
        if (!combo) continue;
        SendMessageW(combo, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), comboFieldHeight);
        SendMessageW(combo, CB_SETITEMHEIGHT, 0, comboItemHeight);
    }

    if (state.newsList) {
        SendMessageW(state.newsList, LB_SETITEMHEIGHT, 0, scaleByDpi(state, 24));
    }
}

void hideSimulationProgressCoveredControls(AppState& state) {
    // Solo ocultar los hijos directos. Las cabeceras internas de las tablas
    // deben conservar su visibilidad para el regreso al club.
    if (!state.window || !IsWindow(state.window)) return;
    for (HWND child = GetWindow(state.window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        if (IsWindowVisible(child)) ShowWindow(child, SW_HIDE);
    }
}

TacticsBoard tacticsBoardLayout(const AppState& state) {
    TacticsBoard board;
    if (!state.career.myTeam || state.currentPage != GuiPage::Tactics) return board;
    const auto s = [&](int n) { return scaleByDpi(state, n); };
    const RECT body = state.layout.primaryPanel.body;
    if (!rectHasArea(body)) return board;
    const int width = rectWidth(body);
    const int gap = s(6);
    const int benchWidth = std::min(s(238), width / 4);
    board.header = {body.left, body.top, body.right, body.top + s(28)};
    if (state.tacticLineupDraftDirty) {
        board.apply = board.header;
        board.apply.left = body.right - std::min(s(164), width * 2 / 5);
        board.discard = board.header;
        board.discard.right = board.apply.left - gap;
        board.discard.left = board.discard.right - std::min(s(92), width / 4);
        board.header.right = board.discard.left - gap;
    }
    board.presets = board.header;
    board.presets.left = board.header.right - std::min(s(116), width / 4);
    board.header.right = board.presets.left - gap;
    board.duties = board.header;
    board.duties.left = board.duties.right - std::min(s(112), width / 5);
    board.header.right = board.duties.left - gap;
    board.advice = {body.left, board.header.bottom + s(2), body.right, board.header.bottom + s(28)};
    board.bench = {body.right - benchWidth, board.advice.bottom + gap, body.right, body.bottom};
    board.field = {body.left, board.bench.top, board.bench.left - gap, body.bottom};

    // El dibujo y el ratón usan los mismos destinos que el selector de convocatoria.
    const auto labels = tacticLineupSlots(tacticsFormation(state));
    RECT area = shrinkRect(board.field, gap, gap);
    // Reservar una franja superior para la cabecera del plan; las tarjetas no deben
    // quedar por debajo del texto de mentalidad y ritmo.
    area.top += s(34);
    const int column = rectWidth(area) / 4;
    const int cardWidth = std::min(s(155), column - s(4));
    int first = 0;
    for (int line = 0; line < 4 && first < 11; ++line) {
        int end = first + 1;
        while (end < 11 && labels[first].compare(0, 3, labels[end], 0, 3) == 0) ++end;
        const int count = end - first;
        const int height = std::min(s(46), rectHeight(area) / count - s(4));
        const int x = area.left + (line * 2 + 1) * column / 2;
        for (int i = first; i < end; ++i) {
            const int y = area.top + (2 * (i - first) + 1) * rectHeight(area) / (2 * count);
            board.slots[i] = makeRect(x - cardWidth / 2, y - height / 2, cardWidth, height);
        }
        first = end;
    }
    const int top = board.bench.top + s(24);
    const int height = board.bench.bottom - top;
    for (int i = 0; i < 7; ++i) {
        board.slots[11 + i] = {board.bench.left, top + i * height / 7 + s(2),
                               board.bench.right, top + (i + 1) * height / 7 - s(2)};
    }
    return board;
}

int tacticsSlotAt(const AppState& state, POINT point) {
    if (state.currentPage != GuiPage::Tactics || !state.career.myTeam || state.actionInProgress ||
        state.pageRefreshInProgress || state.simulationProgressActive || state.matchCenter.live ||
        !PtInRect(&state.layout.scrollViewport, point) ||
        !PtInRect(&state.layout.primaryPanel.body, point)) return -1;
    const auto board = tacticsBoardLayout(state);
    for (int i = 0; i < static_cast<int>(board.slots.size()); ++i) {
        if (!PtInRect(&board.slots[i], point)) continue;
        const int index = i < 11 ? i : i - 11;
        const auto& group = i < 11 ? state.tacticLineupDraftXI : state.tacticLineupDraftBench;
        // Las listas se guardan sin huecos. Solo el primer puesto libre admite altas.
        if (index < static_cast<int>(group.size())) return i;
        if (index == static_cast<int>(group.size()) &&
            (state.tacticsPointer.selected >= 0 || state.tacticsPointer.pressed >= 0)) return i;
        break;
    }
    return -1;
}

void layoutWindow(AppState& state, bool scrolling) {
    const bool tactics = state.currentPage == GuiPage::Tactics && state.career.myTeam;
    const bool pitchActions = tactics && state.tacticLineupDraftDirty && !state.simulationProgressActive;
    if (!scrolling) {
        setControlVisibility(state, state.teamDutiesButton, tactics && !state.simulationProgressActive);
        if (tactics) EnableWindow(state.teamDutiesButton, !state.actionInProgress && !state.matchCenter.live);
        setControlVisibility(state, state.lineupPresetsButton, tactics && !state.simulationProgressActive);
        if (tactics) EnableWindow(state.lineupPresetsButton, !state.actionInProgress && !state.matchCenter.live);
        for (HWND button : {state.pitchApplyButton, state.pitchDiscardButton}) {
            setControlVisibility(state, button, pitchActions);
            if (pitchActions) EnableWindow(button, !state.actionInProgress);
        }
    }
    if (state.simulationProgressActive) {
        stopWheelScroll(state);
        hideSimulationProgressCoveredControls(state);
        return;
    }
    const bool transferHeader = state.currentPage == GuiPage::Transfers && state.career.myTeam;
    const bool showTransferPages = transferHeader && state.currentModel.transferPageCount() > 0;
    const bool pinned = transferHeader && !state.comparisonPlayer.empty();
    const bool showSheet = showTransferPages || (state.career.myTeam &&
        (state.currentPage == GuiPage::Squad || state.currentPage == GuiPage::Youth) &&
        !state.selectedPlayerName.empty());
    if (!scrolling) {
        stopWheelScroll(state);
        setControlVisibility(state, state.playerSheetButton, showSheet);
        if (showSheet) EnableWindow(state.playerSheetButton, !state.actionInProgress);
        setControlVisibility(state, state.transferSearchToggle, transferHeader);
        const bool searchActive = transferHeader && state.globalSearchActive;
        setControlVisibility(state, state.transferFiltersButton, transferHeader && !searchActive);
        setControlVisibility(state, state.transferPinButton, showTransferPages || pinned);
        setControlVisibility(state, state.transferCompareButton, pinned);
        setControlVisibility(state, state.transferPinLabel, pinned);
        setControlVisibility(state, state.transferSearchClear, searchActive);
        if (searchActive && state.transferSearchClear) {
            EnableWindow(state.transferSearchClear, GetWindowTextLengthW(state.globalSearchEdit) > 0);
        }
        for (HWND control : {state.transferPrevPage, state.transferPageCombo, state.transferNextPage,
                             state.transferPrevPlayer, state.transferNextPlayer}) {
            setControlVisibility(state, control, showTransferPages);
        }
        if (!usesClubPageStyle(state.currentPage)) {
            for (HWND list : {state.tableList, state.squadList, state.transferList}) {
                pinTableHeader(list, 0, state.window);
            }
        }
    }
    // FOOTBALLITO_HIDE_ARCHIVE_OFF_DASHBOARD_1454Q14H169
    // El historial de partidos pertenece exclusivamente a Inicio.
    if (!scrolling && state.matchArchiveButton &&
        state.currentPage != GuiPage::Dashboard) {
        setControlVisibility(state, state.matchArchiveButton, false);
    }
    RECT client{};
    GetClientRect(state.window, &client);

    // Al desplazar se conserva la geometria de los controles fijos y los titulos.
    // WM_SETREDRAW puede cambiar WS_VISIBLE al terminar el refresco de la pagina.
    if (!scrolling) state.layout = {};
    state.layout.client = client;

    const auto s = [&](int value) { return scaleByDpi(state, value); };
    const HeaderLayoutProfile header = buildHeaderLayout(state, client);
    const PageLayoutProfile pageLayout = buildPageLayoutProfile(state.currentPage);
    const int padding = s(kWindowPadding);
    const int sideWidth = s(header.sideWidth);
    const int topBarHeight = s(header.topBarHeight);
    const int contentLeft = padding + sideWidth + s(kContentGap);
    int availableMainWidth = std::max(s(360), static_cast<int>(client.right - contentLeft - padding));
    // FOOTBALLITO_TRANSFERS_HORIZONTAL_LAYOUT_304F
    // Reservar algo mas de espacio para el mercado de Fichajes.
    // Q14H.306ET: ampliar mercado y compactar paneles solo en Fichajes.
    const bool transferOptimizedColumns =
        state.currentPage == GuiPage::Transfers;
    int infoWidth = clampValue(
        s(transferOptimizedColumns ? 260 : pageLayout.preferredInfoWidth),
                               std::min(availableMainWidth, s(220)),
                               std::max(std::min(availableMainWidth, s(220)), availableMainWidth - s(320)));
    int contentWidth = availableMainWidth - infoWidth - s(kPanelGap);
    bool stackedMainColumns = contentWidth < s(kCenterColumnMinWidth);
    if (stackedMainColumns) {
        infoWidth = availableMainWidth;
        contentWidth = availableMainWidth;
    } else if (contentWidth < s(460)) {
        infoWidth = std::max(std::min(availableMainWidth, s(220)), infoWidth - (s(460) - contentWidth));
        contentWidth = availableMainWidth - infoWidth - s(kPanelGap);
    }
    const int infoLeft = stackedMainColumns ? contentLeft : contentLeft + contentWidth + s(kPanelGap);
    const bool newCareerLayout = state.currentPage == GuiPage::NewCareer;
    const bool dashboardLayout = state.currentPage == GuiPage::Dashboard;
    const bool dashboardEmptyState = dashboardLayout && !state.career.myTeam;
    const int summaryWidth = stackedMainColumns
        ? contentWidth
        : transferOptimizedColumns
            ? clampValue(contentWidth * 23 / 100,
                         s(240),
                         std::max(s(240), contentWidth - s(220) - s(kPanelGap)))
            : clampValue(contentWidth * pageLayout.summaryPercent / 100,
                         std::min(s(280), std::max(s(220), contentWidth - s(220) - s(kPanelGap))),
                         std::max(s(280), contentWidth - s(220) - s(kPanelGap)));
    const int tableWidth = stackedMainColumns ? contentWidth : std::max(s(220), contentWidth - summaryWidth - s(kPanelGap));
    const int topPanelHeight = s(pageLayout.topPanelHeight);
    const int midPanelHeight = s(pageLayout.midPanelHeight);
    const bool frontMenuPage = isFrontMenuPage(state.currentPage);
    state.layout.frontMenuPage = frontMenuPage;
    state.layout.dashboardPage = dashboardLayout;
    state.layout.dashboardEmptyState = dashboardEmptyState;

    const std::array<HWND, 5> topControls = {
        state.divisionCombo, state.teamCombo, state.managerEdit, state.filterCombo, state.displayModeButton
    };
    const std::array<HWND, 5> topLabels = {
        state.divisionLabel, state.teamLabel, state.managerLabel, state.filterLabel, state.managerHelpLabel
    };
    const std::array<HWND, 10> navButtons = {
        state.dashboardButton, state.squadButton, state.tacticsButton, state.calendarButton, state.leagueButton,
        state.transfersButton, state.financesButton, state.youthButton, state.boardButton, state.newsButton
    };
    const std::array<HWND, 5> headerButtons = {
        state.newCareerButton, state.loadButton, state.saveButton, state.simulateButton, state.frontMenuButton
    };
    int maxContentBottom = 0;
    int scrollViewportTop = 0;
    int scrollViewportBottom = static_cast<int>(client.bottom);
    RECT scrollClipViewport{0, 0, client.right, client.bottom};
    auto recordBottom = [&](int y, int height) {
        maxContentBottom = std::max(maxContentBottom, y + height);
    };
    auto placeFixedWindow = [&](HWND hwnd, int x, int y, int width, int height) {
        if (scrolling || !hwnd) return;
        moveControlAndInvalidate(state, hwnd, x, y, width, height);
        applyControlViewportClip(state, hwnd, nullptr);
    };
    auto placeInViewport = [&](HWND hwnd, int x, int y, int width, int height) {
        if (!hwnd) return;

        // Recortar ambos bordes. Una fila que cruza el borde superior sigue visible.
        const RECT bounds{x, y, x + width, y + height};
        RECT visible{};
        if (!IntersectRect(&visible, &bounds, &scrollClipViewport)) {
            x = y = -10000;
        } else if (!EqualRect(&visible, &bounds)) {
            restrictClipBeforeMove(hwnd, bounds, visible);
        }

        if (scrolling) {
            // Los controles se pintan juntos cuando termina el desplazamiento.
            const RECT previous = childRectOnParent(hwnd, state.window);
            const bool resized = rectWidth(previous) != width || rectHeight(previous) != height;
            if (previous.left == x && previous.top == y && !resized) return;
            SetWindowPos(hwnd, nullptr, x, y, width, height,
                         SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOCOPYBITS |
                         (resized ? 0 : SWP_NOSIZE));
        } else {
            moveControlAndInvalidate(state, hwnd, x, y, width, height);
        }
        applyControlViewportClip(state, hwnd, &scrollClipViewport, scrolling);
        if (hwnd == state.tableList || hwnd == state.squadList || hwnd == state.transferList) {
            pinTableHeader(hwnd, scrollClipViewport.top, state.window);
        }
    };
    auto placeScrollableWindow = [&](HWND hwnd, int x, int y, int width, int height) {
        if (!hwnd) return;
        placeInViewport(hwnd, x, y - state.pageScrollY, width, height);
        if (IsWindowVisible(hwnd)) recordBottom(y, height);
    };
    auto comboHeight = [&](HWND combo, int popupHeight) {
        // Win32 recibe la altura de la lista al dimensionar el combo, pero devuelve
        // la del campo cerrado. Al desplazar, conservar esa altura evita WM_SIZE.
        return scrolling ? rectHeight(childRectOnParent(combo, state.window)) : s(popupHeight);
    };
    auto syncScrollState = [&]() -> bool {
        if (scrolling) {
            // La barra del juego se pinta al terminar WM_PAINT.
            SetScrollPos(state.window, SB_VERT, state.pageScrollY, FALSE);
            return false;
        }
        scrollViewportBottom = std::max(scrollViewportTop + 1, scrollViewportBottom);
        const int viewportHeight = std::max(1, scrollViewportBottom - scrollViewportTop);
        const int contentBottom = std::max(scrollViewportBottom, maxContentBottom + s(6));
        const int contentHeight = std::max(viewportHeight, contentBottom - scrollViewportTop);
        const int maxScroll = std::max(0, contentBottom - scrollViewportBottom);
        const int clamped = clampValue(state.pageScrollY, 0, maxScroll);
        state.pageContentHeight = contentHeight;
        state.maxPageScrollY = maxScroll;

        SCROLLINFO info{};
        info.cbSize = sizeof(info);
        info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
        info.nMin = 0;
        info.nMax = std::max(0, contentHeight - 1);
        info.nPage = viewportHeight;
        info.nPos = clamped;
        SetScrollInfo(state.window, SB_VERT, &info, TRUE);
        ShowScrollBar(state.window, SB_VERT, maxScroll > 0 ? TRUE : FALSE);

        if (clamped != state.pageScrollY) {
            state.pageScrollY = clamped;
            layoutWindow(state);
            return true;
        }
        return false;
    };

    if (!scrolling && !newCareerLayout) {
        setWindowTextUtf8(state.newCareerButton, "Nueva carrera");
        setWindowTextUtf8(state.frontMenuButton, "Menu principal");
    }
    if (frontMenuPage) {
        for (HWND hwnd : topControls) setControlVisibility(state, hwnd, false);
        for (HWND hwnd : topLabels) setControlVisibility(state, hwnd, false);
        for (HWND hwnd : navButtons) setControlVisibility(state, hwnd, false);
        for (HWND hwnd : headerButtons) setControlVisibility(state, hwnd, false);
        setControlVisibility(state, state.validateButton, false);
        hideControlAndInvalidate(state, state.breadcrumbLabel);
        hideControlAndInvalidate(state, state.pageTitleLabel);
        hideControlAndInvalidate(state, state.infoLabel);

        showActionButtonsForPage(state);
        setMenuButtonsVisible(state, true);
        updateFrontendMenuButtonLabels(state);
        setControlVisibility(state, state.emptyNewButton, false);
        setControlVisibility(state, state.emptyLoadButton, false);
        setControlVisibility(state, state.emptyValidateButton, false);

        setControlVisibility(state, state.tableLabel, false);
        setControlVisibility(state, state.tableList, false);
        setControlVisibility(state, state.squadLabel, false);
        setControlVisibility(state, state.squadList, false);
        setControlVisibility(state, state.transferLabel, false);
        setControlVisibility(state, state.transferList, false);

        const int shellLeft = padding + s(30);
        const int shellTop = padding + s(26);
        const int shellWidth = std::max(s(820), static_cast<int>(client.right - shellLeft * 2));
        const bool compactFrontMenu = state.settings.visualProfile == VisualProfile::Compact ||
                                      client.right < s(1380) || client.bottom < s(920);
        const bool ultraWideFrontMenu = client.right > s(2140);
        const int buttonTop = shellTop + s(214);
        const int controlBlockHeight = state.currentPage == GuiPage::MainMenu ? s(compactFrontMenu ? 108 : 92)
                                                                              : s(state.currentPage == GuiPage::Settings ? 288 : 64);
        const int panelsTop = buttonTop + controlBlockHeight + s(28);
        const int leftWidth = std::max(s(compactFrontMenu ? 320 : 360), shellWidth * (ultraWideFrontMenu ? 48 : 52) / 100);
        const int rightWidth = shellWidth - leftWidth - s(18);
        const int summaryHeight = std::max(s(230), static_cast<int>(client.bottom - panelsTop - s(100)));
        const int detailHeight = std::max(s(170), (summaryHeight - s(40)) / 2);
        scrollViewportTop = panelsTop;
        scrollViewportBottom = client.bottom - s(kStatusHeight) - s(8);
        scrollClipViewport = RECT{shellLeft + s(8), scrollViewportTop, shellLeft + shellWidth - s(8), scrollViewportBottom};

        if (state.currentPage == GuiPage::Saves) {
            // Distribucion adaptable a ventana normal y pantalla completa.
            const int contentLeft = shellLeft + s(16);
            const int contentWidth = shellWidth - s(32);
            const int columnGap = s(18);
            const int availableWidth = contentWidth - columnGap;

            const int savesLeftWidth = availableWidth * 56 / 100;
            const int savesRightWidth = availableWidth - savesLeftWidth;
            const int rightLeft = contentLeft + savesLeftWidth + columnGap;

            // Limite inferior compartido por ambas columnas.
            const int bodyTop = panelsTop + s(kPanelBodyOffset);
            const int bodyBottom = std::max(
                bodyTop + s(320),
                static_cast<int>(client.bottom) - s(74)
            );
            const int totalBodyHeight = bodyBottom - bodyTop;

            // Separacion suficiente entre los paneles derechos.
            const int rightPanelGap = s(40);
            const int rightDetailHeight = std::max(
                s(160),
                (totalBodyHeight - rightPanelGap - s(kPanelBodyOffset)) * 56 / 100
            );

            const int summaryTop = bodyTop + rightDetailHeight + rightPanelGap;
            const int summaryBodyTop = summaryTop + s(kPanelBodyOffset);
            const int summaryBodyHeight = std::max(
                s(74),
                bodyBottom - summaryBodyTop
            );

            // Columna izquierda: partidas guardadas.
            placeScrollableWindow(
                state.newsLabel,
                contentLeft + s(8), panelsTop + s(6),
                savesLeftWidth - s(16), s(kPanelLabelHeight)
            );

            placeScrollableWindow(
                state.newsList,
                contentLeft, bodyTop,
                savesLeftWidth, totalBodyHeight
            );

            // Columna derecha superior: detalles.
            placeScrollableWindow(
                state.detailLabel,
                rightLeft + s(8), panelsTop + s(6),
                savesRightWidth - s(16), s(kPanelLabelHeight)
            );

            placeScrollableWindow(
                state.detailEdit,
                rightLeft, bodyTop,
                savesRightWidth, rightDetailHeight
            );

            // Columna derecha inferior: resumen.
            placeScrollableWindow(
                state.summaryLabel,
                rightLeft + s(8), summaryTop + s(6),
                savesRightWidth - s(16), s(kPanelLabelHeight)
            );

            placeScrollableWindow(
                state.summaryEdit,
                rightLeft, summaryBodyTop,
                savesRightWidth, summaryBodyHeight
            );

            setControlVisibility(state, state.newsLabel, false);
            setControlVisibility(state, state.newsList, true);
            setControlVisibility(state, state.detailLabel, false);
            setControlVisibility(state, state.matchArchiveButton, false);
            setControlVisibility(state, state.detailEdit, true);
            setControlVisibility(state, state.summaryLabel, false);
            setControlVisibility(state, state.summaryEdit, true);
        } else {
            setControlVisibility(state, state.newsLabel, true);
            setControlVisibility(state, state.detailLabel, true);
            setControlVisibility(state, state.summaryLabel, true);
            placeScrollableWindow(state.summaryLabel, shellLeft + s(16), panelsTop, leftWidth, s(kPanelLabelHeight));
            placeScrollableWindow(state.summaryEdit, shellLeft + s(16), panelsTop + s(kPanelBodyOffset), leftWidth, summaryHeight);
            placeScrollableWindow(state.detailLabel, shellLeft + s(34) + leftWidth, panelsTop, rightWidth, s(kPanelLabelHeight));
            placeScrollableWindow(state.detailEdit, shellLeft + s(34) + leftWidth, panelsTop + s(kPanelBodyOffset), rightWidth, detailHeight);
            const int feedTop = panelsTop + detailHeight + s(44);
            placeScrollableWindow(state.newsLabel, shellLeft + s(34) + leftWidth, feedTop, rightWidth, s(kPanelLabelHeight));
            placeScrollableWindow(state.newsList, shellLeft + s(34) + leftWidth, feedTop + s(kPanelBodyOffset),
                                  rightWidth, summaryHeight - detailHeight - s(18));
        }

        if (state.currentPage == GuiPage::MainMenu) {
            // Usar UI principal limpia del menú de inicio.
            layoutMainMenuPanel(state, client);
        } else if (state.currentPage == GuiPage::Saves) {
            const int saveButtonWidth = clampValue(
                (shellWidth - s(56)) / 3, s(190), s(320)
            );
            const int saveButtonGap = s(14);
            const int saveButtonsWidth =
                saveButtonWidth * 3 + saveButtonGap * 2;
            const int saveButtonsLeft =
                shellLeft + (shellWidth - saveButtonsWidth) / 2;

            placeFixedWindow(
                state.menuLoadButton,
                saveButtonsLeft, buttonTop,
                saveButtonWidth, s(40)
            );

            placeFixedWindow(
                state.menuDeleteSaveButton,
                saveButtonsLeft + saveButtonWidth + saveButtonGap,
                buttonTop, saveButtonWidth, s(40)
            );

            placeFixedWindow(
                state.menuBackButton,
                saveButtonsLeft + (saveButtonWidth + saveButtonGap) * 2,
                buttonTop, saveButtonWidth, s(40)
            );
            setControlVisibility(state, state.menuContinueButton, false);
            setControlVisibility(state, state.menuPlayButton, false);
            setControlVisibility(state, state.menuSettingsButton, false);
            setControlVisibility(state, state.menuLoadButton, true);
            setControlVisibility(state, state.menuDeleteSaveButton, true);
            setControlVisibility(state, state.menuCreditsButton, false);
            setControlVisibility(state, state.menuExitButton, false);
            setControlVisibility(state, state.menuBackButton, true);
            setControlVisibility(state, state.menuVolumeButton, false);
            setControlVisibility(state, state.menuDifficultyButton, false);
            setControlVisibility(state, state.menuSpeedButton, false);
            setControlVisibility(state, state.menuSimulationButton, false);
            setControlVisibility(state, state.menuLanguageButton, false);
            setControlVisibility(state, state.menuTextSpeedButton, false);
            setControlVisibility(state, state.menuVisualButton, false);
            setControlVisibility(state, state.menuMusicModeButton, false);
            setControlVisibility(state, state.menuAudioFadeButton, false);
            setControlVisibility(state, state.menuApplySettingsButton, false);
            setControlVisibility(state, state.menuResetSettingsButton, false);
        } else if (state.currentPage == GuiPage::Settings) {
            // Diseno limpio para Configuraciones:
            // - sin subtitulo
            // - sin paneles informativos
            // - bloque de botones centrado y mas ordenado
            const int settingsGridWidth = std::min(s(1080), std::max(s(860), shellWidth - s(80)));
            const int settingsLeft = shellLeft + (shellWidth - settingsGridWidth) / 2;
            const int settingsGap = s(14);
            const int settingsButtonWidth = (settingsGridWidth - settingsGap) / 2;
            const int settingsButtonHeight = s(54);
            const int settingsRowGap = s(14);
            const int settingsTop = buttonTop - s(8);

            const int leftX = settingsLeft;
            const int rightX = settingsLeft + settingsButtonWidth + settingsGap;
            const int stepY = settingsButtonHeight + settingsRowGap;

            // Mostrar solo controles de configuracion
            setControlVisibility(state, state.menuPlayButton, false);
            setControlVisibility(state, state.menuSettingsButton, false);
            setControlVisibility(state, state.menuContinueButton, false);
            setControlVisibility(state, state.menuLoadButton, false);
            setControlVisibility(state, state.menuDeleteSaveButton, false);
            setControlVisibility(state, state.menuCreditsButton, false);
            setControlVisibility(state, state.menuExitButton, false);

            setControlVisibility(state, state.menuVolumeButton, true);
            setControlVisibility(state, state.menuDifficultyButton, true);
            setControlVisibility(state, state.menuSpeedButton, true);
            setControlVisibility(state, state.menuSimulationButton, true);
            setControlVisibility(state, state.menuLanguageButton, true);
            setControlVisibility(state, state.menuTextSpeedButton, true);
            setControlVisibility(state, state.menuVisualButton, true);
            setControlVisibility(state, state.menuMusicModeButton, true);
            setControlVisibility(state, state.menuAudioFadeButton, true);
            setControlVisibility(state, state.menuResetSettingsButton, true);
            setControlVisibility(state, state.menuBackButton, true);

            // Mantener visible la accion Aplicar ajustes.
            setControlVisibility(state, state.menuApplySettingsButton, true);

            // Forzar ocultacion de cualquier control residual que pueda quedar visible.
            setControlVisibility(state, state.summaryLabel, false);
            setControlVisibility(state, state.summaryEdit, false);
            setControlVisibility(state, state.detailLabel, false);
            setControlVisibility(state, state.matchArchiveButton, false);
            setControlVisibility(state, state.detailEdit, false);
            setControlVisibility(state, state.newsLabel, false);
            setControlVisibility(state, state.newsList, false);
            setControlVisibility(state, state.statusLabel, false);

            // Reubicar botones en una cuadricula centrada
            placeFixedWindow(state.menuVolumeButton,       leftX,  settingsTop + stepY * 0, settingsButtonWidth, settingsButtonHeight);
            placeFixedWindow(state.menuDifficultyButton,   rightX, settingsTop + stepY * 0, settingsButtonWidth, settingsButtonHeight);

            placeFixedWindow(state.menuSpeedButton,        leftX,  settingsTop + stepY * 1, settingsButtonWidth, settingsButtonHeight);
            placeFixedWindow(state.menuSimulationButton,   rightX, settingsTop + stepY * 1, settingsButtonWidth, settingsButtonHeight);

            placeFixedWindow(state.menuLanguageButton,     leftX,  settingsTop + stepY * 2, settingsButtonWidth, settingsButtonHeight);
            placeFixedWindow(state.menuTextSpeedButton,    rightX, settingsTop + stepY * 2, settingsButtonWidth, settingsButtonHeight);

            placeFixedWindow(state.menuVisualButton,       leftX,  settingsTop + stepY * 3, settingsButtonWidth, settingsButtonHeight);
            placeFixedWindow(state.menuMusicModeButton,    rightX, settingsTop + stepY * 3, settingsButtonWidth, settingsButtonHeight);

            placeFixedWindow(state.menuAudioFadeButton,    leftX,  settingsTop + stepY * 4, settingsButtonWidth, settingsButtonHeight);
            placeFixedWindow(state.menuBackButton,         rightX, settingsTop + stepY * 4, settingsButtonWidth, settingsButtonHeight);

            // Fila final de acciones
            placeFixedWindow(state.menuApplySettingsButton,
                             leftX, settingsTop + stepY * 5,
                             settingsButtonWidth, settingsButtonHeight);
            placeFixedWindow(state.menuResetSettingsButton,
                             rightX, settingsTop + stepY * 5,
                             settingsButtonWidth, settingsButtonHeight);
        } else {
            // Diseno limpio de Creditos.
            const int creditsLeft = shellLeft + s(16);
            const int creditsWidth = shellWidth - s(32);
            const int creditsGap = s(18);

            const int creditsButtonWidth = s(180);
            const int creditsButtonHeight = s(40);
            const int creditsButtonLeft = shellLeft + (shellWidth - creditsButtonWidth) / 2;
            const int creditsButtonTop = buttonTop - s(24);

            placeFixedWindow(
                state.menuBackButton,
                creditsButtonLeft, creditsButtonTop,
                creditsButtonWidth, creditsButtonHeight
            );

            setControlVisibility(state, state.menuContinueButton, false);
            setControlVisibility(state, state.menuPlayButton, false);
            setControlVisibility(state, state.menuSettingsButton, false);
            setControlVisibility(state, state.menuLoadButton, false);
            setControlVisibility(state, state.menuDeleteSaveButton, false);
            setControlVisibility(state, state.menuCreditsButton, false);
            setControlVisibility(state, state.menuExitButton, false);

            setControlVisibility(state, state.menuVolumeButton, false);
            setControlVisibility(state, state.menuDifficultyButton, false);
            setControlVisibility(state, state.menuSpeedButton, false);
            setControlVisibility(state, state.menuSimulationButton, false);
            setControlVisibility(state, state.menuLanguageButton, false);
            setControlVisibility(state, state.menuTextSpeedButton, false);
            setControlVisibility(state, state.menuVisualButton, false);
            setControlVisibility(state, state.menuMusicModeButton, false);
            setControlVisibility(state, state.menuAudioFadeButton, false);
            setControlVisibility(state, state.menuApplySettingsButton, false);
            setControlVisibility(state, state.menuResetSettingsButton, false);
            setControlVisibility(state, state.menuBackButton, true);

            setControlVisibility(state, state.newsLabel, false);
            setControlVisibility(state, state.detailLabel, false);
            setControlVisibility(state, state.matchArchiveButton, false);
            setControlVisibility(state, state.summaryLabel, false);

            setControlVisibility(state, state.newsList, true);
            setControlVisibility(state, state.detailEdit, true);
            setControlVisibility(state, state.summaryEdit, true);

            const int creditsPanelsTop = creditsButtonTop + creditsButtonHeight + s(62);
            const int creditsBodyTop = creditsPanelsTop + s(kPanelBodyOffset);
            const int creditsBodyBottom = std::max(
                creditsBodyTop + s(300),
                static_cast<int>(client.bottom) - s(78)
            );
            const int creditsBodyHeight = creditsBodyBottom - creditsBodyTop;

            const int creditsColumnWidth = (creditsWidth - creditsGap * 2) / 3;
            const int creditsCol1Left = creditsLeft;
            const int creditsCol2Left = creditsCol1Left + creditsColumnWidth + creditsGap;
            const int creditsCol3Left = creditsCol2Left + creditsColumnWidth + creditsGap;

            placeScrollableWindow(
                state.newsList,
                creditsCol1Left, creditsBodyTop,
                creditsColumnWidth, creditsBodyHeight
            );

            placeScrollableWindow(
                state.detailEdit,
                creditsCol2Left, creditsBodyTop,
                creditsColumnWidth, creditsBodyHeight
            );

            placeScrollableWindow(
                state.summaryEdit,
                creditsCol3Left, creditsBodyTop,
                creditsColumnWidth, creditsBodyHeight
            );
        }
        state.layout.statusBar = RECT{};
        // Sin barra de estado en Cargar partida.
        setControlVisibility(state, state.statusLabel, false);
        // Evitar barras blancas innecesarias en los paneles de guardados.
        const bool showFrontPanelScrollbars = state.currentPage != GuiPage::Saves && state.currentPage != GuiPage::Credits;
        ShowScrollBar(state.detailEdit, SB_VERT, showFrontPanelScrollbars);
        ShowScrollBar(state.summaryEdit, SB_VERT, showFrontPanelScrollbars);
        applyEditInteriorPadding(state, state.summaryEdit, 10, 8);
        applyEditInteriorPadding(state, state.detailEdit, 10, 8);
        applyEditInteriorPadding(state, state.managerEdit, 8, 0);
        if (syncScrollState()) return;
        return;
    }

    if (newCareerLayout) {
        // Los selectores y las acciones del formulario permanecen visibles al redimensionar.
        for (HWND hwnd : navButtons) setControlVisibility(state, hwnd, false);
        for (HWND hwnd : {state.loadButton, state.saveButton, state.simulateButton}) {
            setControlVisibility(state, hwnd, false);
        }

        const std::array<HWND, 15> setupHiddenActions = {
            state.individualTrainingButton,
            state.scoutActionButton, state.shortlistButton, state.followShortlistButton,
            state.buyButton, state.preContractButton, state.loanButton, state.renewButton,
            state.sellButton, state.planButton, state.instructionButton,
            state.youthUpgradeButton, state.trainingUpgradeButton,
            state.scoutingUpgradeButton, state.stadiumUpgradeButton
        };
        for (HWND hwnd : setupHiddenActions) setControlVisibility(state, hwnd, false);

        setMenuButtonsVisible(state, false);

        setControlVisibility(state, state.validateButton, false);
        setControlVisibility(state, state.displayModeButton, false);
        setControlVisibility(state, state.filterLabel, false);
        setControlVisibility(state, state.filterCombo, false);
        setControlVisibility(state, state.globalSearchEdit, false);

        setControlVisibility(state, state.tableLabel, false);
        setControlVisibility(state, state.tableList, false);
        setControlVisibility(state, state.squadLabel, false);
        setControlVisibility(state, state.squadList, false);
        setControlVisibility(state, state.transferLabel, false);
        setControlVisibility(state, state.transferList, false);
        setControlVisibility(state, state.newsLabel, false);
        setControlVisibility(state, state.newsList, false);
        setControlVisibility(state, state.detailLabel, false);
        setControlVisibility(state, state.matchArchiveButton, false);
        setControlVisibility(state, state.detailEdit, false);

        setControlVisibility(state, state.emptyNewButton, false);
        setControlVisibility(state, state.emptyLoadButton, false);
        setControlVisibility(state, state.emptyValidateButton, false);

        setControlVisibility(state, state.breadcrumbLabel, true);
        setControlVisibility(state, state.pageTitleLabel, true);
        setControlVisibility(state, state.infoLabel, true);

        setControlVisibility(state, state.divisionLabel, true);
        setControlVisibility(state, state.divisionCombo, true);
        setControlVisibility(state, state.teamLabel, true);
        setControlVisibility(state, state.teamCombo, true);
        setControlVisibility(state, state.managerLabel, true);
        setControlVisibility(state, state.managerEdit, true);
        setControlVisibility(state, state.managerHelpLabel, true);

        setControlVisibility(state, state.summaryLabel, true);
        setControlVisibility(state, state.summaryEdit, true);

        setControlVisibility(state, state.frontMenuButton, true);
        setControlVisibility(state, state.newCareerButton, true);
        setControlVisibility(state, state.statusLabel, false);

        setWindowTextUtf8(state.frontMenuButton, "Volver");
        setWindowTextUtf8(state.newCareerButton, "Comenzar carrera");
        setWindowTextUtf8(state.summaryLabel, "Vista previa de la carrera");

        state.pageScrollY = 0;
        state.pageContentHeight = static_cast<int>(client.bottom);
        state.maxPageScrollY = 0;
        ShowScrollBar(state.window, SB_VERT, FALSE);

        const bool small = client.bottom < s(740) || client.right < s(1180);
        const int shellMargin = s(small ? 22 : 54);
        const int shellLeft = shellMargin;
        const int shellTop = s(small ? 16 : 34);
        const int shellWidth = std::max(1, static_cast<int>(client.right) - 2 * shellMargin);
        const int shellBottom = client.bottom - s(small ? 16 : 28);

        state.layout.contentShell = makeRect(
            shellLeft,
            shellTop,
            shellWidth,
            shellBottom - shellTop
        );
        state.layout.shellInner = shrinkRect(
            state.layout.contentShell,
            s(small ? 18 : 32),
            s(small ? 14 : 26)
        );

        const int innerLeft = state.layout.shellInner.left;
        const int innerTop = state.layout.shellInner.top;
        const int innerWidth = rectWidth(state.layout.shellInner);


        // Encabezado.
        state.layout.pageHeader = makeRect(
            innerLeft,
            innerTop,
            innerWidth,
            s(small ? 86 : 104)
        );
        state.layout.headerTextArea = state.layout.pageHeader;

        state.layout.breadcrumb = makeRect(
            innerLeft,
            innerTop,
            innerWidth,
            s(kBreadcrumbHeight)
        );
        state.layout.pageTitle = makeRect(
            innerLeft,
            state.layout.breadcrumb.bottom + s(4),
            innerWidth,
            s(kPageTitleHeight)
        );
        state.layout.infoLine = makeRect(
            innerLeft,
            state.layout.pageTitle.bottom + s(4),
            innerWidth,
            s(kPageInfoHeight)
        );

        placeFixedWindow(
            state.breadcrumbLabel,
            state.layout.breadcrumb.left,
            state.layout.breadcrumb.top,
            rectWidth(state.layout.breadcrumb),
            rectHeight(state.layout.breadcrumb)
        );
        placeFixedWindow(
            state.pageTitleLabel,
            state.layout.pageTitle.left,
            state.layout.pageTitle.top,
            rectWidth(state.layout.pageTitle),
            rectHeight(state.layout.pageTitle)
        );
        placeFixedWindow(
            state.infoLabel,
            state.layout.infoLine.left,
            state.layout.infoLine.top,
            rectWidth(state.layout.infoLine),
            rectHeight(state.layout.infoLine)
        );

        // Formulario principal.
        const int formTop = state.layout.pageHeader.bottom + s(small ? 12 : 30);
        const int formGap = s(small ? 14 : 24);
        const int labelHeight = s(22);
        const int inputHeight = s(kHeaderFieldHeight);
        const bool stackedSetup = innerWidth < s(660);

        auto placeSetupField = [&](HWND label,
                                   HWND field,
                                   int x,
                                   int y,
                                   int width,
                                   bool combo) {
            placeFixedWindow(label, x, y, width, labelHeight);

            RECT fieldRect = makeRect(
                x,
                y + labelHeight + s(6),
                width,
                inputHeight
            );

            if (combo) {
                RECT comboRect = controlRectForCombo(
                    fieldRect,
                    s(kComboPopupHeight)
                );
                placeFixedWindow(
                    field,
                    comboRect.left,
                    comboRect.top,
                    rectWidth(comboRect),
                    rectHeight(comboRect)
                );
            } else {
                placeFixedWindow(
                    field,
                    fieldRect.left,
                    fieldRect.top,
                    rectWidth(fieldRect),
                    rectHeight(fieldRect)
                );
            }
        };

        int formBottom = formTop;

        if (stackedSetup) {
            const int fieldWidth = std::min(innerWidth, s(620));
            const int fieldLeft = innerLeft + std::max(0, (innerWidth - fieldWidth) / 2);
            const int rowStep = labelHeight + inputHeight + s(22);

            placeSetupField(
                state.divisionLabel,
                state.divisionCombo,
                fieldLeft,
                formTop,
                fieldWidth,
                true
            );

            placeSetupField(
                state.teamLabel,
                state.teamCombo,
                fieldLeft,
                formTop + rowStep,
                fieldWidth,
                true
            );

            placeSetupField(
                state.managerLabel,
                state.managerEdit,
                fieldLeft,
                formTop + rowStep * 2,
                fieldWidth,
                false
            );

            placeFixedWindow(
                state.managerHelpLabel,
                fieldLeft,
                formTop + rowStep * 2 + labelHeight + inputHeight + s(10),
                fieldWidth,
                s(kHeaderHintHeight)
            );

            formBottom = formTop + rowStep * 3 + s(8);
        } else {
            const int fieldWidth = (innerWidth - formGap * 2) / 3;
            const int divisionX = innerLeft;
            const int teamX = divisionX + fieldWidth + formGap;
            const int managerX = teamX + fieldWidth + formGap;

            placeSetupField(
                state.divisionLabel,
                state.divisionCombo,
                divisionX,
                formTop,
                fieldWidth,
                true
            );

            placeSetupField(
                state.teamLabel,
                state.teamCombo,
                teamX,
                formTop,
                fieldWidth,
                true
            );

            placeSetupField(
                state.managerLabel,
                state.managerEdit,
                managerX,
                formTop,
                fieldWidth,
                false
            );

            placeFixedWindow(
                state.managerHelpLabel,
                managerX,
                formTop + labelHeight + inputHeight + s(10),
                fieldWidth,
                s(kHeaderHintHeight)
            );

            formBottom = formTop + labelHeight + inputHeight + s(small ? 38 : 52);
        }

        applyEditInteriorPadding(state, state.managerEdit, 8, 0);

        // Tarjeta de vista previa.
        const int previewTop = formBottom + s(small ? 12 : 26);
        const int buttonsHeight = s(small ? 36 : 42);
        const int buttonsGap = s(small ? 10 : 18);
        // Reservar primero la fila de acciones. Solo la vista previa puede desplazarse.
        const int actionTop = shellBottom - s(small ? 14 : 58) - buttonsHeight;
        const int previewHeight = std::max(0, actionTop - buttonsGap - previewTop);

        RECT previewOuter = makeRect(
            innerLeft,
            previewTop,
            innerWidth,
            previewHeight
        );

        state.layout.summaryPanel = buildPanelBounds(
            previewOuter,
            s(kPanelTitleHeight),
            s(kPanelContentPadding),
            s(kPanelHeaderGap)
        );

        placeFixedWindow(
            state.summaryLabel,
            state.layout.summaryPanel.title.left,
            state.layout.summaryPanel.title.top,
            rectWidth(state.layout.summaryPanel.title),
            rectHeight(state.layout.summaryPanel.title)
        );

        placeFixedWindow(
            state.summaryEdit,
            state.layout.summaryPanel.body.left,
            state.layout.summaryPanel.body.top,
            rectWidth(state.layout.summaryPanel.body),
            rectHeight(state.layout.summaryPanel.body)
        );

        applyEditInteriorPadding(state, state.summaryEdit, 14, 10);
        ShowScrollBar(state.summaryEdit, SB_VERT, previewHeight < s(280));

        // Acciones finales.
        const int backWidth = s(160);
        const int startWidth = s(230);
        const int actionGap = s(16);
        const int actionsWidth = backWidth + actionGap + startWidth;
        const int actionsLeft = innerLeft + std::max(0, (innerWidth - actionsWidth) / 2);

        placeFixedWindow(
            state.frontMenuButton,
            actionsLeft,
            actionTop,
            backWidth,
            buttonsHeight
        );
        placeFixedWindow(
            state.newCareerButton,
            actionsLeft + backWidth + actionGap,
            actionTop,
            startWidth,
            buttonsHeight
        );

        state.layout.statusBar = RECT{};

        return;
    }
    if (dashboardLayout && state.career.myTeam) {
        layoutCareerDashboard(state, client);
        applyEditInteriorPadding(state, state.summaryEdit, 10, 8);
        applyEditInteriorPadding(state, state.detailEdit, 10, 8);
        if (syncScrollState()) return;
        return;
    }

    if (!scrolling) {
        const bool searching = state.currentPage == GuiPage::Transfers && state.globalSearchActive;
        for (HWND hwnd : topControls) setControlVisibility(state, hwnd, !searching || hwnd != state.filterCombo);
        for (HWND hwnd : topLabels) setControlVisibility(state, hwnd, !transferHeader || hwnd != state.filterLabel);
        for (HWND hwnd : navButtons) setControlVisibility(state, hwnd, true);
        for (HWND hwnd : headerButtons) setControlVisibility(state, hwnd, true);
        setControlVisibility(state, state.validateButton, true);
        setControlVisibility(state, state.breadcrumbLabel, true);
        setControlVisibility(state, state.pageTitleLabel, true);
        setControlVisibility(state, state.infoLabel, true);
        setMenuButtonsVisible(state, false);
        setControlVisibility(state, state.emptyNewButton, false);
        setControlVisibility(state, state.emptyLoadButton, false);
        setControlVisibility(state, state.emptyValidateButton, false);
    }

    const int fieldHeight = s(kHeaderFieldHeight);
    if (header.compact) {
        if (!scrolling) {
            for (HWND control : {state.divisionLabel, state.divisionCombo, state.teamLabel,
                                 state.teamCombo, state.managerHelpLabel, state.breadcrumbLabel}) {
                setControlVisibility(state, control, false);
            }
            const RECT manager = compactManagerField(state, client);
            placeFixedWindow(state.managerLabel, manager.left, s(13), rectWidth(manager), s(20));
            placeFixedWindow(state.managerEdit, manager.left, manager.top, rectWidth(manager), rectHeight(manager));
            applyEditInteriorPadding(state, state.managerEdit, 6, 0);

            const std::array<HWND, 7> buttons{state.newCareerButton, state.loadButton,
                state.saveButton, state.simulateButton, state.frontMenuButton,
                state.displayModeButton, state.validateButton};
            const int columns = header.buttonColumns;
            const int gap = s(7);
            const int span = client.right - 2 * s(18) + gap;
            for (int i = 0; i < static_cast<int>(buttons.size()); ++i) {
                const int row = i / columns;
                const int col = i % columns;
                const int count = std::min(columns, static_cast<int>(buttons.size()) - row * columns);
                const int x = s(18) + col * span / count;
                const int right = s(18) + (col + 1) * span / count - gap;
                placeFixedWindow(buttons[i], x, s(header.buttonsTop + 36 * row), right - x, s(30));
            }
        }
    } else {
        const int primaryButtonHeight = s(kHeaderButtonHeight);
        const int buttonGap = s(10);
        int buttonRight = client.right - padding;
        int buttonTop = s(header.buttonsTop);
        int topRowLeftmostButton = client.right - padding;
        auto placeHeaderButton = [&](HWND hwnd, int width) {
            if (!header.shareTopRow && buttonRight - width < padding) {
                buttonRight = client.right - padding;
                buttonTop += primaryButtonHeight + s(kHeaderRowGap);
            }
            buttonRight -= width;
            placeFixedWindow(hwnd, buttonRight, buttonTop, width, primaryButtonHeight);
            if (buttonTop == s(header.buttonsTop)) topRowLeftmostButton = std::min(topRowLeftmostButton, buttonRight);
            buttonRight -= buttonGap;
        };
        placeHeaderButton(state.validateButton, s(94));
        placeHeaderButton(state.displayModeButton, s(154));
        placeHeaderButton(state.frontMenuButton, s(138));
        placeHeaderButton(state.simulateButton, s(126));
        placeHeaderButton(state.saveButton, s(112));
        placeHeaderButton(state.loadButton, s(112));
        placeHeaderButton(state.newCareerButton, s(156));

        // Las secciones de carrera comparten la barra sin cambiar sus comandos.
        if (!scrolling && usesClubPageStyle(state.currentPage) &&
            !header.shareTopRow &&
            client.right >= s(1500)) {

            const std::array<HWND, 7> headerActions = {
                state.newCareerButton,
                state.loadButton,
                state.saveButton,
                state.simulateButton,
                state.frontMenuButton,
                state.displayModeButton,
                state.validateButton
            };

            const int toolbarLeft = s(350);
            const int toolbarRight =
                static_cast<int>(client.right) - s(20);
            const int toolbarGap = s(10);
            const int toolbarTop = s(header.buttonsTop);
            const int toolbarHeight = s(38);

            const int toolbarButtonWidth =
                (toolbarRight - toolbarLeft -
                 toolbarGap * 6) / 7;

            if (toolbarButtonWidth >= s(115)) {
                for (size_t index = 0;
                     index < headerActions.size();
                     ++index) {

                    HWND button = headerActions[index];

                    if (button && IsWindow(button)) {
                        const int x = toolbarLeft +
                            static_cast<int>(index) *
                            (toolbarButtonWidth + toolbarGap);

                        MoveWindow(
                            button,
                            x,
                            toolbarTop,
                            toolbarButtonWidth,
                            toolbarHeight,
                            TRUE);
                    }
                }
            }
        }

        int headerRightLimit = header.shareTopRow ? topRowLeftmostButton - s(12) : client.right - padding;
        if (usesClubPageStyle(state.currentPage) && state.career.myTeam) {
            headerRightLimit = static_cast<int>(client.right) - s(kClubFieldsRightInset);
        }

        const int fieldTop = s(16);
        const int hintHeight = s(kHeaderHintHeight);
        const int blockGap = s(20);
        const int rowTwoTop = fieldTop + fieldHeight + s(kHeaderRowGap);
        const int rowThreeTop = rowTwoTop + fieldHeight + s(kHeaderRowGap);
        const int controlsLeft = s(20);
        const int controlsAvailableWidth = std::max(s(320), headerRightLimit - controlsLeft);
        const int maxControlRowWidth = header.stackedControls ? s(520) : (header.splitControls ? s(820) : s(1120));
        const int headerAvailableWidth = std::max(s(320), std::min(maxControlRowWidth, controlsAvailableWidth));
        int managerFieldLeft = s(20);
        int managerFieldTop = fieldTop;
        int managerFieldWidth = s(240);

        auto placeFieldBlock = [&](HWND label, int labelWidth, HWND field, int inputOffset, int x, int y, int width, bool comboField) {
            int fieldWidth = std::max(s(150), width - inputOffset);
            placeFixedWindow(label, x, y + s(4), labelWidth, s(22));
            RECT fieldRect = makeRect(x + inputOffset, y, fieldWidth, fieldHeight);
            if (comboField) {
                RECT comboRect = controlRectForCombo(fieldRect, s(kComboPopupHeight));
                placeFixedWindow(field, comboRect.left, comboRect.top, rectWidth(comboRect), rectHeight(comboRect));
            } else {
                placeFixedWindow(field, fieldRect.left, fieldRect.top, rectWidth(fieldRect), rectHeight(fieldRect));
            }
            if (field == state.managerEdit) {
                managerFieldLeft = fieldRect.left;
                managerFieldTop = fieldRect.top;
                managerFieldWidth = fieldWidth;
            }
        };

        if (header.stackedControls) {
            placeFieldBlock(state.divisionLabel, s(78), state.divisionCombo, s(90), s(20), fieldTop, headerAvailableWidth, true);
            placeFieldBlock(state.teamLabel, s(46), state.teamCombo, s(56), s(20), rowTwoTop, headerAvailableWidth, true);
            placeFieldBlock(state.managerLabel, s(78), state.managerEdit, s(86), s(20), rowThreeTop, std::min(s(430), headerAvailableWidth), false);
        } else if (header.splitControls) {
            int rowOneWidth = headerAvailableWidth - blockGap;
            int divisionBlockWidth = std::max(s(250), rowOneWidth * 40 / 100);
            int teamBlockWidth = rowOneWidth - divisionBlockWidth;
            placeFieldBlock(state.divisionLabel, s(78), state.divisionCombo, s(90), s(20), fieldTop, divisionBlockWidth, true);
            placeFieldBlock(state.teamLabel, s(46), state.teamCombo, s(56), s(20) + divisionBlockWidth + blockGap, fieldTop, teamBlockWidth, true);
            placeFieldBlock(state.managerLabel, s(78), state.managerEdit, s(86), s(20), rowTwoTop, std::min(s(440), headerAvailableWidth), false);
        } else {
            int rowOneWidth = headerAvailableWidth - blockGap * 2;
            int divisionBlockWidth = clampValue(rowOneWidth * 28 / 100, s(300), s(360));
            int managerBlockWidth = clampValue(rowOneWidth * 32 / 100, s(380), s(460));
            int teamBlockWidth = rowOneWidth - divisionBlockWidth - managerBlockWidth;
            int divisionX = s(20);
            int teamX = divisionX + divisionBlockWidth + blockGap;
            int managerX = teamX + teamBlockWidth + blockGap;
            placeFieldBlock(state.divisionLabel, s(78), state.divisionCombo, s(90), divisionX, fieldTop, divisionBlockWidth, true);
            placeFieldBlock(state.teamLabel, s(46), state.teamCombo, s(56), teamX, fieldTop, teamBlockWidth, true);
            placeFieldBlock(state.managerLabel, s(78), state.managerEdit, s(86), managerX, fieldTop, managerBlockWidth, false);
        }
        placeFixedWindow(state.managerHelpLabel,
                    managerFieldLeft,
                    managerFieldTop + fieldHeight + s(3),
                    managerFieldWidth,
                    hintHeight);
        if (!scrolling) applyEditInteriorPadding(state, state.managerEdit, 8, 0);
    }

    state.layout.topBar = makeRect(0, 0, static_cast<int>(client.right), topBarHeight);
    state.layout.statusBar = RECT{};
    const int chromeBottom = std::max(topBarHeight + s(180),
                                      static_cast<int>(client.bottom) - padding);
    state.layout.sideMenu = makeRect(padding, topBarHeight, sideWidth, chromeBottom - topBarHeight);
    state.layout.sideMenuTitle = makeRect(state.layout.sideMenu.left + s(12),
                                          state.layout.sideMenu.top + s(10),
                                          std::max(0, rectWidth(state.layout.sideMenu) - s(24)),
                                          s(24));
    state.layout.contentShell = makeRect(state.layout.sideMenu.right + s(kContentGap),
                                         topBarHeight,
                                         std::max(0, static_cast<int>(client.right) - (static_cast<int>(state.layout.sideMenu.right) + s(kContentGap)) - padding),
                                         chromeBottom - topBarHeight);
    const int shellPadding = s(header.compact ? 10 : kShellPadding);
    state.layout.shellInner = shrinkRect(state.layout.contentShell, shellPadding, shellPadding);

    const int sideX = state.layout.sideMenu.left;
    int navY = state.layout.sideMenuTitle.bottom + s(12);
    // Mantener accesible Noticias incluso cuando el encabezado ocupa varias filas.
    const int navCount = static_cast<int>(navButtons.size());
    const int navAvailableHeight = static_cast<int>(state.layout.sideMenu.bottom) - navY - s(12);
    const int navGap = std::clamp((navAvailableHeight - navCount * s(32)) / (navCount - 1),
                                  s(2), s(8));
    const int navButtonHeight = std::max(1, (navAvailableHeight - navGap * (navCount - 1)) / navCount);
    for (HWND button : navButtons) {
        placeFixedWindow(button, sideX, navY, rectWidth(state.layout.sideMenu), navButtonHeight);
        navY += navButtonHeight + navGap;
    }

    RectCursor shellCursor{state.layout.shellInner};
    const bool filterVisible = state.filterCombo && IsWindowVisible(state.filterCombo);
    const bool searchVisible = state.globalSearchEdit && IsWindowVisible(state.globalSearchEdit);
    const bool headerFieldVisible = filterVisible || searchVisible;
    const int sectionGap = s(header.compact ? 8 : kPageSectionGap);
    const int compactHeaderWidth = transferHeader ? 756 : 530;
    const bool stackHeaderFilter = headerFieldVisible &&
        rectWidth(state.layout.shellInner) < s(header.compact ? compactHeaderWidth : 1040);
    const int pageHeaderHeight = s(header.compact ? 52 : kPageHeaderHeight) +
        (stackHeaderFilter ? s(kHeaderFieldHeight + 18) : 0);
    state.layout.pageHeader = takeTop(shellCursor, pageHeaderHeight, sectionGap);
    const int tacticsScrollTop =
        std::min(
            static_cast<int>(state.layout.shellInner.bottom) - 1,
            static_cast<int>(state.layout.pageHeader.bottom) + sectionGap);

    if (state.currentPage == GuiPage::Tactics) {
        scrollViewportTop = tacticsScrollTop;
        scrollViewportBottom = state.layout.shellInner.bottom;
        scrollClipViewport = RECT{
            state.layout.shellInner.left,
            tacticsScrollTop,
            state.layout.shellInner.right,
            state.layout.shellInner.bottom
        };
    }
    state.layout.headerTextArea = state.layout.pageHeader;
    if (headerFieldVisible) {
        if (stackHeaderFilter) {
            const int filterAreaHeight = s(kHeaderFieldHeight + 10);
            state.layout.headerFilterArea = makeRect(state.layout.pageHeader.left,
                                                     state.layout.pageHeader.bottom - filterAreaHeight,
                                                     rectWidth(state.layout.pageHeader),
                                                     filterAreaHeight);
            state.layout.headerTextArea.bottom = std::max(state.layout.headerTextArea.top,
                                                          state.layout.headerFilterArea.top - s(8));
        } else {
            RectCursor headerCursor{state.layout.pageHeader};
            const int minFilterWidth = std::min(rectWidth(state.layout.pageHeader), s(transferHeader ? 340 : 250));
            const int preferredFilterWidth = std::max(minFilterWidth, rectWidth(state.layout.pageHeader) / 3);
            const int maxFilterWidth = std::max(minFilterWidth, rectWidth(state.layout.pageHeader) - s(320));
            const int filterWidth = clampValue(preferredFilterWidth, minFilterWidth, maxFilterWidth);
            state.layout.headerFilterArea = takeRight(headerCursor, filterWidth, s(kPanelGap));
            state.layout.headerTextArea = headerCursor.remaining;
        }
    }

    RectCursor headerTextCursor{state.layout.headerTextArea};
    state.layout.breadcrumb = header.compact ? RECT{} : takeTop(headerTextCursor, s(kBreadcrumbHeight), s(4));
    state.layout.pageTitle = takeTop(headerTextCursor, s(kPageTitleHeight), header.compact ? 0 : s(6));
    state.layout.infoLine = takeTop(headerTextCursor, s(kPageInfoHeight), 0);
    if (showTransferPages) {
        const int gap = s(5);
        const int buttonWidth = s(34);
        const int comboWidth = s(108);
        const int right = state.layout.pageTitle.right;
        const int left = right - buttonWidth * 2 - comboWidth - gap * 2;
        const int top = state.layout.headerTextArea.top +
                        (rectHeight(state.layout.headerTextArea) - fieldHeight) / 2;
        state.layout.pageTitle.right = left - s(8);
        state.layout.infoLine.right = state.layout.pageTitle.right;
        placeFixedWindow(state.transferPrevPage, left, top, buttonWidth, s(26));
        placeFixedWindow(state.transferPageCombo, left + buttonWidth + gap, top, comboWidth, s(kComboPopupHeight));
        placeFixedWindow(state.transferNextPage, right - buttonWidth, top, buttonWidth, s(26));
    }
    if (!header.compact) placeFixedWindow(state.breadcrumbLabel,
                     state.layout.breadcrumb.left,
                     state.layout.breadcrumb.top,
                     rectWidth(state.layout.breadcrumb),
                     rectHeight(state.layout.breadcrumb));
    placeFixedWindow(state.pageTitleLabel,
                     state.layout.pageTitle.left,
                     state.layout.pageTitle.top,
                     rectWidth(state.layout.pageTitle),
                     rectHeight(state.layout.pageTitle));
    placeFixedWindow(state.infoLabel,
                     state.layout.infoLine.left,
                     state.layout.infoLine.top,
                     rectWidth(state.layout.infoLine),
                     rectHeight(state.layout.infoLine));
    if (transferHeader && headerFieldVisible) {
        const int width = s(searchVisible ? 136 : 82);
        RECT& area = state.layout.headerFilterArea;
        const int top = area.top + (rectHeight(area) - fieldHeight) / 2;
        placeFixedWindow(state.transferSearchToggle, area.right - width, top, width, s(26));
        area.right -= width + s(8);
        if (searchVisible) {
            placeFixedWindow(state.transferSearchClear, area.right - s(30), top, s(30), s(26));
            area.right -= s(34);
        }
    }
    if (filterVisible) {
        const int filterLabelWidth = s(transferHeader ? 78 : 56);
        const int filterTop = state.layout.headerFilterArea.top +
                              std::max(0, (rectHeight(state.layout.headerFilterArea) - fieldHeight) / 2);
        state.layout.filterLabel = makeRect(state.layout.headerFilterArea.left,
                                            filterTop + s(4),
                                            filterLabelWidth,
                                            s(20));
        RECT filterFieldRect = makeRect(state.layout.headerFilterArea.left + filterLabelWidth + s(10),
                                        filterTop,
                                        std::max(s(140), rectWidth(state.layout.headerFilterArea) - filterLabelWidth - s(10)),
                                        fieldHeight);
        state.layout.filterField = controlRectForCombo(filterFieldRect, s(kComboPopupHeight));
        if (transferHeader) {
            placeFixedWindow(state.transferFiltersButton, state.layout.headerFilterArea.left,
                             filterTop, filterLabelWidth, s(26));
        } else {
            placeFixedWindow(state.filterLabel, state.layout.filterLabel.left, state.layout.filterLabel.top,
                             rectWidth(state.layout.filterLabel), rectHeight(state.layout.filterLabel));
        }
        placeFixedWindow(state.filterCombo,
                         state.layout.filterField.left,
                         state.layout.filterField.top,
                         rectWidth(state.layout.filterField),
                         rectHeight(state.layout.filterField));
    } else if (searchVisible) {
        const int searchTop = state.layout.headerFilterArea.top +
                              std::max(0, (rectHeight(state.layout.headerFilterArea) - fieldHeight) / 2);
        placeFixedWindow(state.globalSearchEdit,
                         state.layout.headerFilterArea.left,
                         searchTop,
                         rectWidth(state.layout.headerFilterArea),
                         s(26));
    }

    RECT pitchDoc{};
    if (tactics) {
        const int height = std::clamp(scrollViewportBottom - tacticsScrollTop - s(4), s(304), s(425));
        pitchDoc = RECT{contentLeft, tacticsScrollTop, contentLeft + availableMainWidth, tacticsScrollTop + height};
        shellCursor.remaining.top = pitchDoc.bottom + s(kPanelGap);
    }
    // En Tácticas el editor se desplaza con el campo y puede quedar bajo la ventana.
    auto takeSection = [&](int height, int gap) {
        if (!tactics) return takeTop(shellCursor, height, gap);
        RECT row = shellCursor.remaining;
        row.bottom = row.top + height;
        shellCursor.remaining.top = row.bottom + gap;
        return row;
    };
    state.layout.tacticsEditorPanel = RECT{};

    const bool tacticsEditorVisible =
        state.currentPage == GuiPage::Tactics &&
        state.tacticFormationCombo &&
        IsWindowVisible(state.tacticFormationCombo);

    if (tacticsEditorVisible) {
        const int availableWidth =
            std::max(s(220), rectWidth(shellCursor.remaining));

        const int editorColumns =
            availableWidth >= s(980)
                ? 4
                : (availableWidth >= s(560) ? 2 : 1);

        const int editorRows =
            (8 + editorColumns - 1) / editorColumns;

        const int editorRowHeight = s(58);
        const int editorHeight =
            s(38) + editorRows * editorRowHeight + s(10);

        RECT tacticsEditorDoc = takeSection(editorHeight, s(kPageSectionGap));

        state.layout.tacticsEditorPanel =
            viewportRect(
                state,
                tacticsEditorDoc,
                true);

        RECT editorInner =
            shrinkRect(
                tacticsEditorDoc,
                s(14),
                s(10));

        editorInner.top += s(26);

        const int columnGap = s(12);
        const int usableWidth =
            rectWidth(editorInner) -
            columnGap * (editorColumns - 1);

        const int columnWidth =
            std::max(
                s(120),
                usableWidth / editorColumns);

        const std::array<HWND, 8> labels = {{
            state.tacticFormationLabel,
            state.tacticMentalityLabel,
            state.tacticPressingLabel,
            state.tacticTempoLabel,
            state.tacticWidthLabel,
            state.tacticLineLabel,
            state.tacticMarkingLabel,
            state.tacticInstructionLabel
        }};

        const std::array<HWND, 8> editors = {{
            state.tacticFormationCombo,
            state.tacticMentalityCombo,
            state.tacticPressingCombo,
            state.tacticTempoCombo,
            state.tacticWidthCombo,
            state.tacticLineCombo,
            state.tacticMarkingCombo,
            state.tacticInstructionCombo
        }};

        for (size_t i = 0; i < editors.size(); ++i) {
            const int row =
                static_cast<int>(i) / editorColumns;

            const int column =
                static_cast<int>(i) % editorColumns;

            const int x =
                editorInner.left +
                column * (columnWidth + columnGap);

            const int y =
                editorInner.top +
                row * editorRowHeight;

            placeScrollableWindow(
                labels[i],
                x,
                y,
                columnWidth,
                s(18));

            const RECT fieldRect =
                makeRect(
                    x,
                    y + s(20),
                    columnWidth,
                    fieldHeight);

            const RECT comboRect =
                controlRectForCombo(
                    fieldRect,
                    comboHeight(editors[i], kComboPopupHeight));

            placeScrollableWindow(
                editors[i],
                comboRect.left,
                comboRect.top,
                rectWidth(comboRect),
                rectHeight(comboRect));
        }
    }

    if (!scrolling) showActionButtonsForPage(state);
    std::vector<ActionButtonRef> visibleButtons;

    if (state.currentPage == GuiPage::Tactics) {
        visibleButtons = {
            {state.instructionButton, 112},
            {state.trainingUpgradeButton, 96}
        };
    } else if (!scrolling) {
        visibleButtons = {
            {state.scoutActionButton, header.compact ? 78 : 92}, {state.shortlistButton, 92}, {state.followShortlistButton, 98},
            {state.buyButton, 92}, {state.preContractButton, 102},
            {state.loanButton, state.currentPage == GuiPage::Squad ? 80 : 96}, {state.renewButton, 92},
            {state.sellButton, header.compact ? 78 : 92},
            {state.individualTrainingButton, 106},
            {state.planButton, state.currentPage == GuiPage::Calendar ? 150 : 92},
            {state.instructionButton, state.currentPage == GuiPage::Squad ? 88 : 112},
            {state.youthUpgradeButton, 94}, {state.trainingUpgradeButton, 96},
            {state.scoutingUpgradeButton, 94}, {state.stadiumUpgradeButton, 96}
        };
    }

    std::vector<std::vector<ActionButtonRef> > actionRows;
    std::vector<ActionButtonRef> currentActionRow;
    const int actionAvailableWidth = std::max(s(140), rectWidth(shellCursor.remaining));
    const int actionGap = s(header.compact ? 6 : 10);
    const int actionRowGap = s(kActionRowGap);
    const int actionButtonHeight = s(kActionButtonHeight);
    int currentActionWidth = 0;
    for (const auto& action : visibleButtons) {
        if (!action.hwnd || !IsWindowVisible(action.hwnd)) continue;
        const int width = s(action.width);
        const int nextWidth = currentActionRow.empty() ? width : currentActionWidth + actionGap + width;
        if (!currentActionRow.empty() && nextWidth > actionAvailableWidth) {
            actionRows.push_back(currentActionRow);
            currentActionRow.clear();
            currentActionWidth = 0;
        }
        currentActionRow.push_back({action.hwnd, width});
        currentActionWidth = currentActionRow.size() == 1 ? width : currentActionWidth + actionGap + width;
    }
    if (!currentActionRow.empty()) actionRows.push_back(currentActionRow);

    if (!actionRows.empty()) {
        const int actionStripHeight = static_cast<int>(actionRows.size()) * actionButtonHeight +
                                      std::max(0, static_cast<int>(actionRows.size()) - 1) * actionRowGap;
        state.layout.actionStrip = takeSection(actionStripHeight, sectionGap);
        int rowTop = state.layout.actionStrip.top;
        for (const auto& row : actionRows) {
            int x = state.layout.actionStrip.left;
            for (const auto& action : row) {
                if (state.currentPage == GuiPage::Tactics) {
                    placeScrollableWindow(
                        action.hwnd,
                        x,
                        rowTop,
                        action.width,
                        actionButtonHeight);
                } else {
                    placeFixedWindow(
                        action.hwnd,
                        x,
                        rowTop,
                        action.width,
                        actionButtonHeight);
                }
                x += action.width + actionGap;
            }
            rowTop += actionButtonHeight + actionRowGap;
        }
    }

    if (!scrolling) {
        state.layout.scrollViewport = shellCursor.remaining;
        // Los paneles usan todo el ancho de la carcasa y su propio margen interior.
        state.layout.scrollViewport.left = state.layout.contentShell.left + s(1);
        state.layout.scrollViewport.right = state.layout.contentShell.right - s(1);
    }

    if (state.currentPage == GuiPage::Tactics) {
        state.layout.scrollViewport.top = tacticsScrollTop;
    }

    state.layout.mainArea = state.layout.scrollViewport;
    scrollViewportTop = state.layout.scrollViewport.top;
    scrollViewportBottom = state.layout.scrollViewport.bottom;
    scrollClipViewport = state.layout.scrollViewport;

    const bool contextualInsightStrip = pageUsesInsightStrip(state) && state.currentPage != GuiPage::Dashboard;
    const int dashboardSpotlightReserve = dashboardLayout
        ? s((client.right - client.left) < s(1380) ? kDashboardSpotlightCompactReserve : kDashboardSpotlightWideReserve)
        : 0;
    const int insightColumns = contextInsightColumns(state, availableMainWidth);
    const int insightRows = (3 + insightColumns - 1) / insightColumns;
    const int contextualInsightReserve = contextualInsightStrip
        ? s(header.compact ? kInsightStripCompactReserve : kInsightStripWideReserve) * insightRows +
              s(14) * (insightRows - 1)
        : 0;
    int panelsTop =
        state.currentPage == GuiPage::Tactics
            ? std::max(
                  scrollViewportTop,
                  static_cast<int>(shellCursor.remaining.top))
            : scrollViewportTop;
    const int insightReserve = dashboardSpotlightReserve + contextualInsightReserve;
    if (insightReserve > 0) {
        RECT spotlightDoc{contentLeft,
                          panelsTop,
                          contentLeft + availableMainWidth,
                          panelsTop + insightReserve};
        state.layout.spotlightBand = viewportRect(state, spotlightDoc, true);
        panelsTop = spotlightDoc.bottom + s(kPanelGap);
    }
    const int footerHeight = std::max(s(pageLayout.footerMinHeight), s(150));
    const int playerButtonHeight = s(28);
    const int playerNavHeight = showTransferPages ? playerButtonHeight + s(kPanelHeaderGap) : 0;
    const int pinLabelHeight = pinned ? s(23) : 0;
    const int comparisonHeight = showTransferPages || pinned
        ? pinLabelHeight + playerButtonHeight + s(kPanelHeaderGap) : 0;
    auto placeScrollablePanel = [&](PanelBounds& snapshotPanel, HWND label, HWND body, const RECT& docOuter) {
        const bool labelVisible = scrolling ? rectHasArea(snapshotPanel.title)
                                            : label && IsWindowVisible(label);
        const int titleHeight = labelVisible ? s(kPanelTitleHeight) : 0;
        const int titleGap = labelVisible ? s(kPanelHeaderGap) : 0;
        PanelBounds docPanel = buildPanelBounds(docOuter, titleHeight, s(kPanelContentPadding), titleGap);
        if (showSheet && body == state.detailEdit && state.currentPage != GuiPage::Youth) {
            const int width = s(60);
            placeScrollableWindow(state.playerSheetButton, docPanel.title.right - width, docPanel.title.top,
                                  width, titleHeight);
            docPanel.title.right -= width + s(5);
        }
        if (showTransferPages && body == state.detailEdit) {
            const int gap = s(6);
            const int width = (rectWidth(docPanel.body) - gap) / 2;
            placeScrollableWindow(state.transferPrevPlayer, docPanel.body.left, docPanel.body.top,
                                  width, playerButtonHeight);
            placeScrollableWindow(state.transferNextPlayer, docPanel.body.right - width, docPanel.body.top,
                                  width, playerButtonHeight);
            docPanel.body.top += playerNavHeight;
        }
        if (comparisonHeight && body == state.detailEdit) {
            const auto& r = docPanel.body;
            const int width = rectWidth(r);
            const int removeWidth = s(76);
            if (pinned) {
                placeScrollableWindow(state.transferPinLabel, r.left, r.top, width, pinLabelHeight);
                placeScrollableWindow(state.transferCompareButton, r.left, r.top + pinLabelHeight,
                                      width - removeWidth - s(6), playerButtonHeight);
            }
            placeScrollableWindow(state.transferPinButton, pinned ? r.right - removeWidth : r.left,
                                  r.top + pinLabelHeight, pinned ? removeWidth : width, playerButtonHeight);
            docPanel.body.top += comparisonHeight;
        }
        snapshotPanel = projectPanelBounds(state, docPanel, true);
        if (label) {
            placeScrollableWindow(label,
                                  docPanel.title.left,
                                  docPanel.title.top,
                                  rectWidth(docPanel.title),
                                  rectHeight(docPanel.title));
        }
        if (body) {
            placeScrollableWindow(body,
                                  docPanel.body.left,
                                  docPanel.body.top,
                                  rectWidth(docPanel.body),
                                  rectHeight(docPanel.body));
        }
        recordBottom(docOuter.top, rectHeight(docOuter));
        return docPanel;
    };

    if (state.currentPage == GuiPage::Youth) {
        const int gap = s(12);
        const bool stack = availableMainWidth < s(810);
        const int right = contentLeft + availableMainWidth;
        const int cardWidth = stack ? availableMainWidth : s(306);
        const int listRight = stack ? right : right - cardWidth - gap;
        const int listTop = panelsTop + s(68);
        const int visibleHeight = scrollViewportBottom - panelsTop;
        const int firstHeight = stack ? s(246) : clampValue(visibleHeight - gap, s(330), s(466));
        const int listBottom = panelsTop + firstHeight;
        const int cardTop = stack ? listBottom + gap : panelsTop;
        const int cardBottom = stack ? cardTop + s(330) : listBottom;
        const RECT metrics{contentLeft, panelsTop, listRight, listTop - s(10)};
        const RECT card{right - cardWidth, cardTop, right, cardBottom};
        state.layout.summaryPanel.outer = viewportRect(state, metrics, true);
        state.layout.primaryPanel.outer = viewportRect(state, card, true);
        if (showSheet) placeScrollableWindow(state.playerSheetButton, right - s(72), cardTop + s(12), s(60), s(25));
        placeScrollablePanel(state.layout.secondaryPanel, state.squadLabel, state.squadList,
                             {contentLeft, listTop, listRight, listBottom});

        const int comparisonTop = cardBottom + gap;
        const int comparisonBottom = comparisonTop + s(265);
        const int reportTop = stack ? comparisonBottom + gap : comparisonTop;
        const int reportBottom = reportTop + s(265);
        placeScrollablePanel(state.layout.footerPanel, state.transferLabel, state.transferList,
                             {contentLeft, comparisonTop, listRight, comparisonBottom});
        placeScrollablePanel(state.layout.detailPanel, state.detailLabel, state.detailEdit,
                             {right - cardWidth, reportTop, right, reportBottom});
        placeScrollablePanel(state.layout.newsPanel, state.newsLabel, state.newsList,
                             {contentLeft, reportBottom + gap, right, reportBottom + gap + s(165)});
        if (!scrolling) applyEditInteriorPadding(state, state.detailEdit, 10, 8);
        syncScrollState();
        return;
    }

    if (dashboardEmptyState) {
        const int consumedBySetupStrip = std::max(0, panelsTop - scrollViewportTop);
        const int visibleSetupHeight = rectHeight(state.layout.scrollViewport) - consumedBySetupStrip - s(18);
        const int summaryHeight = std::max(s(380), visibleSetupHeight);
        const int summaryWidth = stackedMainColumns ? availableMainWidth : contentWidth;
        const int rightColumnWidth = stackedMainColumns ? availableMainWidth : infoWidth;
        const int rightColumnX = stackedMainColumns ? contentLeft : infoLeft;
        const int rightColumnTop = stackedMainColumns ? panelsTop + summaryHeight + s(kPanelGap) : panelsTop;
        const int sideHeight = std::max(s(170), (summaryHeight - s(34)) / 2);
        RECT summaryDoc{contentLeft, panelsTop, contentLeft + summaryWidth, panelsTop + summaryHeight};
        PanelBounds summaryDocPanel = placeScrollablePanel(state.layout.summaryPanel, state.summaryLabel, nullptr, summaryDoc);
        RECT summaryEditDoc = summaryDocPanel.body;
        placeScrollableWindow(state.summaryEdit,
                              summaryEditDoc.left,
                              summaryEditDoc.top,
                              rectWidth(summaryEditDoc),
                              rectHeight(summaryEditDoc));

        RECT detailDoc{rightColumnX, rightColumnTop, rightColumnX + rightColumnWidth, rightColumnTop + sideHeight};
        PanelBounds detailDocPanel = placeScrollablePanel(state.layout.detailPanel, state.detailLabel, state.detailEdit, detailDoc);
        const int newsTop = detailDoc.bottom + s(kPanelGap);
        RECT newsDoc{rightColumnX,
                     newsTop,
                     rightColumnX + rightColumnWidth,
                     newsTop + std::max(s(188), summaryHeight - sideHeight - s(28))};
        PanelBounds newsDocPanel = placeScrollablePanel(state.layout.newsPanel, state.newsLabel, state.newsList, newsDoc);
        (void)detailDocPanel;
        (void)newsDocPanel;

        state.layout.centerColumn = projectPanelBounds(state, buildPanelBounds(summaryDoc, 0, 0, 0), true).outer;
        RECT rightColumnDoc{rightColumnX,
                            rightColumnTop,
                            rightColumnX + rightColumnWidth,
                            newsDoc.bottom};
        state.layout.rightColumn = viewportRect(state, rightColumnDoc, true);

        if (!scrolling) {
            applyEditInteriorPadding(state, state.summaryEdit, 10, 8);
            applyEditInteriorPadding(state, state.detailEdit, 10, 8);
            }
        syncScrollState();
        return;
    }

    // FOOTBALLITO_SQUAD_MORE_ROWS_256
    // Compactar solamente los paneles superiores de Plantilla.
    // No modificar la distribucion de Tacticas ni otras pantallas.
    // FOOTBALLITO_SQUAD_PANEL_READABILITY_258
    // Recuperar espacio para mostrar todas las lineas del balance.
    // Mantener la tabla de jugadores ampliada del paso 256.
    const int squadTopPanelHeight =
        state.currentPage == GuiPage::Squad
            ? std::min(topPanelHeight, s(185))
            : topPanelHeight;

    const bool stackTopPanels = stackedMainColumns || contentWidth < s(pageLayout.summaryMinWidth + 280 + kPanelGap);
    // FOOTBALLITO_CALENDAR_TALL_MATCH_LIST_289
    // Mas espacio vertical solo para los proximos partidos.
    // La tabla de otras pantallas conserva sus dimensiones.
    const int calendarListExtraHeight =
        state.currentPage == GuiPage::Calendar ? s(108) : 0;

    // FOOTBALLITO_LEAGUE_TALL_STANDINGS_298
    // Ampliar solamente la clasificacion de Liga.
    // No modificar las alturas de las demas pantallas.
    const int leagueTableExtraHeight =
        state.currentPage == GuiPage::League ? s(210) : 0;

    // FOOTBALLITO_TRANSFERS_TALL_MARKET_302O
    // Ampliar exclusivamente la tabla del mercado.
    const int transferTableExtraHeight =
        state.currentPage == GuiPage::Transfers ? s(170) : 0;

    RECT summaryDoc{};
    RECT primaryDoc{};
    if (tactics) {
        primaryDoc = pitchDoc;
        summaryDoc = RECT{contentLeft, panelsTop, contentLeft + contentWidth, panelsTop + topPanelHeight};
        if (!stackedMainColumns) summaryDoc.bottom += s(pageLayout.nonDashboardDetailExtra);
    } else if (stackTopPanels) {
        summaryDoc = RECT{contentLeft, panelsTop, contentLeft + contentWidth, panelsTop + squadTopPanelHeight};
        primaryDoc = RECT{contentLeft, summaryDoc.bottom + s(kPanelGap), contentLeft + contentWidth, summaryDoc.bottom + s(kPanelGap) + squadTopPanelHeight + calendarListExtraHeight + leagueTableExtraHeight + transferTableExtraHeight};
    } else {
        summaryDoc = RECT{contentLeft, panelsTop, contentLeft + summaryWidth, panelsTop + squadTopPanelHeight};
        primaryDoc = RECT{summaryDoc.right + s(kPanelGap), panelsTop, summaryDoc.right + s(kPanelGap) + tableWidth, panelsTop + squadTopPanelHeight + calendarListExtraHeight + leagueTableExtraHeight + transferTableExtraHeight};
    }

    PanelBounds summaryDocPanel = placeScrollablePanel(state.layout.summaryPanel, state.summaryLabel, state.summaryEdit, summaryDoc);
    PanelBounds primaryDocPanel = placeScrollablePanel(state.layout.primaryPanel, state.tableLabel, state.tableList, primaryDoc);
    (void)summaryDocPanel;
    (void)primaryDocPanel;

    if (tactics) {
        const auto board = tacticsBoardLayout(state);
        for (const auto& action : {std::make_pair(state.lineupPresetsButton, board.presets),
                                   std::make_pair(state.teamDutiesButton, board.duties),
                                   std::make_pair(state.pitchApplyButton, board.apply),
                                   std::make_pair(state.pitchDiscardButton, board.discard)}) {
            const RECT& r = action.second;
            if (!rectHasArea(r)) continue;
            placeInViewport(action.first, r.left, r.top, rectWidth(r), rectHeight(r));
        }
    }
    const int secondTop = std::max(primaryDoc.bottom, summaryDoc.bottom) + s(kPanelGap);

    const bool lineupEditorVisible =
        state.currentPage == GuiPage::Tactics &&
        state.career.myTeam &&
        state.squadList &&
        IsWindowVisible(state.squadList);

    if (!scrolling) {
        setControlVisibility(state, state.tacticLineupSlotLabel, lineupEditorVisible);
        setControlVisibility(state, state.tacticLineupSlotCombo, lineupEditorVisible);
    }

    std::vector<std::vector<ActionButtonRef> > lineupActionRows;
    int lineupActionStripHeight = 0;
    const int lineupSlotAreaHeight =
        lineupEditorVisible ? s(54) : 0;

    if (lineupEditorVisible) {
        const std::vector<ActionButtonRef> lineupActions = {
            {state.loanButton, 100},
            {state.renewButton, 110},
            {state.sellButton, 90},
            {state.planButton, 138},
            {state.buyButton, 158}
        };

        const int lineupAvailableWidth =
            std::max(
                s(140),
                availableMainWidth -
                    s(kPanelContentPadding) * 2);

        std::vector<ActionButtonRef> currentLineupRow;
        int currentLineupWidth = 0;

        for (const auto& action : lineupActions) {
            if (!action.hwnd ||
                !IsWindowVisible(action.hwnd)) {
                continue;
            }

            const int width = s(action.width);

            const int nextWidth =
                currentLineupRow.empty()
                    ? width
                    : currentLineupWidth +
                          actionGap +
                          width;

            if (!currentLineupRow.empty() &&
                nextWidth > lineupAvailableWidth) {

                lineupActionRows.push_back(
                    currentLineupRow);

                currentLineupRow.clear();
                currentLineupWidth = 0;
            }

            currentLineupRow.push_back(
                {action.hwnd, action.width});

            currentLineupWidth =
                currentLineupRow.size() == 1
                    ? width
                    : currentLineupWidth +
                          actionGap +
                          width;
        }

        if (!currentLineupRow.empty()) {
            lineupActionRows.push_back(
                currentLineupRow);
        }

        if (!lineupActionRows.empty()) {
            lineupActionStripHeight =
                static_cast<int>(
                    lineupActionRows.size()) *
                    actionButtonHeight +
                std::max(
                    0,
                    static_cast<int>(
                        lineupActionRows.size()) - 1) *
                    actionRowGap +
                s(10);
        }
    }

    // Aumentar la altura de la tabla sin alterar su posicion horizontal.
    // El Comparador se desplaza automaticamente mediante footerTop.
    const int squadTableExtraHeight =
        state.currentPage == GuiPage::Squad ? s(120) : 0;

    RECT secondaryDoc{
        contentLeft,
        secondTop,
        contentLeft + (tactics ? availableMainWidth : contentWidth),
        secondTop +
            midPanelHeight +
            squadTableExtraHeight +
            lineupSlotAreaHeight +
            lineupActionStripHeight
    };

    PanelBounds secondaryDocPanel{};

    if (lineupEditorVisible) {
        secondaryDocPanel =
            placeScrollablePanel(
                state.layout.secondaryPanel,
                state.squadLabel,
                nullptr,
                secondaryDoc);

        const RECT lineupBody =
            secondaryDocPanel.body;

        const int usedButtonHeight =
            lineupActionRows.empty()
                ? 0
                : static_cast<int>(
                      lineupActionRows.size()) *
                      actionButtonHeight +
                      std::max(
                          0,
                          static_cast<int>(
                              lineupActionRows.size()) - 1) *
                          actionRowGap;

        const int actionBottomGap =
            lineupActionRows.empty()
                ? 0
                : s(10);

        const int titleHeight =
            std::max(
                0,
                rectHeight(
                    secondaryDocPanel.title));

        const int titleGap =
            titleHeight > 0
                ? s(kPanelHeaderGap)
                : 0;

        const int stickyControlsHeight =
            lineupSlotAreaHeight +
            usedButtonHeight +
            actionBottomGap;

        const int stickyBlockHeight =
            titleHeight +
            titleGap +
            stickyControlsHeight;

        const int naturalBlockTop =
            titleHeight > 0
                ? static_cast<int>(
                      secondaryDocPanel.title.top) -
                      state.pageScrollY
                : static_cast<int>(
                      lineupBody.top) -
                      state.pageScrollY;

        const int panelScreenBottom =
            static_cast<int>(
                lineupBody.bottom) -
            state.pageScrollY;

        const int minimumTableHeight =
            s(96);

        int stickyBlockTop =
            std::max(
                naturalBlockTop,
                static_cast<int>(
                    scrollClipViewport.top) +
                    s(4));

        const int latestStickyTop =
            panelScreenBottom -
            stickyBlockHeight -
            minimumTableHeight;

        stickyBlockTop =
            std::min(
                stickyBlockTop,
                latestStickyTop);

        int controlsTop =
            stickyBlockTop;

        if (titleHeight > 0) {
            placeInViewport(
                state.squadLabel,
                secondaryDocPanel.title.left,
                controlsTop,
                rectWidth(
                    secondaryDocPanel.title),
                titleHeight);

            controlsTop +=
                titleHeight +
                titleGap;
        }

        placeInViewport(
            state.tacticLineupSlotLabel,
            lineupBody.left,
            controlsTop,
            s(100),
            s(18));

        placeInViewport(
            state.tacticLineupSlotCombo,
            lineupBody.left,
            controlsTop + s(20),
            std::min(
                s(250),
                rectWidth(lineupBody)),
            comboHeight(state.tacticLineupSlotCombo, 240));

        int lineupRowTop =
            controlsTop +
            lineupSlotAreaHeight;

        for (const auto& row :
             lineupActionRows) {

            int x =
                lineupBody.left;

            for (const auto& action :
                 row) {

                placeInViewport(
                    action.hwnd,
                    x,
                    lineupRowTop,
                    s(action.width),
                    actionButtonHeight);

                x +=
                    s(action.width) +
                    actionGap;
            }

            lineupRowTop +=
                actionButtonHeight +
                actionRowGap;
        }

        const int naturalListTop =
            static_cast<int>(
                lineupBody.top) -
            state.pageScrollY +
            lineupSlotAreaHeight +
            usedButtonHeight +
            actionBottomGap;

        const int stickyListTop =
            controlsTop +
            lineupSlotAreaHeight +
            usedButtonHeight +
            actionBottomGap;

        const int listScreenTop =
            std::max(
                naturalListTop,
                stickyListTop);

        const int listScreenBottom =
            std::min(
                panelScreenBottom,
                static_cast<int>(
                    scrollClipViewport.bottom));

        const int listScreenHeight =
            std::max(
                0,
                listScreenBottom -
                listScreenTop);

        if (listScreenHeight > 0) {
            const bool entering = ListView_GetCountPerPage(state.squadList) < 2 ||
                                  childRectOnParent(state.squadList, state.window).right <= 0;
            placeInViewport(
                state.squadList,
                lineupBody.left,
                listScreenTop,
                rectWidth(lineupBody),
                listScreenHeight);
            if (entering && ListView_GetCountPerPage(state.squadList) >= 2) {
                const int row = selectedListViewRow(state.squadList);
                if (row >= 0) ListView_EnsureVisible(state.squadList, row, FALSE);
            }
        } else {
            placeInViewport(state.squadList, -10000, -10000, rectWidth(lineupBody),
                            std::max(1, panelScreenBottom - naturalListTop));
        }
    } else {
        secondaryDocPanel =
            placeScrollablePanel(
                state.layout.secondaryPanel,
                state.squadLabel,
                state.squadList,
                secondaryDoc);
    }

    (void)secondaryDocPanel;

    const int footerTop = secondaryDoc.bottom + s(kPanelGap);
    RECT footerDoc{contentLeft, footerTop, contentLeft + contentWidth, footerTop + footerHeight};
    PanelBounds footerDocPanel = placeScrollablePanel(state.layout.footerPanel, state.transferLabel, state.transferList, footerDoc);
    (void)footerDocPanel;

    const int rightColumnX = stackedMainColumns ? contentLeft : infoLeft;
    const int rightColumnWidth = stackedMainColumns ? availableMainWidth : infoWidth;
    const int rightStartTop = stackedMainColumns ? footerDoc.bottom + s(kPanelGap) : (dashboardLayout ? secondTop : panelsTop);
    // Q14H.306FF: altura adicional solo para Objetivo observado.
    const int transferDetailExtraHeight =
        state.currentPage == GuiPage::Transfers ? s(112) + playerNavHeight + comparisonHeight : 0;
    RECT detailDoc{rightColumnX,
                   rightStartTop,
                   rightColumnX + rightColumnWidth,
                   rightStartTop + (dashboardLayout ? s(pageLayout.dashboardDetailHeight)
                                                    : topPanelHeight + s(pageLayout.nonDashboardDetailExtra) + transferDetailExtraHeight)};
    PanelBounds detailDocPanel = placeScrollablePanel(state.layout.detailPanel, state.detailLabel, state.detailEdit, detailDoc);
    (void)detailDocPanel;
    const int newsHeight = std::max(s(210),
                                    dashboardLayout ? midPanelHeight : topPanelHeight);
    const int newsTop = tactics && !stackedMainColumns ? footerTop : detailDoc.bottom + s(kPanelGap);
    RECT newsDoc{rightColumnX, newsTop, rightColumnX + rightColumnWidth, newsTop + newsHeight};
    PanelBounds newsDocPanel = placeScrollablePanel(state.layout.newsPanel, state.newsLabel, state.newsList, newsDoc);
    (void)newsDocPanel;

    state.layout.centerColumn = viewportRect(state,
                                             RECT{contentLeft, panelsTop, contentLeft + contentWidth, footerDoc.bottom},
                                             true);
    state.layout.rightColumn = viewportRect(state,
                                            RECT{rightColumnX, rightStartTop, rightColumnX + rightColumnWidth, newsDoc.bottom},
                                            true);
    const int contextCardBottomLimit = rightStartTop - s(kPanelGap);
    const int contextCardHeight = std::min(s(kContextCardHeight),
                                           std::max(0, contextCardBottomLimit - panelsTop));
    if (currentContextTeam(state) && !stackedMainColumns && contextCardHeight >= s(96)) {
        RECT contextDoc{rightColumnX,
                        panelsTop,
                        rightColumnX + rightColumnWidth,
                        panelsTop + contextCardHeight};
        state.layout.contextCard = viewportRect(state, contextDoc, true);
    }

    if (!scrolling) {
        applyEditInteriorPadding(state, state.summaryEdit, 10, 8);
        applyEditInteriorPadding(state, state.detailEdit, 10, 8);
    }
    syncScrollState();
}

void initializeInterface(AppState& state) {
    rebuildFonts(state);
    state.backgroundBrush = CreateSolidBrush(kThemeBg);
    state.panelBrush = CreateSolidBrush(kThemePanel);
    state.headerBrush = CreateSolidBrush(kThemeHeader);
    state.topBarBrush = CreateSolidBrush(kThemeTopBarPanel);
    state.shellBrush = CreateSolidBrush(kThemeShell);
    state.inputBrush = CreateSolidBrush(kThemeInput);

    const DWORD buttonStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW;

    state.divisionLabel = createControl(state, 0, L"STATIC", L"Division", WS_CHILD | WS_VISIBLE, 18, 18, 82, 20, state.window, 0);
    state.teamLabel = createControl(state, 0, L"STATIC", L"Club", WS_CHILD | WS_VISIBLE, 354, 18, 72, 20, state.window, 0);
    state.managerLabel = createControl(state, 0, L"STATIC", L"Manager", WS_CHILD | WS_VISIBLE, 702, 18, 82, 20, state.window, 0);
    state.managerHelpLabel = createControl(state,
                                           0,
                                           L"STATIC",
                                           L"Completa el nombre del manager.",
                                           WS_CHILD | WS_VISIBLE | SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS,
                                           676,
                                           44,
                                           220,
                                           18,
                                           state.window,
                                           0);
    state.filterLabel = createControl(state, 0, L"STATIC", L"Filtro", WS_CHILD | WS_VISIBLE, 0, 0, 50, 20, state.window, 0);

    state.divisionCombo = createControl(state, 0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 92, 14, 184, 300, state.window, IDC_DIVISION_COMBO);
    state.teamCombo = createControl(state, 0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 360, 14, 224, 300, state.window, IDC_TEAM_COMBO);
    state.managerEdit = createControl(state, WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 676, 14, 188, 24, state.window, IDC_MANAGER_EDIT);
    state.filterCombo = createControl(state, 0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 0, 0, 180, 260, state.window, IDC_FILTER_COMBO);

    const DWORD tacticLabelStyle = WS_CHILD | SS_LEFTNOWORDWRAP;
    const DWORD tacticComboStyle = WS_CHILD | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL;

    state.tacticFormationLabel = createControl(state, 0, L"STATIC", L"Formacion", tacticLabelStyle, 0, 0, 100, 18, state.window, 0);
    state.tacticFormationCombo = createControl(state, 0, L"COMBOBOX", L"", tacticComboStyle, 0, 0, 160, 250, state.window, IDC_TACTIC_FORMATION_COMBO);

    state.tacticMentalityLabel = createControl(state, 0, L"STATIC", L"Mentalidad", tacticLabelStyle, 0, 0, 100, 18, state.window, 0);
    state.tacticMentalityCombo = createControl(state, 0, L"COMBOBOX", L"", tacticComboStyle, 0, 0, 160, 250, state.window, IDC_TACTIC_MENTALITY_COMBO);

    state.tacticPressingLabel = createControl(state, 0, L"STATIC", L"Presion", tacticLabelStyle, 0, 0, 100, 18, state.window, 0);
    state.tacticPressingCombo = createControl(state, 0, L"COMBOBOX", L"", tacticComboStyle, 0, 0, 160, 250, state.window, IDC_TACTIC_PRESSING_COMBO);

    state.tacticTempoLabel = createControl(state, 0, L"STATIC", L"Ritmo", tacticLabelStyle, 0, 0, 100, 18, state.window, 0);
    state.tacticTempoCombo = createControl(state, 0, L"COMBOBOX", L"", tacticComboStyle, 0, 0, 160, 250, state.window, IDC_TACTIC_TEMPO_COMBO);

    state.tacticWidthLabel = createControl(state, 0, L"STATIC", L"Anchura", tacticLabelStyle, 0, 0, 100, 18, state.window, 0);
    state.tacticWidthCombo = createControl(state, 0, L"COMBOBOX", L"", tacticComboStyle, 0, 0, 160, 250, state.window, IDC_TACTIC_WIDTH_COMBO);

    state.tacticLineLabel = createControl(state, 0, L"STATIC", L"Linea defensiva", tacticLabelStyle, 0, 0, 120, 18, state.window, 0);
    state.tacticLineCombo = createControl(state, 0, L"COMBOBOX", L"", tacticComboStyle, 0, 0, 160, 250, state.window, IDC_TACTIC_LINE_COMBO);

    state.tacticMarkingLabel = createControl(state, 0, L"STATIC", L"Marcaje", tacticLabelStyle, 0, 0, 100, 18, state.window, 0);
    state.tacticMarkingCombo = createControl(state, 0, L"COMBOBOX", L"", tacticComboStyle, 0, 0, 160, 250, state.window, IDC_TACTIC_MARKING_COMBO);

    state.tacticInstructionLabel = createControl(state, 0, L"STATIC", L"Instruccion", tacticLabelStyle, 0, 0, 100, 18, state.window, 0);
    state.tacticInstructionCombo = createControl(state, 0, L"COMBOBOX", L"", tacticComboStyle, 0, 0, 180, 300, state.window, IDC_TACTIC_INSTRUCTION_COMBO);

    state.tacticLineupSlotLabel = createControl(state, 0, L"STATIC", L"Destino", tacticLabelStyle, 0, 0, 100, 18, state.window, 0);
    state.tacticLineupSlotCombo = createControl(state, 0, L"COMBOBOX", L"", tacticComboStyle, 0, 0, 210, 280, state.window, IDC_TACTIC_LINEUP_SLOT_COMBO);
    const DWORD pagerStyle = WS_CHILD | WS_TABSTOP | BS_OWNERDRAW;
    state.teamDutiesButton = createControl(state, 0, L"BUTTON", L"Encargados", pagerStyle,
                                            0, 0, 112, 28, state.window, IDC_TEAM_DUTIES);
    state.lineupPresetsButton = createControl(state, 0, L"BUTTON", L"Alineaciones", pagerStyle,
                                              0, 0, 116, 28, state.window, IDC_LINEUP_PRESETS);
    state.pitchApplyButton = createControl(state, 0, L"BUTTON", L"Aplicar convocatoria", pagerStyle,
                                            0, 0, 164, 28, state.window, IDC_PITCH_APPLY);
    state.pitchDiscardButton = createControl(state, 0, L"BUTTON", L"Descartar", pagerStyle,
                                              0, 0, 92, 28, state.window, IDC_PITCH_DISCARD);
    state.playerSheetButton = createControl(state, 0, L"BUTTON", L"Ficha", pagerStyle | WS_CLIPSIBLINGS,
                                            0, 0, 60, 24, state.window, IDC_PLAYER_SHEET);
    state.transferFiltersButton = createControl(state, 0, L"BUTTON", L"Filtros +", pagerStyle,
                                                 0, 0, 78, 26, state.window, IDC_TRANSFER_FILTERS);
    state.transferPinButton = createControl(state, 0, L"BUTTON", L"Fijar para comparar", pagerStyle | WS_CLIPSIBLINGS,
                                            0, 0, 186, 28, state.window, IDC_TRANSFER_PIN);
    state.transferCompareButton = createControl(state, 0, L"BUTTON", L"Comparar", pagerStyle | WS_CLIPSIBLINGS,
                                                0, 0, 110, 28, state.window, IDC_TRANSFER_COMPARE);
    state.transferPinLabel = createControl(state, 0, L"STATIC", L"", WS_CHILD | WS_CLIPSIBLINGS | SS_ENDELLIPSIS | SS_NOPREFIX,
                                           0, 0, 186, 23, state.window, 0);
    state.transferSearchToggle = createControl(state, 0, L"BUTTON", L"Buscar", pagerStyle,
                                                0, 0, 82, 28, state.window, IDC_TRANSFER_SEARCH_TOGGLE);
    state.transferSearchClear = createControl(state, 0, L"BUTTON", L"\u00d7", pagerStyle,
                                               0, 0, 30, 26, state.window, IDC_TRANSFER_SEARCH_CLEAR);
    state.transferPrevPage = createControl(state, 0, L"BUTTON", L"\u25C0", pagerStyle,
                                            0, 0, 34, 28, state.window, IDC_TRANSFER_PREV_PAGE);
    state.transferPageCombo = createControl(state, 0, L"COMBOBOX", L"",
                                             WS_CHILD | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                                             0, 0, 108, 260, state.window, IDC_TRANSFER_PAGE_COMBO);
    state.transferNextPage = createControl(state, 0, L"BUTTON", L"\u25B6", pagerStyle,
                                            0, 0, 34, 28, state.window, IDC_TRANSFER_NEXT_PAGE);
    state.transferPrevPlayer = createControl(state, 0, L"BUTTON", L"\u2039 Anterior", pagerStyle | WS_CLIPSIBLINGS,
                                              0, 0, 108, 28, state.window, IDC_TRANSFER_PREV_PLAYER);
    state.transferNextPlayer = createControl(state, 0, L"BUTTON", L"Siguiente \u203A", pagerStyle | WS_CLIPSIBLINGS,
                                              0, 0, 108, 28, state.window, IDC_TRANSFER_NEXT_PLAYER);
    state.globalSearchEdit = createControl(state, WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 260, 28, state.window, IDC_GLOBAL_SEARCH_EDIT);
    SendMessageW(state.globalSearchEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Jugador o club"));
    SendMessageW(state.globalSearchEdit, EM_LIMITTEXT, 80, 0);
    SendMessageW(state.managerEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Ingresa nombre del manager"));
    SendMessageW(state.managerEdit, EM_LIMITTEXT, 48, 0);

    state.newCareerButton = createControl(state, 0, L"BUTTON", L"Nueva carrera", buttonStyle, 0, 0, 100, 28, state.window, IDC_NEW_CAREER_BUTTON);
    state.loadButton = createControl(state, 0, L"BUTTON", L"Cargar", buttonStyle, 0, 0, 86, 28, state.window, IDC_LOAD_BUTTON);
    state.saveButton = createControl(state, 0, L"BUTTON", L"Guardar", buttonStyle, 0, 0, 86, 28, state.window, IDC_SAVE_BUTTON);
    state.simulateButton = createControl(state, 0, L"BUTTON", L"Simular", buttonStyle, 0, 0, 126, 28, state.window, IDC_SIMULATE_BUTTON);
    state.validateButton = createControl(state, 0, L"BUTTON", L"Auditar", buttonStyle, 0, 0, 92, 28, state.window, IDC_VALIDATE_BUTTON);
    state.displayModeButton = createControl(state, 0, L"BUTTON", L"Pantalla F11", buttonStyle, 0, 0, 154, 28, state.window, IDC_DISPLAY_MODE_BUTTON);
    state.frontMenuButton = createControl(state, 0, L"BUTTON", L"Menu principal", buttonStyle, 0, 0, 138, 28, state.window, IDC_FRONT_MENU_BUTTON);
    state.menuContinueButton = createControl(state, 0, L"BUTTON", L"Continuar", buttonStyle, 0, 0, 180, 36, state.window, IDC_MENU_CONTINUE_BUTTON);
    state.menuPlayButton = createControl(state, 0, L"BUTTON", L"Jugar", buttonStyle, 0, 0, 180, 36, state.window, IDC_MENU_PLAY_BUTTON);
    state.menuSettingsButton = createControl(state, 0, L"BUTTON", L"Configuraciones", buttonStyle, 0, 0, 180, 36, state.window, IDC_MENU_SETTINGS_BUTTON);
    state.menuLoadButton = createControl(state, 0, L"BUTTON", L"Cargar guardado", buttonStyle, 0, 0, 180, 36, state.window, IDC_MENU_LOAD_BUTTON);
    state.menuDeleteSaveButton = createControl(state, 0, L"BUTTON", L"Borrar guardado", buttonStyle, 0, 0, 180, 36, state.window, IDC_MENU_DELETE_SAVE_BUTTON);
    state.menuCreditsButton = createControl(state, 0, L"BUTTON", L"Creditos", buttonStyle, 0, 0, 180, 36, state.window, IDC_MENU_CREDITS_BUTTON);
    state.menuExitButton = createControl(state, 0, L"BUTTON", L"Salir", buttonStyle, 0, 0, 180, 36, state.window, IDC_MENU_EXIT_BUTTON);
    state.menuBackButton = createControl(state, 0, L"BUTTON", L"Volver", buttonStyle, 0, 0, 140, 34, state.window, IDC_MENU_BACK_BUTTON);
    state.menuVolumeButton = createControl(state, 0, L"BUTTON", L"Volumen: 70%", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_VOLUME_BUTTON);
    state.menuDifficultyButton = createControl(state, 0, L"BUTTON", L"Dificultad: Normal", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_DIFFICULTY_BUTTON);
    state.menuSpeedButton = createControl(state, 0, L"BUTTON", L"Velocidad: Normal", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_SPEED_BUTTON);
    state.menuSimulationButton = createControl(state, 0, L"BUTTON", L"Simulacion: Detallado", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_SIMULATION_BUTTON);
    state.menuLanguageButton = createControl(state, 0, L"BUTTON", L"Idioma: Espanol", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_LANGUAGE_BUTTON);
    state.menuTextSpeedButton = createControl(state, 0, L"BUTTON", L"Texto: Normal", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_TEXT_SPEED_BUTTON);
    state.menuVisualButton = createControl(state, 0, L"BUTTON", L"Visual: Editorial", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_VISUAL_BUTTON);
    state.menuMusicModeButton = createControl(state, 0, L"BUTTON", L"Musica: Solo portada", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_MUSICMODE_BUTTON);
    state.menuAudioFadeButton = createControl(state, 0, L"BUTTON", L"Audio: Fade activo", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_AUDIOFADE_BUTTON);
    state.menuApplySettingsButton = createControl(state, 0, L"BUTTON", L"Aplicar ajustes", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_APPLY_SETTINGS_BUTTON);
    state.menuResetSettingsButton = createControl(state, 0, L"BUTTON", L"Restaurar", buttonStyle, 0, 0, 280, 34, state.window, IDC_MENU_RESET_SETTINGS_BUTTON);
    state.emptyNewButton = createControl(state, 0, L"BUTTON", L"Crear carrera", buttonStyle, 0, 0, 140, 30, state.window, IDC_EMPTY_NEW_BUTTON);
    state.emptyLoadButton = createControl(state, 0, L"BUTTON", L"Abrir guardado", buttonStyle, 0, 0, 140, 30, state.window, IDC_EMPTY_LOAD_BUTTON);
    state.emptyValidateButton = createControl(state, 0, L"BUTTON", L"Validar datos", buttonStyle, 0, 0, 140, 30, state.window, IDC_EMPTY_VALIDATE_BUTTON);
    setControlVisibility(state, state.emptyNewButton, false);
    setControlVisibility(state, state.emptyLoadButton, false);
    setControlVisibility(state, state.emptyValidateButton, false);
    ShowWindow(state.menuContinueButton, SW_HIDE);
    ShowWindow(state.menuBackButton, SW_HIDE);
    ShowWindow(state.menuLoadButton, SW_HIDE);
    ShowWindow(state.menuDeleteSaveButton, SW_HIDE);
    ShowWindow(state.menuCreditsButton, SW_HIDE);
    ShowWindow(state.menuExitButton, SW_HIDE);
    ShowWindow(state.menuVolumeButton, SW_HIDE);
    ShowWindow(state.menuDifficultyButton, SW_HIDE);
    ShowWindow(state.menuSpeedButton, SW_HIDE);
    ShowWindow(state.menuSimulationButton, SW_HIDE);
    ShowWindow(state.menuLanguageButton, SW_HIDE);
    ShowWindow(state.menuTextSpeedButton, SW_HIDE);
    ShowWindow(state.menuVisualButton, SW_HIDE);
    ShowWindow(state.menuMusicModeButton, SW_HIDE);
    ShowWindow(state.menuAudioFadeButton, SW_HIDE);
    ShowWindow(state.menuApplySettingsButton, SW_HIDE);
    ShowWindow(state.menuResetSettingsButton, SW_HIDE);

    state.dashboardButton = createControl(state, 0, L"BUTTON", L"Inicio", buttonStyle, 0, 0, 132, 34, state.window, IDC_PAGE_DASHBOARD_BUTTON);
    state.squadButton = createControl(state, 0, L"BUTTON", L"Plantilla", buttonStyle, 0, 0, 132, 34, state.window, IDC_PAGE_SQUAD_BUTTON);
    state.tacticsButton = createControl(state, 0, L"BUTTON", L"Tacticas", buttonStyle, 0, 0, 132, 34, state.window, IDC_PAGE_TACTICS_BUTTON);
    state.calendarButton = createControl(state, 0, L"BUTTON", L"Calendario", buttonStyle, 0, 0, 132, 34, state.window, IDC_PAGE_CALENDAR_BUTTON);
    state.leagueButton = createControl(state, 0, L"BUTTON", L"Liga", buttonStyle, 0, 0, 132, 34, state.window, IDC_PAGE_LEAGUE_BUTTON);
    state.transfersButton = createControl(state, 0, L"BUTTON", L"Fichajes", buttonStyle, 0, 0, 132, 34, state.window, IDC_PAGE_TRANSFERS_BUTTON);
    state.financesButton = createControl(state, 0, L"BUTTON", L"Finanzas", buttonStyle, 0, 0, 132, 34, state.window, IDC_PAGE_FINANCES_BUTTON);
    state.youthButton = createControl(state, 0, L"BUTTON", L"Cantera", buttonStyle, 0, 0, 132, 34, state.window, IDC_PAGE_YOUTH_BUTTON);
    state.boardButton = createControl(state, 0, L"BUTTON", L"Directiva", buttonStyle, 0, 0, 132, 34, state.window, IDC_PAGE_BOARD_BUTTON);
    state.newsButton = createControl(state, 0, L"BUTTON", L"Noticias", buttonStyle, 0, 0, 132, 34, state.window, IDC_PAGE_NEWS_BUTTON);

    state.scoutActionButton = createControl(state, 0, L"BUTTON", L"Otear", buttonStyle, 0, 0, 92, 26, state.window, IDC_SCOUT_BUTTON);
    state.shortlistButton = createControl(state, 0, L"BUTTON", L"Shortlist", buttonStyle, 0, 0, 92, 26, state.window, IDC_SHORTLIST_BUTTON);
    state.followShortlistButton = createControl(state, 0, L"BUTTON", L"Actualizar", buttonStyle, 0, 0, 98, 26, state.window, IDC_FOLLOW_SHORTLIST_BUTTON);
    state.buyButton = createControl(state, 0, L"BUTTON", L"Comprar", buttonStyle, 0, 0, 92, 26, state.window, IDC_BUY_BUTTON);
    state.preContractButton = createControl(state, 0, L"BUTTON", L"Precontrato", buttonStyle, 0, 0, 102, 26, state.window, IDC_PRECONTRACT_BUTTON);
    state.loanButton = createControl(state, 0, L"BUTTON", L"Cesion", buttonStyle, 0, 0, 96, 26, state.window, IDC_LOAN_BUTTON);
    state.renewButton = createControl(state, 0, L"BUTTON", L"Renovar", buttonStyle, 0, 0, 92, 26, state.window, IDC_RENEW_BUTTON);
    state.sellButton = createControl(state, 0, L"BUTTON", L"Vender", buttonStyle, 0, 0, 92, 26, state.window, IDC_SELL_BUTTON);
    state.planButton = createControl(state, 0, L"BUTTON", L"Plan", buttonStyle, 0, 0, 92, 26, state.window, IDC_PLAN_BUTTON);
    state.individualTrainingButton = createControl(state, 0, L"BUTTON", L"Entrenar", buttonStyle, 0, 0, 106, 26,
                                                   state.window, IDC_INDIVIDUAL_TRAINING);
    state.instructionButton = createControl(state, 0, L"BUTTON", L"Instruccion", buttonStyle, 0, 0, 112, 26, state.window, IDC_INSTRUCTION_BUTTON);
    state.youthUpgradeButton = createControl(state, 0, L"BUTTON", L"Cantera+", buttonStyle, 0, 0, 94, 26, state.window, IDC_YOUTH_UPGRADE_BUTTON);
    state.trainingUpgradeButton = createControl(state, 0, L"BUTTON", L"Entreno+", buttonStyle, 0, 0, 96, 26, state.window, IDC_TRAINING_UPGRADE_BUTTON);
    state.scoutingUpgradeButton = createControl(state, 0, L"BUTTON", L"Scout+", buttonStyle, 0, 0, 94, 26, state.window, IDC_SCOUTING_UPGRADE_BUTTON);
    state.stadiumUpgradeButton = createControl(state, 0, L"BUTTON", L"Estadio", buttonStyle, 0, 0, 96, 26, state.window, IDC_STADIUM_UPGRADE_BUTTON);

    state.breadcrumbLabel = createControl(state, 0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 0, 0, 320, 18, state.window, 0);
    state.pageTitleLabel = createControl(state, 0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_CENTER, 0, 0, 360, 24, state.window, 0);
    state.infoLabel = createControl(state, 0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 0, 0, 400, 22, state.window, 0);
    // Evitar que los controles que se desplazan pinten sobre la barra fija al cruzar su borde.
    const DWORD panelStyle = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS;
    state.summaryLabel = createControl(state, 0, L"STATIC", L"Proximo partido", panelStyle, 0, 0, 240, 18, state.window, 0);
    state.summaryEdit = createControl(state, WS_EX_CLIENTEDGE, L"EDIT", L"", panelStyle | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, 0, 0, 300, 180, state.window, IDC_SUMMARY_EDIT);
    state.tableLabel = createControl(state, 0, L"STATIC", L"Tabla de liga", panelStyle, 0, 0, 240, 18, state.window, 0);
    state.tableList = createControl(state, WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", panelStyle | LVS_REPORT | LVS_SHOWSELALWAYS, 0, 0, 300, 180, state.window, IDC_TABLE_LIST);
    state.squadLabel = createControl(state, 0, L"STATIC", L"Estado del equipo", panelStyle, 0, 0, 240, 18, state.window, 0);
    state.squadList = createControl(state, WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", panelStyle | LVS_REPORT | LVS_SHOWSELALWAYS, 0, 0, 300, 180, state.window, IDC_SQUAD_LIST);
    state.transferLabel = createControl(state, 0, L"STATIC", L"Lesiones", panelStyle, 0, 0, 260, 18, state.window, 0);
    state.transferList = createControl(state, WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", panelStyle | LVS_REPORT | LVS_SHOWSELALWAYS, 0, 0, 300, 180, state.window, IDC_TRANSFER_LIST);
    state.detailLabel = createControl(state, 0, L"STATIC", L"Ver resumen completo  >", panelStyle | SS_NOTIFY, 0, 0, 220, 18, state.window, 0); // FOOTBALLITO_LAST_MATCH_ENTRY_1400
    state.matchArchiveButton = createControl(state, 0, L"BUTTON", L"Historial", WS_CHILD | BS_OWNERDRAW, 0, 0, 110, 24, state.window, 0); // FOOTBALLITO_ARCHIVE_UI_1411
    state.detailEdit = createControl(state, WS_EX_CLIENTEDGE, L"EDIT", L"", panelStyle | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, 0, 0, 280, 240, state.window, IDC_DETAIL_EDIT);
    state.newsLabel = createControl(state, 0, L"STATIC", L"Noticias", panelStyle, 0, 0, 240, 18, state.window, 0);
    state.newsList = createControl(state, WS_EX_CLIENTEDGE, L"LISTBOX", L"", panelStyle | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS, 0, 0, 280, 220, state.window, IDC_NEWS_LIST);
    state.statusLabel = createControl(state, 0, L"STATIC", L"Interfaz lista.", WS_CHILD, 0, 0, 420, 18, state.window, 0);

    applyInterfaceFonts(state);

    DWORD styles = LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_SUBITEMIMAGES | LVS_EX_INFOTIP | LVS_EX_LABELTIP;
    ListView_SetExtendedListViewStyle(state.tableList, styles);
    ListView_SetExtendedListViewStyle(state.squadList, styles);
    ListView_SetExtendedListViewStyle(state.transferList, styles);
    // Permitir varias lineas para textos largos de las tablas.
    for (HWND list : {state.tableList, state.squadList, state.transferList}) {
        const HWND tooltip = ListView_GetToolTips(list);
        if (tooltip) {
            SendMessageW(
                tooltip,
                TTM_SETMAXTIPWIDTH,
                0,
                static_cast<LPARAM>(scaleByDpi(state, 520))
            );
        }
    }
    ListView_SetBkColor(state.tableList, kThemeInput);
    ListView_SetBkColor(state.squadList, kThemeInput);
    ListView_SetBkColor(state.transferList, kThemeInput);
    ListView_SetTextBkColor(state.tableList, kThemeInput);
    ListView_SetTextBkColor(state.squadList, kThemeInput);
    ListView_SetTextBkColor(state.transferList, kThemeInput);
    ListView_SetTextColor(state.tableList, kThemeText);
    ListView_SetTextColor(state.squadList, kThemeText);
    ListView_SetTextColor(state.transferList, kThemeText);
    installScrollStyles(state);
    rebuildTeamLogoImageList(state);
    state.career.initializeLeague();
    fillDivisionCombo(state, state.gameSetup.division);
    fillTeamCombo(state, state.gameSetup.division, state.gameSetup.club);
    setCurrentPage(state, GuiPage::MainMenu);
    layoutWindow(state);
    refreshAll(state);
    setStatus(state, "Todo listo. Crea una carrera o continua tu ultima partida.");
    if (state.menuPlayButton) SetFocus(state.menuPlayButton);
}

namespace live_view = footballito_match_modern_1454q5;

static void drawLiveChanges(AppState& state, HDC dc, const match_ui::Layout& ui, HFONT title, HFONT body,
                            int energyMinute) {
    using namespace live_view;
    auto& match = state.matchCenter;
    const auto& players = state.career.myTeam->players;
    const RECT panelRect = ui.changes;
    match.substitutionPanelRect = panelRect;
    const auto s = [&](int v) { return px(v, ui.dpi); };
    const int mid = (panelRect.left + panelRect.right) / 2;
    const int left = panelRect.left, right = panelRect.right;
    const int top = panelRect.top, bottom = panelRect.bottom;
    const COLORREF coral = RGB(255, 155, 134), mint = RGB(99, 233, 185);
    label(dc, {left, top, mid, top+s(38)}, L"Cambios", title, white());
    label(dc, {mid, top, right, top+s(38)}, std::to_wstring(match.substitutionsUsed) +
          L" de 5 realizados", body, muted(), DT_RIGHT);
    const auto column = [&](bool outgoing, const std::vector<int>& squad, std::vector<RECT>& rects, int selected) {
        const int x = outgoing ? left : mid + s(6);
        const int end = outgoing ? mid - s(6) : right;
        const int y = top + s(40);
        const COLORREF color = outgoing ? coral : mint;
        RECT area{x, y, end, bottom - s(41)};
        panel(dc, area, panelColor(), borderColor(), s(12));
        const int inset = s(10), posWidth = s(50), statWidth = s(54);
        RECT rows{x + s(5), y + s(33), end - s(5), area.bottom - s(5)};
        const bool showFitness = w(area) >= s(368);
        const int statX = rows.right - statWidth;
        const int nameEnd = showFitness ? statX - s(74) : statX;
        const int nameX = rows.left + posWidth;
        label(dc, {x + inset, y, nameEnd, rows.top}, outgoing ? L"Sale  ·  En cancha" : L"Entra  ·  Suplentes", body, color);
        if (showFitness) label(dc, {nameEnd, y, statX, rows.top}, match.energy.empty() ? L"Físico" : L"Energía", body, muted(), DT_CENTER);
        label(dc, {statX, y, rows.right, rows.top}, L"Media", body, muted(), DT_CENTER);
        // Conservar cada índice aunque el motor omita un jugador de la convocatoria.
        rects.assign(squad.size(), RECT{});
        for (size_t i = 0; i < squad.size(); ++i) {
            const int index = squad[i];
            if (index < 0 || index >= static_cast<int>(players.size())) continue;
            const auto& player = players[index];
            int paired = 0;
            for (size_t j=0; j<match.controls.batch.size(); ++j) {
                const auto& pair = match.controls.batch[j];
                if ((outgoing ? pair.first : pair.second) == index) paired = static_cast<int>(j)+1;
            }
            if (index == selected && !match.controls.batch.empty())
                paired = static_cast<int>(match.controls.batch.size())+1;
            const bool chosen = index == selected || paired;
            const RECT r = match_ui::playerRow(rows, static_cast<int>(i), static_cast<int>(squad.size()));
            rects[i] = r;
            const COLORREF bg = chosen ? (outgoing ? RGB(83, 43, 43) : RGB(12, 77, 63))
                                       : (i % 2 ? RGB(13, 38, 53) : RGB(19, 49, 65));
            panel(dc, r, bg, chosen ? color : bg, s(7));
            label(dc, {r.left, r.top, nameX, r.bottom}, paired ? L"#" + std::to_wstring(paired) : wide(normalizePosition(player.position)), body,
                  chosen ? color : muted(), DT_CENTER);
            label(dc, {nameX, r.top, nameEnd - s(4), r.bottom}, wide(player.name), body, white());
            if (showFitness) {
                const int energy = matchEnergyAt(match.energy,!match.userIsHome,index,energyMinute);
                const int value = energy >= 0 ? energy : player.fitness;
                label(dc, {nameEnd, r.top, statX, r.bottom}, std::to_wstring(value)+(energy >= 0 ? L"%" : L""),
                      body, value<55 ? coral : value<75 ? gold() : mint, DT_CENTER);
            }
            label(dc, {statX, r.top, r.right, r.bottom}, std::to_wstring(player.skill), body, white(), DT_CENTER);
        }
        const bool valid = selected >= 0 && selected < static_cast<int>(players.size());
        const auto text = valid ? (outgoing ? L"Sale   " : L"Entra   ") + wide(players[selected].name)
                                : (outgoing ? L"Elige quién sale" : L"Elige quién entra");
        label(dc, {x, area.bottom, end, bottom}, text, body, valid ? color : muted(), DT_CENTER);
    };
    column(true, match.activeXi, match.substitutionOutRects, match.pendingPlayerOutIndex);
    column(false, match.availableBench, match.substitutionInRects, match.pendingPlayerInIndex);
}

static void drawLiveControls(AppState& state, HDC dc, const match_ui::Layout& ui, int energyMinute) {
    using namespace live_view;
    auto& match = state.matchCenter;
    const auto s = [&](int v) { return px(v, ui.dpi); };
    const bool editing = (match.paused || match.awaitingDecision) && !match.controls.replaying &&
                         !match.controls.finalWhistle(match.minute);
    const bool open = match.substitutionPanelOpen && state.career.myTeam;
    const bool pairReady = match.pendingPlayerOutIndex >= 0 && match.pendingPlayerInIndex >= 0;
    const bool canChange = editing && !match.changeQueued && !match.controls.finalWhistle(match.minute) && match.substitutionsUsed < 5 && !match.activeXi.empty() && !match.availableBench.empty();
    const bool shortLabels = w(ui.actions) < s(840);
    HFONT body = font(shortLabels ? 13 : 15, FW_SEMIBOLD, ui.dpi);
    HFONT small = font(13, FW_NORMAL, ui.dpi);
    HFONT title = font(19, FW_BOLD, ui.dpi);
    const COLORREF mint = RGB(91, 229, 174), amber = RGB(254, 205, 97);
    const auto button = [&](RECT r, const std::wstring& caption, bool enabled, COLORREF accent, COLORREF bg) {
        panel(dc, r, enabled ? bg : RGB(13, 30, 41), enabled ? accent : RGB(34, 57, 69), s(10));
        label(dc, {r.left+s(3),r.top,r.right-s(3),r.bottom}, caption, body, enabled ? white() : muted(), DT_CENTER);
    };

    match.formationRect = open ? RECT{} : ui.formation;
    match.tacticsRect = open ? RECT{} : ui.tactics;
    match.instructionRect = open ? RECT{} : ui.instructions;
    std::string tactic, order, formation;
    matchCenterReadPendingTactics(state, tactic, order, formation);
    if (open) {
        drawLiveChanges(state, dc, ui, title, body, energyMinute);
    } else {
        match.substitutionPanelRect = {};
        match.substitutionOutRects.clear();
        match.substitutionInRects.clear();
        static constexpr const wchar_t* styles[] = {L"Defensiva", L"Equilibrada", L"Ofensiva", L"Presión", L"Contraataque"};
        static constexpr const wchar_t* captions[] = {L"Equilibrado", L"Laterales altos", L"Bloque bajo",
            L"Balón parado", L"Presión final", L"Por bandas", L"Juego directo", L"Contrapresión", L"Pausar juego"};
        const auto slots = match_ui::instructionSlots(match.currentTactics);
        const auto options = [&](RECT row, const wchar_t* name, bool mentality, const std::string& pending) {
            if (row.left > ui.actions.left)
                label(dc, {ui.actions.left, row.top, row.left-s(4), row.bottom}, name, body,
                      pending.empty() ? muted() : amber);
            for (int i = 0; i < 5; ++i) {
                const auto key = slots[i];
                const bool selected = mentality ? match.currentTactics == match_ui::tactics[i]
                                                : match.currentInstruction == match_ui::instructions[key];
                const bool queued = selected && !pending.empty();
                button(match_ui::slot(row, i), mentality ? styles[i] : captions[key], editing || selected,
                       queued ? amber : selected ? mint : RGB(53, 91, 113),
                       queued ? RGB(101, 71, 21) : selected ? RGB(16, 85, 68) : RGB(18, 46, 62));
            }
        };
        if (ui.formation.left > ui.actions.left)
            label(dc, {ui.actions.left, ui.formation.top, ui.formation.left-s(4), ui.formation.bottom},
                  L"Formación", body, formation.empty() ? muted() : amber);
        const auto& xi = match.userIsHome ? match.homeLineup : match.awayLineup;
        const auto& active = match.currentFormation.empty() ? xi.formation : match.currentFormation;
        for (int i = 0; i < static_cast<int>(std::size(formations::schemes)); ++i) {
            const auto name = formations::schemes[i].name;
            const bool selected = active == name;
            const bool queued = formation == name;
            button(match_ui::slot(ui.formation, i), wide(name),
                   (editing && !match.controls.finalWhistle(match.minute)) || selected || queued,
                   queued ? amber : selected ? mint : RGB(53, 91, 113),
                   queued ? RGB(101, 71, 21) : selected ? RGB(16, 85, 68) : RGB(18, 46, 62));
        }
        options(ui.tactics, L"Mentalidad", true, tactic);
        options(ui.instructions, L"Instrucción", false, order);
    }
    match.pauseRect = match_ui::slot(ui.actions, 0, 4);
    match.speedRect = match_ui::slot(ui.actions, 1, 4);
    match.substituteRect = match_ui::slot(ui.actions, 2, 4);
    match.continueRect = match_ui::slot(ui.actions, 3, 4);
    const bool stopped = open || match.awaitingDecision || match.controls.replaying;
    button(match.pauseRect, stopped ? L"En pausa" : match.paused ? L"Reanudar" : L"Pausar",
           !stopped, amber, RGB(76, 58, 24));
    const int staged = static_cast<int>(match.controls.batch.size());
    const bool canAdd = pairReady && staged < 2 && match.substitutionsUsed+staged+1 < 5 &&
                        match.availableBench.size() > match.controls.batch.size()+1;
    const bool undo = staged && !pairReady;
    const bool canSend = pairReady || (staged && match.pendingPlayerOutIndex<0 && match.pendingPlayerInIndex<0);
    button(match.speedRect, open ? (undo ? L"Deshacer" : L"+ Otro cambio") :
           L"Velocidad   " + std::to_wstring(match.playbackSpeed) + L"×",
           (!open || canAdd || undo) && !match.controls.replaying, RGB(72, 128, 178), RGB(19, 50, 80));
    button(match.substituteRect, open ? L"Cancelar" : L"Cambios   " + std::to_wstring(match.substitutionsUsed) + L"/5",
           canChange || open, RGB(91, 154, 195), RGB(21, 58, 80));
    button(match.continueRect, open ? L"Confirmar (" + std::to_wstring(staged + int(pairReady)) + L")" : L"Continuar",
           editing && (!open || canSend), mint, RGB(12, 99, 72));
    const bool queued = !tactic.empty() || !order.empty() || !formation.empty() || match.changeQueued;
    const auto hint = match.controls.replaying ? L"El partido está en pausa. Pulsa Volver o espera a que termine la repetición." :
                    open ? (canAdd ? L"Pulsa + Otro cambio para preparar hasta tres relevos o confirma para continuar." :
                              pairReady ? L"Confirma los cambios para continuar el partido." :
                              match.pendingPlayerOutIndex >= 0 ? L"Elige al suplente que va a entrar." :
                              match.pendingPlayerInIndex >= 0 ? L"Elige al jugador que va a salir." :
                                           L"Selecciona un jugador de cada columna.")
                    : queued && match.awaitingDecision ? L"Pulsa Continuar para aplicar las órdenes en amarillo."
                    : queued ? L"Los cambios y las órdenes se aplicarán en la próxima interrupción."
                    : match.awaitingDecision ? L"Revisa tu plan de juego y pulsa Continuar."
                    : match.paused ? L"Elige una formación, ajusta la mentalidad o haz un cambio."
                    : L"Pulsa un dorsal para ver la ficha o pedir un cambio. Pausa para ajustar la táctica.";
    label(dc, ui.hint, hint, small, queued && !open ? amber : muted(), DT_CENTER);
    if (body) DeleteObject(body);
    if (small) DeleteObject(small);
    if (title) DeleteObject(title);
}

void drawSimulationProgressOverlay(AppState& state, HDC hdc, const RECT& client) {
    if (!state.simulationProgressActive) return;

    const std::string livePhase = state.simulationProgressPhase.empty()
                                      ? std::string()
                                      : state.simulationProgressPhase;

    if (livePhase.rfind("EN VIVO |", 0) == 0) {
        const auto ui = match_ui::layout(client, static_cast<int>(state.dpi));
        live_view::fill(hdc, client, live_view::background());
        SetBkMode(hdc, TRANSPARENT);
        footballito_match_modern_1454q5::ViewData modern;
        modern.homeTeam = state.matchCenter.homeTeam;
        modern.controls = &state.matchCenter.controls;
        modern.userIsHome = state.matchCenter.userIsHome;
        modern.actions = &state.matchCenter.visualActions;
        modern.awayTeam = state.matchCenter.awayTeam;
        modern.matchContext = "Partido oficial";
        modern.venue = state.matchCenter.neutralVenue ? "Sede neutral" : "Estadio por confirmar";
        if (!state.matchCenter.neutralVenue) {
            const auto* host = state.career.findTeamByName(modern.homeTeam);
            if (host) modern.venue = club_management::stadiumName(state.career, *host);
        }
        if (state.matchCenter.controls.round) {
            const auto& round = *state.matchCenter.controls.round;
            modern.matchContext = round.week < 0 ? "Amistoso" : divisionDisplay(round.division);
            if (round.week > 0) modern.matchContext += "  |  Jornada " + std::to_string(round.week);
        }
        modern.phase = state.simulationProgressPhase;
        modern.detail = state.simulationProgressDetail;
        modern.events = state.simulationProgressEvents;
        modern.tactics = state.matchCenter.currentTactics;
        modern.instruction = state.matchCenter.currentInstruction;
        modern.minute = state.matchCenter.minute;
        modern.animationFrame = state.matchCenter.animationFrame + state.matchCenter.animationFraction;
        modern.halftime = state.matchCenter.minute == 45 &&
                          state.matchCenter.awaitingDecision;
        modern.halftimeStartFrame = state.matchCenter.halftimeStartFrame;
        modern.paused = state.matchCenter.paused;
        // Las alineaciones del partido respetan el orden de los puestos de Tácticas.
        // Antes del primer informe del motor se puede usar la convocatoria del club.
        std::array<std::vector<std::string>,2> fallbackNames;
        const auto setLineup = [&](bool away, const MatchStartingLineup& lineup) {
            auto& team = modern.teams[away];
            modern.playerNames[away] = &lineup.playerNames;
            if (!lineup.starters.empty()) {
                team.scheme = match_formation::schemeFor(lineup.formation);
                team.setStarters(lineup.starters);
                team.setNumbers(lineup.shirtNumbers);
                if (!lineup.playerNames.empty()) return;
            }
            const auto& name = away ? modern.awayTeam : modern.homeTeam;
            for (const auto& club : state.career.allTeams) {
                if (club.name != name) continue;
                std::vector<int> shirts;
                for (const auto& player : club.players) {
                    fallbackNames[away].push_back(player.name);
                    shirts.push_back(player.shirtNumber);
                }
                team.setNumbers(shirts);
                modern.playerNames[away] = &fallbackNames[away];
                if (!lineup.starters.empty()) break;
                team.scheme = match_formation::schemeFor(club.formation);
                if (&club == state.career.myTeam && !state.matchCenter.activeXi.empty())
                    team.setStarters(state.matchCenter.activeXi);
                else
                    team.setStarters(club.getStartingXIIndices());
                break;
            }
        };
        setLineup(false, state.matchCenter.homeLineup);
        setLineup(true, state.matchCenter.awayLineup);
        // FOOTBALLITO_EVENT2D_1454Q10B
        int shownMinute = state.matchCenter.minute;
        const std::string& liveClock = state.simulationProgressPhase;
        const std::string clockPrefix = "EN VIVO | ";
        if (liveClock.rfind(clockPrefix, 0) == 0) {
            int parsed = 0;
            for (std::size_t c = clockPrefix.size(); c < liveClock.size(); ++c) {
                if (liveClock[c] < '0' || liveClock[c] > '9') break;
                parsed = parsed * 10 + (liveClock[c] - '0');
            }
            if (parsed >= 1 && parsed <= 90) shownMinute = parsed;
        }
        if (state.matchCenter.visualClockMinute != shownMinute) {
            state.matchCenter.visualClockMinute = shownMinute;
            state.matchCenter.visualStartFrame = state.matchCenter.animationFrame;
        }
        modern.minute = shownMinute;
        modern.eventElapsedFrames = std::max(0, state.matchCenter.animationFrame -
                                             state.matchCenter.visualStartFrame);
        // Solo la ultima incidencia visible de ese minuto determina la accion.
                // FOOTBALLITO_PLAYBACK_ARCH_1454Q14A
        // Seleccionar solo eventos del minuto ya reproducido. El motor puede
        // haber calculado un tramo futuro, que NO debe adelantar la animacion.
        const auto visibleEvent =
            footballito_match_playback_1454q14a::eventForMinute(
                state.matchCenter.visualActions, shownMinute);
        namespace playback = footballito_match_playback_1454q14d4;
        // Las jugadas con secuencia pertenecen solo a la cola. No volver a
        // reproducir la ultima del minuto cuando ya se mostro el desenlace.
        modern.eventType = playback::hasSequence(visibleEvent.type) ? 0 : visibleEvent.type;
        modern.eventZone = visibleEvent.zone;
        modern.eventAway = visibleEvent.away;
        if (!state.matchCenter.playback) state.matchCenter.playback = std::make_shared<MatchVisualPlayback>();
        auto& session = *state.matchCenter.playback;
        const auto nextScene = playback::update(
            session.scenes, state.matchCenter.visualActions,
            shownMinute, state.matchCenter.animationFrame,
            modern.homeTeam, modern.awayTeam, modern.halftime,
            state.matchCenter.playbackSpeed, state.matchCenter.animationIntervalMs);
        if (nextScene.active) {
            modern.eventType = nextScene.clip.type;
            modern.eventZone = nextScene.clip.zone;
            modern.eventAway = nextScene.clip.away;
            modern.shooterIndex = nextScene.clip.shooterIndex;
            modern.assisterIndex = nextScene.clip.assisterIndex;
            modern.eventElapsedFrames = playback::sampleElapsed(session.scenes, state.matchCenter.animationFraction);
        }
        if (playback::showGoal(session.scenes))
            modern.goal = &session.scenes.lastGoal;
        // FOOTBALLITO_PRESENTATION_1454Q14E: mantener la informacion anterior
        // durante la animacion para no revelar goles/incidencias futuras.
        state.matchCenter.refreshMatchPanels =
            nextScene.active && nextScene.elapsed >= playback::kFramesPerSequence - 1;
        footballito_match_presentation_1454q14e::present(
            session.presentation, modern, nextScene.active,
            nextScene.clip.minute, shownMinute, state.matchCenter.animationFrame);
        // El reloj de una repetición puede ir varios minutos detrás del motor.
        auto& live = state.matchCenter.controls;
        if (!live.replaying && state.matchCenter.live) {
            if (modern.goal)
                syncStadiumAudio(state,StadiumCue::Goal,session.scenes.goalFrame);
            else if (nextScene.active && nextScene.elapsed >= 40 &&
                     (modern.eventType == 4 || modern.eventType == 5))
                syncStadiumAudio(state,StadiumCue::Chance,session.scenes.startFrame);
            else if (modern.halftime || live.finalWhistle(modern.minute) || modern.minute == 1)
                syncStadiumAudio(state,StadiumCue::Whistle,modern.minute);
        }
        if (!live.replaying && !modern.playbackHoldingResult) {
            for (const auto& clip : state.matchCenter.visualActions) {
                if (clip.minute > modern.minute) continue;
                if (clip.type == 3 || (live.replayClip.type != 3 && clip.type >= 1 && clip.type <= 5))
                    live.replayClip = clip;
            }
        }
        if (live.replaying) {
            const auto& clip = live.replayClip;
            modern.halftime = false;
            modern.eventType = clip.type;
            modern.eventZone = clip.zone;
            modern.eventAway = clip.away;
            modern.shooterIndex = clip.shooterIndex;
            modern.assisterIndex = clip.assisterIndex;
            modern.animationFrame = live.replayFrame/60.0;
            modern.eventElapsedFrames = std::min(47.0,modern.animationFrame);
            modern.goal = clip.type == 3 && modern.eventElapsedFrames >= 42 ? &clip : nullptr;
        }
        match_formation::applyChanges(modern.teams,state.matchCenter.visualActions,
                                      live.replaying ? live.replayClip.minute : modern.minute);
        const auto& picked = state.matchCenter.pitchPicker;
        const int energyMinute = modern.minute - (modern.playbackHoldingResult ? 1 : 0);
        modern.changeRect = &state.matchCenter.playerChangeRect;
        if (picked.team >= 0 && modern.playerNames[picked.team]) {
            modern.canChange = state.liveMatchDecisionBridge && canChangeSelectedPlayer(state.matchCenter);
            modern.canOrder = state.liveMatchDecisionBridge && !state.matchCenter.controls.finalWhistle(state.matchCenter.minute) &&
                picked.team == (modern.userIsHome ? 0 : 1) && match_orders::contains(state.matchCenter.activeXi,picked.player);
            modern.energy = matchEnergyAt(state.matchCenter.energy,picked.team==1,picked.player,energyMinute);
            modern.selectedRating = &state.matchCenter.liveRating.forPlayer(
                picked.team ? modern.awayTeam : modern.homeTeam, *modern.playerNames[picked.team],
                picked.player, modern.minute, modern.playbackHoldingResult);
        }
        const RECT modernArea = ui.broadcast;
        const int us = modern.userIsHome ? 0 : 1;
        const auto& match = state.matchCenter;
        RECT leftPanel = modernArea;
        leftPanel.right = leftPanel.left + live_view::w(modernArea)*23/100;
        if (picked.team < 0 && state.career.myTeam && modern.playerNames[us] && !match.changeQueued &&
            !match.substitutionPanelOpen && !match.controls.finalWhistle(match.minute) && state.liveMatchDecisionBridge &&
            RectVisible(hdc,&leftPanel)) {
            modern.advice = match_advice::recommend(*state.career.myTeam,match.activeXi,match.availableBench,
                match.controls.ignored,match.energy,state.matchCenter.liveRating,*modern.playerNames[us],us==1,energyMinute);
            if (match.substitutionsUsed>=5) modern.advice.incoming = -1;
        }
        const int scaleDpi = ui.dpi;
        if (state.matchCenter.substitutionPanelOpen && state.career.myTeam) {
            state.matchCenter.controls.clearButtons();
            state.matchCenter.visualPitchRect = {};
            state.matchCenter.playerChangeRect = {};
            state.matchCenter.pitchPicker = {};
        } else if (rectWidth(modernArea) >= live_view::px(820, scaleDpi) &&
                   rectHeight(modernArea) >= live_view::px(294, scaleDpi)) {
            state.matchCenter.visualPitchRect = live_view::draw(hdc, modernArea, modern, scaleDpi,
                live.replaying ? session.replayMotion : session.motion, state.matchCenter.pitchPicker);
        } else {
            // El modo de texto tambien debe respetar el resultado retenido.
            state.matchCenter.controls.clearButtons();
            state.matchCenter.visualPitchRect = {};
            state.matchCenter.playerChangeRect = {};
            state.matchCenter.pitchPicker = {};
            RECT info = modernArea;
            InflateRect(&info, -12, -8);
            std::string text = modern.phase;
            if (modern.playbackHoldingResult) {
                text += "\r\nJugada del minuto " + std::to_string(modern.minute);
            }
            text += "\r\n" + modern.detail;
            for (const auto& event : modern.events) text += "\r\n" + event;
            SetTextColor(hdc, kThemeText);
            DrawTextW(hdc, utf8ToWide(text).c_str(), -1, &info,
                      DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
        }
        // El temporizador invalida solo la cancha durante una secuencia.
        const RECT controls{ui.actions.left, ui.formation.top, ui.actions.right, ui.hint.bottom};
        if (state.matchCenter.substitutionPanelOpen || RectVisible(hdc, &controls))
            drawLiveControls(state, hdc, ui, energyMinute);
        return;
    }

    const auto s = [&](int value) { return scaleByDpi(state, value); };
    const int clientWidth = static_cast<int>(client.right - client.left);
    const int clientHeight = static_cast<int>(client.bottom - client.top);
    const int panelWidth = clampValue(clientWidth - s(160), s(420), s(760));
    const int panelHeight = s(214);
    const int panelLeft = client.left + (clientWidth - panelWidth) / 2;
    const int panelTop = client.top + std::max(s(92), (clientHeight - panelHeight) / 2 - s(72));
    RECT panel{panelLeft, panelTop, panelLeft + panelWidth, panelTop + panelHeight};

    drawRoundedPanel(hdc, panel, RGB(10, 24, 32), RGB(77, 130, 166), s(18));

    RECT titleRect{panel.left + s(24), panel.top + s(16), panel.right - s(24), panel.top + s(42)};
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(242, 247, 249));
    HGDIOBJ oldFont = SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
    const bool postMatchProcessing =
        state.simulationProgressPercent >= 70 &&
        state.simulationProgressPhase != "Partidos";
    const wchar_t* simulationTitle = postMatchProcessing
        ? L"Procesando actividades posteriores al partido"
        : L"Simulando semana";
    DrawTextW(hdc, simulationTitle, -1, &titleRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT phaseRect{panel.left + s(24), panel.top + s(48), panel.right - s(24), panel.top + s(74)};
    const std::string phase = state.simulationProgressPhase.empty() ? "Procesando" : state.simulationProgressPhase;
    const std::wstring phaseText = utf8ToWide(phase + " | " + std::to_string(clampValue(state.simulationProgressPercent, 0, 100)) + "%");
    SetTextColor(hdc, kThemeAccent);
    DrawTextW(hdc, phaseText.c_str(), -1, &phaseRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT detailRect{panel.left + s(24), panel.top + s(74), panel.right - s(24), panel.top + s(100)};
    SetTextColor(hdc, RGB(195, 213, 224));
    const std::string defaultProgressDetail = postMatchProcessing
        ? "Mercado de transferencias, finanzas, noticias y calendario."
        : "Actualizando el mundo de la carrera.";
    const std::wstring detailText = utf8ToWide(state.simulationProgressDetail.empty()
                                                  ? defaultProgressDetail
                                                  : state.simulationProgressDetail);
    DrawTextW(hdc, detailText.c_str(), -1, &detailRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT barBg{panel.left + s(24), panel.top + s(108), panel.right - s(24), panel.top + s(122)};
    drawRoundedPanel(hdc, barBg, RGB(16, 35, 45), RGB(45, 76, 94), s(7));
    RECT barFill = barBg;
    barFill.right = barFill.left + std::max(s(8), rectWidth(barBg) * clampValue(state.simulationProgressPercent, 0, 100) / 100);
    HBRUSH fillBrush = CreateSolidBrush(kThemeAccentGreen);
    FillRect(hdc, &barFill, fillBrush);
    DeleteObject(fillBrush);

    const std::array<std::pair<const wchar_t*, int>, 4> steps = {{
        {L"Autosave", 10},
        {L"Partidos", 35},
        {L"Postpartido", 75},
        {L"Final", 100}
    }};
    const int chipGap = s(8);
    const int chipTop = panel.top + s(128);
    const int chipWidth = (panelWidth - s(48) - chipGap * 3) / 4;
    for (size_t i = 0; i < steps.size(); ++i) {
        RECT chip{
            panel.left + s(24) + static_cast<int>(i) * (chipWidth + chipGap),
            chipTop,
            panel.left + s(24) + static_cast<int>(i) * (chipWidth + chipGap) + chipWidth,
            chipTop + s(18)
        };
        const bool reached = state.simulationProgressPercent >= steps[i].second;
        drawRoundedPanel(hdc,
                         chip,
                         reached ? RGB(25, 78, 58) : RGB(18, 36, 46),
                         reached ? kThemeAccentGreen : RGB(49, 74, 88),
                         s(9));
        RECT chipText = chip;
        chipText.left += s(8);
        chipText.right -= s(8);
        SetTextColor(hdc, reached ? RGB(232, 247, 239) : kThemeMuted);
        DrawTextW(hdc, steps[i].first, -1, &chipText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    RECT eventsTitle{panel.left + s(24), panel.top + s(154), panel.right - s(24), panel.top + s(176)};
    SetTextColor(hdc, kThemeAccent);
    DrawTextW(hdc, L"Eventos recientes", -1, &eventsTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    SetTextColor(hdc, RGB(205, 220, 228));
    const int eventLineHeight = s(18);
    const int firstEventTop = panel.top + s(178);
    if (state.simulationProgressEvents.empty()) {
        RECT eventRect{panel.left + s(24), firstEventTop, panel.right - s(24), firstEventTop + eventLineHeight};
        DrawTextW(hdc,
                  L"Esperando eventos de la simulacion...",
                  -1,
                  &eventRect,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        const size_t maxVisibleEvents = std::min<size_t>(state.simulationProgressEvents.size(), 2);
        const size_t firstEvent = state.simulationProgressEvents.size() - maxVisibleEvents;
        for (size_t i = 0; i < maxVisibleEvents; ++i) {
            RECT eventRect{
                panel.left + s(24),
                firstEventTop + static_cast<int>(i) * eventLineHeight,
                panel.right - s(24),
                firstEventTop + static_cast<int>(i + 1) * eventLineHeight
            };
            const std::wstring eventText = utf8ToWide("- " + state.simulationProgressEvents[firstEvent + i]);
            DrawTextW(hdc, eventText.c_str(), -1, &eventRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }

    SelectObject(hdc, oldFont);
}

static void drawYouthOverview(const AppState& state, HDC dc) {
    const auto& view = state.currentModel.youth;
    const auto s = [&](int n) { return scaleByDpi(state, n); };
    const auto label = [&](RECT r, const std::wstring& value, HFONT font, COLORREF color,
                           UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {
        SelectObject(dc, font);
        SetTextColor(dc, color);
        DrawTextW(dc, value.c_str(), -1, &r, flags | DT_END_ELLIPSIS | DT_NOPREFIX);
    };
    const COLORREF mint = RGB(89, 224, 177), blue = RGB(128, 192, 255), gold = RGB(255, 207, 95);
    const COLORREF coral = RGB(255, 153, 143);
    const int saved = SaveDC(dc);
    SetBkMode(dc, TRANSPARENT);
    const RECT band = state.layout.summaryPanel.outer;
    if (RectVisible(dc, &band)) {
        const wchar_t* titles[] = {L"Juveniles", L"Potencial medio", L"Sin partidos"};
        const int values[] = {view.visible, view.averagePotential, view.withoutMatches};
        const COLORREF colors[] = {mint, gold, blue};
        const int gap = s(8);
        for (int i = 0; i < 3; ++i) {
            RECT tile{band.left + i * (rectWidth(band) + gap) / 3, band.top,
                      band.left + (i + 1) * (rectWidth(band) + gap) / 3 - gap, band.bottom};
            drawRoundedPanel(dc, tile, RGB(13, 32, 44), RGB(40, 72, 85), s(12));
            const int x = tile.left + s(12);
            label({x, tile.top + s(4), tile.right - s(4), tile.top + s(25)}, titles[i], state.font, kThemeMuted);
            label({x, tile.top + s(24), tile.right - s(4), tile.bottom - s(3)},
                  i == 1 && !view.visible ? L"—" : std::to_wstring(values[i]), state.titleFont, colors[i]);
        }
    }

    const RECT card = state.layout.primaryPanel.outer;
    if (RectVisible(dc, &card)) {
        drawRoundedPanel(dc, card, RGB(13, 31, 42), RGB(46, 91, 105), s(16));
        const int left = card.left + s(14), right = card.right - s(14);
        const auto row = [&](int top, int height) -> RECT {
            return {left, card.top + s(top), right, card.top + s(top + height)};
        };
        if (view.name.empty()) {
            label(row(14, 28), L"Seguimiento individual", state.sectionFont, mint);
            label(row(52, 78), state.career.myTeam ? L"Cambia el filtro para ver otros juveniles."
                                                    : L"Inicia o carga una carrera para ver tus jugadores.",
                  state.font, kThemeMuted, DT_WORDBREAK);
        } else {
            RECT heading = row(10, 28);
            heading.right -= s(68);
            label(heading, utf8ToWide(view.name), state.sectionFont, kThemeText);
            label(row(39, 21), utf8ToWide(view.position) + L"   ·   " + std::to_wstring(view.age) +
                  L" años   ·   Forma " + std::to_wstring(view.form) + L"   ·   " +
                  std::to_wstring(view.matches) + L" PJ", state.font, kThemeMuted);

            label(row(69, 25), L"Media " + std::to_wstring(view.skill), state.sectionFont, mint);
            label(row(69, 25), L"Potencial " + std::to_wstring(view.potential), state.sectionFont, gold,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            RECT bar = row(99, 9);
            drawRoundedPanel(dc, bar, RGB(37, 60, 74), RGB(37, 60, 74), s(6));
            auto segment = [&](int value, COLORREF color) {
                RECT fill = bar;
                fill.right = fill.left + rectWidth(bar) * clampValue(value, 0, 100) / 100;
                if (fill.right > fill.left) drawRoundedPanel(dc, fill, color, color, s(5));
            };
            segment(view.potential, gold);
            segment(view.skill, mint);
            const int margin = std::max(0, view.potential - view.skill);
            label(row(114, 23), margin ? L"Margen de mejora   +" + std::to_wstring(margin)
                                       : L"Potencial alcanzado", state.font, kThemeText);

            const int extra = std::max(0, rectHeight(card) / 2 - s(165));
            auto lower = [&](int top, int height) {
                RECT r = row(top, height);
                OffsetRect(&r, 0, extra);
                return r;
            };
            const auto evolution = view.baselineWeek ? L"Media desde la semana " + std::to_wstring(view.baselineWeek)
                                                     : L"Sin mediciones anteriores";
            label(lower(147, 24), evolution, state.font, kThemeMuted);
            if (view.baselineWeek) {
                label(lower(147, 24), (view.skillChange > 0 ? L"+" : L"") + std::to_wstring(view.skillChange),
                      state.sectionFont, view.skillChange > 0 ? mint : view.skillChange < 0 ? coral : kThemeText,
                      DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
            label(lower(176, 24), L"Plan individual", state.font, kThemeMuted);
            label(lower(176, 24), utf8ToWide(view.plan), state.sectionFont, kThemeText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            RECT advice = lower(211, 107);
            advice.bottom = card.bottom - s(12);
            drawRoundedPanel(dc, advice, RGB(11, 40, 50), RGB(35, 76, 85), s(10));
            InflateRect(&advice, -s(10), -s(7));
            RECT title = advice;
            title.bottom = title.top + s(23);
            label(title, view.unavailable ? L"Disponibilidad" : L"Consejo del cuerpo técnico",
                  state.sectionFont, view.unavailable ? coral : blue);
            advice.top = title.bottom + s(3);
            label(advice, utf8ToWide(view.advice), state.font, kThemeText, DT_WORDBREAK);
        }
    }
    RestoreDC(dc, saved);
}

void paintWindowChrome(AppState& state, HDC hdc) {
    RECT client{};
    GetClientRect(state.window, &client);
    const auto s = [&](int value) { return scaleByDpi(state, value); };
    FillRect(hdc, &client, state.backgroundBrush ? state.backgroundBrush : static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    state.insightHotspots.clear();

    if (state.simulationProgressActive) {
        drawSimulationProgressOverlay(state, hdc, client);
        return;
    }
    if (state.currentPage == GuiPage::MainMenu) {
        const bool highContrast = state.settings.visualProfile == VisualProfile::HighContrast;

        const COLORREF bgDeep = highContrast ? RGB(4, 12, 18) : RGB(5, 14, 21);
        const COLORREF bgMid = highContrast ? RGB(7, 25, 34) : RGB(7, 22, 31);
        const COLORREF panelFill = highContrast ? RGB(9, 30, 39) : RGB(10, 27, 36);
        const COLORREF panelBorder = highContrast ? RGB(94, 151, 177) : RGB(38, 71, 87);

        HBRUSH deepBrush = CreateSolidBrush(bgDeep);
        FillRect(hdc, &client, deepBrush);
        DeleteObject(deepBrush);
        drawMainMenuBackground(state, hdc, client);

        RECT topShade = client;
        topShade.bottom = client.top + std::max(s(220), rectHeight(client) * 38 / 100);
        HBRUSH midBrush = CreateSolidBrush(bgMid);
        FrameRect(hdc, &topShade, midBrush);
        DeleteObject(midBrush);

        RECT shell{s(26), s(24), client.right - s(26), client.bottom - s(42)};
        drawRoundedPanel(hdc, shell, RGB(7, 19, 27), RGB(28, 56, 70), s(26));

        const int headerHeight = rectHeight(client) < s(760) ? s(148) : s(166);
        RECT header{shell.left + s(14), shell.top + s(14), shell.right - s(14), shell.top + headerHeight};
        drawRoundedPanel(hdc, header, panelFill, panelBorder, s(20));

        const int headerCenter = (header.left + header.right) / 2;
        RECT accent{headerCenter - s(55), header.top + s(22), headerCenter + s(55), header.top + s(28)};
        HBRUSH accentBrush = CreateSolidBrush(kThemeAccent);
        FillRect(hdc, &accent, accentBrush);
        DeleteObject(accentBrush);

        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ oldFont = SelectObject(hdc, state.heroFont ? state.heroFont : state.titleFont);

        RECT title{header.left + s(28), header.top + s(34), header.right - s(28), header.top + s(90)};
        SelectObject(hdc, state.heroFont ? state.heroFont : state.titleFont);
        SetTextColor(hdc, RGB(245, 248, 250));
        DrawTextW(hdc,
                  gameWindowTitle().c_str(),
                  -1,
                  &title,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        RECT tagline{header.left + s(28), header.top + s(88), header.right - s(28), header.bottom - s(18)};
        SelectObject(hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
        SetTextColor(hdc, RGB(181, 204, 216));
        DrawTextW(hdc,
                  L"Construye tu club. Define tu estilo. Deja tu legado.",
                  -1,
                  &tagline,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        RECT versionBadge{header.right - s(164), header.top + s(26), header.right - s(26), header.top + s(78)};
        drawRoundedPanel(hdc, versionBadge, RGB(9, 31, 40), RGB(43, 85, 102), s(12));
        RECT versionTop{versionBadge.left + s(10), versionBadge.top + s(5), versionBadge.right - s(10), versionBadge.top + s(25)};
        RECT versionBottom{versionBadge.left + s(10), versionBadge.top + s(25), versionBadge.right - s(10), versionBadge.bottom - s(4)};
        SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
        SetTextColor(hdc, RGB(73, 210, 145));
        DrawTextW(hdc, footballito::kVersionWide, -1, &versionTop, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
        SetTextColor(hdc, kThemeMuted);
        DrawTextW(hdc, L"EN DESARROLLO", -1, &versionBottom, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        const int contentTop = header.bottom + s(18);
        const int contentBottom = shell.bottom - s(18);
        const int menuCardWidth = std::min(s(720), std::max(s(560), rectWidth(shell) * 58 / 100));
        const int menuCardLeft = shell.left + std::max(0, (rectWidth(shell) - menuCardWidth) / 2);

        RECT actionCard{
            menuCardLeft,
            contentTop,
            menuCardLeft + menuCardWidth,
            contentBottom
        };
        drawRoundedPanel(hdc, actionCard, RGB(8, 22, 30), RGB(31, 63, 78), s(20));

        RECT actionHeading{
            actionCard.left + s(26),
            actionCard.top + s(18),
            actionCard.right - s(26),
            actionCard.top + s(48)
        };
        SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
        SetTextColor(hdc, RGB(235, 240, 243));
        DrawTextW(hdc, L"BIENVENIDO, MANAGER", -1, &actionHeading, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        RECT actionHint{
            actionCard.left + s(26),
            actionCard.top + s(48),
            actionCard.right - s(26),
            actionCard.top + s(80)
        };
        SelectObject(hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
        SetTextColor(hdc, kThemeMuted);
        DrawTextW(hdc,
                  L"Elige una opcion para comenzar:",
                  -1,
                  &actionHint,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        // Barra inferior minimalista.
        RECT footer{shell.left + s(22), shell.bottom + s(4), shell.right - s(22), client.bottom - s(8)};
        SetTextColor(hdc, RGB(128, 160, 175));
        SelectObject(hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
        DrawTextW(hdc,
                  (gameWindowTitle() + L"  |  Desarrollo activo  |  Temporada 2026").c_str(),
                  -1,
                  &footer,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        SelectObject(hdc, oldFont);
        return;
    }

    if (isFrontMenuPage(state.currentPage)) {
        const bool highContrastFrontend = state.settings.visualProfile == VisualProfile::HighContrast;
        RECT hero{ s(18), s(18), client.right - s(18), client.bottom - s(44) };
        drawRoundedPanel(hdc,
                         hero,
                         highContrastFrontend ? RGB(6, 18, 25) : RGB(9, 22, 30),
                         highContrastFrontend ? RGB(86, 132, 158) : RGB(36, 62, 76),
                         s(28));

        RECT titleBand{hero.left + s(14), hero.top + s(14), hero.right - s(14), hero.top + s(156)};
        drawRoundedPanel(hdc,
                         titleBand,
                         highContrastFrontend ? RGB(8, 28, 38) : RGB(11, 28, 37),
                         highContrastFrontend ? RGB(104, 164, 196) : RGB(44, 76, 94),
                         s(20));

        RECT accentLine{titleBand.left + s(22), titleBand.top + s(18), titleBand.left + s(118), titleBand.top + s(24)};
        if (state.currentPage == GuiPage::Saves || state.currentPage == GuiPage::Settings || state.currentPage == GuiPage::Credits) {
            const int center = (titleBand.left + titleBand.right) / 2;
            accentLine.left = center - s(48);
            accentLine.right = center + s(48);
        }
        HBRUSH accentBrush = CreateSolidBrush(kThemeAccent);
        FillRect(hdc, &accentLine, accentBrush);
        DeleteObject(accentBrush);

        RECT kickerRect{titleBand.left + s(22), titleBand.top + s(30), titleBand.right - s(24), titleBand.top + s(52)};
        RECT nameRect{titleBand.left + s(22), titleBand.top + s(48), titleBand.right - s(24), titleBand.top + s(100)};
        RECT subtitleRect{titleBand.left + s(22), titleBand.top + s(102), titleBand.right - s(24), titleBand.top + s(128)};
        RECT navRect{titleBand.left + s(22), titleBand.bottom - s(34), titleBand.right - s(22), titleBand.bottom - s(12)};

        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, kThemeAccent);
        HGDIOBJ oldFont = SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
        DrawTextW(hdc,
                  L"SIMULADOR DE GESTION FUTBOLISTICA CHILENA",
                  -1,
                  &kickerRect,
                  ((state.currentPage == GuiPage::Saves || state.currentPage == GuiPage::Settings || state.currentPage == GuiPage::Credits) ? DT_CENTER : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, state.heroFont ? state.heroFont : state.titleFont);
        SetTextColor(hdc, RGB(244, 247, 249));
        DrawTextW(hdc,
                  gameWindowTitle().c_str(),
                  -1,
                  &nameRect,
                  ((state.currentPage == GuiPage::Saves || state.currentPage == GuiPage::Settings || state.currentPage == GuiPage::Credits) ? DT_CENTER : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
        SetTextColor(hdc, RGB(188, 209, 220));
        const wchar_t* subtitleText = state.currentPage == GuiPage::MainMenu
            ? L"Portada del manager: continua, abre guardados, configura o entra al juego real desde un solo frontend."
            : (state.currentPage == GuiPage::Settings
                ? L""
                : (state.currentPage == GuiPage::Saves
                    ? L""
                    : L""));
        DrawTextW(hdc, subtitleText, -1, &subtitleRect, ((state.currentPage == GuiPage::Saves || state.currentPage == GuiPage::Settings || state.currentPage == GuiPage::Credits) ? DT_CENTER : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        auto drawChip = [&](const RECT& area, const std::wstring& label, COLORREF fill, COLORREF border) {
            drawRoundedPanel(hdc, area, fill, border, s(12));
            RECT textRect = area;
            textRect.left += s(12);
            textRect.right -= s(12);
            SetTextColor(hdc, RGB(233, 239, 242));
            DrawTextW(hdc, label.c_str(), -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        };

        const int chipGap = s(10);
        const int chipHeight = s(24);
        const int chipWidth = std::max(s(140), static_cast<int>((navRect.right - navRect.left - chipGap * 3) / 4));
        std::vector<std::pair<std::wstring, COLORREF> > chips = {
            {utf8ToWide("Dificultad " + game_settings::difficultyLabel(state.settings.difficulty)), kThemeAccent},
            {utf8ToWide("Velocidad " + game_settings::simulationSpeedLabel(state.settings.simulationSpeed)), kThemeWarning},
            {utf8ToWide("Modo " + game_settings::simulationModeLabel(state.settings.simulationMode)), kThemeAccentBlue},
            {utf8ToWide("Musica " + game_settings::menuMusicModeLabel(state.settings.menuMusicMode)), kThemeAccentGreen}
        };
        for (size_t i = 0; i < chips.size() && state.currentPage != GuiPage::Saves && state.currentPage != GuiPage::Settings && state.currentPage != GuiPage::Credits; ++i) {
            RECT chipRect{
                navRect.left + static_cast<int>(i) * (chipWidth + chipGap),
                navRect.top,
                navRect.left + static_cast<int>(i) * (chipWidth + chipGap) + chipWidth,
                navRect.top + chipHeight
            };
            drawChip(chipRect, chips[i].first, RGB(15, 32, 43), chips[i].second);
        }

        RECT summaryCard = expandedRect(childRectOnParent(state.summaryEdit, state.window),
                                        s(8),
                                        state.currentPage == GuiPage::Saves ? s(16) : s(24));
        RECT detailCard = expandedRect(childRectOnParent(state.detailEdit, state.window),
                                       s(8),
                                       state.currentPage == GuiPage::Saves ? s(16) : s(24));
        RECT newsCard = expandedRect(childRectOnParent(state.newsList, state.window),
                                     s(8),
                                     state.currentPage == GuiPage::Saves ? s(16) : s(24));
        if (state.currentPage == GuiPage::Saves) {
            summaryCard.top += s(6);
            detailCard.top += s(6);
            newsCard.top += s(6);
        }
        RECT statusCard = expandedRect(childRectOnParent(state.statusLabel, state.window), s(6), s(8));
        if (IsWindowVisible(state.summaryEdit)) drawRoundedPanel(hdc, summaryCard, kThemePanel, RGB(40, 64, 79), s(18));
        if (IsWindowVisible(state.detailEdit)) drawRoundedPanel(hdc, detailCard, RGB(15, 27, 37), RGB(44, 72, 90), s(18));
        if (IsWindowVisible(state.newsList)) drawRoundedPanel(hdc, newsCard, RGB(15, 27, 37), RGB(44, 72, 90), s(18));
        if (state.currentPage == GuiPage::Saves) {
            const int previousBkMode = SetBkMode(hdc, TRANSPARENT);
            const COLORREF previousColor = SetTextColor(hdc, kThemeAccent);

            HGDIOBJ previousFont = SelectObject(
                hdc,
                state.sectionFont ? state.sectionFont : state.font
            );

            const auto drawSaveTitle = [&](const RECT& panel,
                                           const wchar_t* title) {
                RECT titleRect{
                    panel.left + s(12),
                    panel.top - s(30),
                    panel.right - s(12),
                    panel.top - s(6)
                };

                DrawTextW(
                    hdc,
                    title,
                    -1,
                    &titleRect,
                    DT_LEFT | DT_VCENTER |
                    DT_SINGLELINE | DT_END_ELLIPSIS
                );
            };

            if (IsWindowVisible(state.newsList)) {
                drawSaveTitle(newsCard, L"Guardados disponibles");
            }

            if (IsWindowVisible(state.detailEdit)) {
                drawSaveTitle(detailCard, L"Detalle del guardado");
            }

            if (IsWindowVisible(state.summaryEdit)) {
                drawSaveTitle(summaryCard, L"Resumen");
            }

            SelectObject(hdc, previousFont);
            SetTextColor(hdc, previousColor);
            SetBkMode(hdc, previousBkMode);
        }
        if (state.currentPage == GuiPage::Credits) {
            const int previousBkMode = SetBkMode(hdc, TRANSPARENT);
            const COLORREF previousColor = SetTextColor(hdc, kThemeAccent);

            HGDIOBJ previousFont = SelectObject(
                hdc,
                state.sectionFont ? state.sectionFont : state.font
            );

            const auto drawCreditsTitle = [&](const RECT& panel,
                                              const wchar_t* title) {
                RECT titleRect{
                    panel.left + s(12),
                    panel.top - s(36),
                    panel.right - s(12),
                    panel.top - s(12)
                };

                DrawTextW(
                    hdc,
                    title,
                    -1,
                    &titleRect,
                    DT_LEFT | DT_VCENTER |
                    DT_SINGLELINE | DT_END_ELLIPSIS
                );
            };

            if (IsWindowVisible(state.newsList)) {
                drawCreditsTitle(newsCard, L"Hoja de ruta");
            }

            if (IsWindowVisible(state.detailEdit)) {
                drawCreditsTitle(detailCard, L"Perfil del manager");
            }

            if (IsWindowVisible(state.summaryEdit)) {
                drawCreditsTitle(summaryCard, L"Panorama de arranque");
            }

            SelectObject(hdc, previousFont);
            SetTextColor(hdc, previousColor);
            SetBkMode(hdc, previousBkMode);
        }
        if (state.currentPage != GuiPage::Saves && state.currentPage != GuiPage::Settings && state.currentPage != GuiPage::Credits) {
            drawRoundedPanel(hdc, statusCard, RGB(11, 23, 31), RGB(39, 65, 79), s(12));
        }
        SelectObject(hdc, oldFont);
        return;
    }

    if (state.layout.dashboardPage && !state.layout.dashboardEmptyState) {
        drawCareerDashboardMetrics(state, hdc, client);
        if (rectHasArea(state.layout.statusBar)) {
            drawRoundedPanel(hdc, state.layout.statusBar, RGB(11, 23, 31), RGB(39, 65, 79), s(12));
        }
        return;
    }

    if (state.currentPage != GuiPage::NewCareer && RectVisible(hdc, &state.layout.topBar)) {
        RECT topBar = state.layout.topBar;
        FillRect(hdc, &topBar, state.headerBrush ? state.headerBrush : state.backgroundBrush);
        drawRoundedPanel(hdc,
                         RECT{s(8), s(8), client.right - s(8), std::max(s(24), static_cast<int>(state.layout.topBar.bottom) - s(12))},
                         state.currentPage == GuiPage::Squad
                             ? RGB(9, 26, 37)
                             : kThemeTopBarPanel,
                         state.currentPage == GuiPage::Squad
                             ? RGB(49, 113, 105)
                             : RGB(28, 53, 65),
                         s(18));
        const bool compact = buildHeaderLayout(state, client).compact;
        if (compact) drawCompactClubHeader(state, hdc, client);
        else drawTopMetrics(state, hdc, client);

        const bool clubStyle = !compact && usesClubPageStyle(state.currentPage);
        if (clubStyle) {
            const HWND fieldLabels[3] = {
                state.divisionLabel,
                state.teamLabel,
                state.managerLabel
            };

            const HWND fieldControls[3] = {
                state.divisionCombo,
                state.teamCombo,
                state.managerEdit
            };

            const COLORREF fieldAccents[3] = {
                RGB(75, 145, 220),
                RGB(91, 215, 163),
                RGB(85, 174, 216)
            };

            for (int index = 0; index < 3; ++index) {

                HWND label = fieldLabels[index];
                HWND control = fieldControls[index];

                if (!label || !control ||
                    !IsWindow(label) ||
                    !IsWindow(control) ||
                    !IsWindowVisible(label) ||
                    !IsWindowVisible(control)) {
                    continue;
                }

                RECT labelScreen{};
                RECT controlScreen{};

                if (!GetWindowRect(label, &labelScreen) ||
                    !GetWindowRect(control, &controlScreen)) {
                    continue;
                }

                POINT labelStart{
                    labelScreen.left, labelScreen.top
                };

                POINT labelEnd{
                    labelScreen.right, labelScreen.bottom
                };

                POINT controlStart{
                    controlScreen.left, controlScreen.top
                };

                POINT controlEnd{
                    controlScreen.right, controlScreen.bottom
                };

                ScreenToClient(state.window, &labelStart);
                ScreenToClient(state.window, &labelEnd);
                ScreenToClient(state.window, &controlStart);
                ScreenToClient(state.window, &controlEnd);

                RECT fieldCard{
                    std::min(labelStart.x, controlStart.x) - s(7),
                    std::min(labelStart.y, controlStart.y) - s(7),
                    std::max(labelEnd.x, controlEnd.x) + s(7),
                    std::max(labelEnd.y, controlEnd.y) + s(7)
                };

                // Evitar que el marco invada el escudo superior.
                const int rightLimit =
                    static_cast<int>(client.right) - s(kClubCardLeftInset + 20);

                if (fieldCard.right > rightLimit ||
                    fieldCard.left < 0 ||
                    fieldCard.top < 0 ||
                    fieldCard.bottom >= s(111) ||
                    fieldCard.right <= fieldCard.left) {
                    continue;
                }

                drawRoundedPanel(
                    hdc,
                    fieldCard,
                    RGB(10, 31, 45),
                    RGB(45, 82, 104),
                    s(8));

                RECT accentBar{
                    fieldCard.left + s(8),
                    fieldCard.bottom - s(4),
                    fieldCard.right - s(8),
                    fieldCard.bottom - s(2)
                };

                HBRUSH accentBrush =
                    CreateSolidBrush(fieldAccents[index]);

                if (accentBrush) {
                    FillRect(hdc, &accentBar, accentBrush);
                    DeleteObject(accentBrush);
                }
            }
        }

        if (clubStyle &&
            state.managerEdit &&
            IsWindow(state.managerEdit) &&
            IsWindowVisible(state.managerEdit)) {

            RECT managerScreen{};

            if (GetWindowRect(state.managerEdit, &managerScreen)) {
                POINT topLeft{
                    managerScreen.left,
                    managerScreen.top
                };

                POINT bottomRight{
                    managerScreen.right,
                    managerScreen.bottom
                };

                ScreenToClient(state.window, &topLeft);
                ScreenToClient(state.window, &bottomRight);

                RECT managerCard{
                    topLeft.x - s(106),
                    topLeft.y - s(8),
                    bottomRight.x + s(7),
                    bottomRight.y + s(4)
                };

                const int crestLeft =
                    static_cast<int>(client.right) - s(kClubCardLeftInset);

                if (managerCard.left >= s(10) &&
                    managerCard.right <= crestLeft - s(10) &&
                    managerCard.top >= s(5) &&
                    managerCard.bottom < s(111) &&
                    managerCard.right > managerCard.left) {

                    drawRoundedPanel(
                        hdc,
                        managerCard,
                        RGB(10, 31, 45),
                        RGB(45, 82, 104),
                        s(8));

                    RECT accent{
                        managerCard.left + s(8),
                        managerCard.bottom - s(3),
                        managerCard.right - s(8),
                        managerCard.bottom - s(1)
                    };

                    HBRUSH brush = CreateSolidBrush(
                        RGB(85, 174, 216));

                    if (brush) {
                        FillRect(hdc, &accent, brush);
                        DeleteObject(brush);
                    }
                }
            }
        }

        if (clubStyle &&
            client.right >= s(1500) &&
            state.newCareerButton &&
            IsWindow(state.newCareerButton)) {

            RECT buttonRect{};

            if (GetWindowRect(
                    state.newCareerButton,
                    &buttonRect)) {

                POINT buttonPosition{
                    buttonRect.left,
                    buttonRect.top
                };

                ScreenToClient(
                    state.window,
                    &buttonPosition);

                RECT labelRect{
                    s(24),
                    buttonPosition.y,
                    s(338),
                    buttonPosition.y + s(38)
                };

                const int saved = SaveDC(hdc);

                if (saved > 0) {
                    SetBkMode(hdc, TRANSPARENT);
                    SetTextColor(
                        hdc,
                        RGB(106, 214, 174));

                    SelectObject(
                        hdc,
                        state.sectionFont
                            ? state.sectionFont
                            : static_cast<HFONT>(
                                GetStockObject(
                                    DEFAULT_GUI_FONT)));

                    DrawTextW(
                        hdc,
                        L"ACCIONES DEL CLUB",
                        -1,
                        &labelRect,
                        DT_LEFT | DT_VCENTER |
                        DT_SINGLELINE |
                        DT_NOPREFIX);

                    RestoreDC(hdc, saved);
                }
            }
        }

        if (clubStyle && state.career.myTeam) {
            // Club y Manager pueden estar en filas distintas.
            const LONG fieldRight = std::max(
                childRectOnParent(state.teamCombo, state.window).right,
                childRectOnParent(state.managerEdit, state.window).right);
            RECT identityCard{
                std::max(client.right - s(kClubCardLeftInset), fieldRight + s(14)),
                s(10),
                client.right - s(kClubCardRightInset),
                s(78)
            };

            if (identityCard.right - identityCard.left >= s(212)) {

                drawRoundedPanel(
                    hdc,
                    identityCard,
                    RGB(9, 29, 41),
                    RGB(46, 104, 101),
                    s(11));

                RECT crestRect{
                    identityCard.left + s(9),
                    identityCard.top + s(5),
                    identityCard.left + s(66),
                    identityCard.bottom - s(5)
                };

                drawDashboardClubCrest(
                    hdc,
                    crestRect,
                    state.career.myTeam->name);

                const std::wstring clubName =
                    utf8ToWide(
                        state.career.myTeam->name);

                const std::wstring divisionName =
                    utf8ToWide(
                        divisionDisplay(
                            state.career.myTeam->division));

                std::wstring section = utf8ToWide(pageTitleFor(state.currentPage));
                CharUpperBuffW(section.data(), static_cast<DWORD>(section.size()));
                const std::wstring subtitle = section + L"  |  " + divisionName;

                RECT titleRect{
                    identityCard.left + s(78),
                    identityCard.top + s(8),
                    identityCard.right - s(10),
                    identityCard.top + s(34)
                };

                RECT subtitleRect{
                    identityCard.left + s(78),
                    identityCard.top + s(35),
                    identityCard.right - s(10),
                    identityCard.bottom - s(6)
                };

                const int saved = SaveDC(hdc);

                if (saved > 0) {
                    SetBkMode(hdc, TRANSPARENT);

                    HGDIOBJ previousFont = SelectObject(
                        hdc,
                        state.sectionFont
                            ? state.sectionFont
                            : static_cast<HFONT>(
                                GetStockObject(
                                    DEFAULT_GUI_FONT)));

                    SetTextColor(
                        hdc,
                        RGB(243, 249, 252));

                    DrawTextW(
                        hdc,
                        clubName.c_str(),
                        -1,
                        &titleRect,
                        DT_LEFT |
                        DT_VCENTER |
                        DT_SINGLELINE |
                        DT_END_ELLIPSIS |
                        DT_NOPREFIX);

                    SelectObject(
                        hdc,
                        state.font
                            ? state.font
                            : static_cast<HFONT>(
                                GetStockObject(
                                    DEFAULT_GUI_FONT)));

                    SetTextColor(
                        hdc,
                        RGB(104, 216, 171));

                    DrawTextW(
                        hdc,
                        subtitle.c_str(),
                        -1,
                        &subtitleRect,
                        DT_LEFT |
                        DT_VCENTER |
                        DT_SINGLELINE |
                        DT_END_ELLIPSIS |
                        DT_NOPREFIX);

                    SelectObject(hdc, previousFont);
                    RestoreDC(hdc, saved);
                }
            }
        }

    }
    if (state.currentPage != GuiPage::NewCareer && RectVisible(hdc, &state.layout.sideMenu)) {
        // FOOTBALLITO_SQUAD_CHROME_238
        // Modernizar el marco lateral sin mover sus controles.
        drawRoundedPanel(
            hdc,
            state.layout.sideMenu,
            state.currentPage == GuiPage::Squad
                ? RGB(9, 24, 34)
                : RGB(12, 23, 31),
            state.currentPage == GuiPage::Squad
                ? RGB(46, 115, 107)
                : RGB(34, 57, 70),
            s(18));
    }
    drawRoundedPanel(hdc, state.layout.contentShell, kThemeShell, RGB(32, 53, 66), s(22));
    if (rectHasArea(state.layout.statusBar)) {
        drawRoundedPanel(hdc, state.layout.statusBar, RGB(11, 23, 31), RGB(39, 65, 79), s(12));
    }

    if (state.currentPage == GuiPage::Tactics &&
        rectHasArea(state.layout.tacticsEditorPanel)) {

        ScopedClipRect tacticsEditorClip(
            hdc,
            state.layout.scrollViewport);

        drawRoundedPanel(
            hdc,
            state.layout.tacticsEditorPanel,
            RGB(13, 29, 39),
            RGB(49, 91, 111),
            s(18));

        RECT editorTitle =
            shrinkRect(
                state.layout.tacticsEditorPanel,
                s(14),
                s(8));

        editorTitle.bottom =
            std::min(
                editorTitle.bottom,
                editorTitle.top + s(20));

        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(109, 211, 185));

        HGDIOBJ oldEditorFont =
            SelectObject(
                hdc,
                state.sectionFont
                    ? state.sectionFont
                    : state.font);

        DrawTextW(
            hdc,
            L"CENTRO TACTICO  |  PLAN PERSONALIZADO",
            -1,
            &editorTitle,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(hdc, oldEditorFont);
    }

    auto drawScrollableChrome = [&]() {
        if (state.currentPage == GuiPage::Youth) drawYouthOverview(state, hdc);
        if (rectHasArea(state.layout.summaryPanel.outer) && IsWindowVisible(state.summaryEdit)) {
            drawRoundedPanel(hdc, state.layout.summaryPanel.outer, kThemePanel, RGB(40, 64, 79), s(16));
        }
        if (rectHasArea(state.layout.primaryPanel.outer) && (IsWindowVisible(state.tableList) || state.currentPage == GuiPage::Tactics)) {
            drawRoundedPanel(hdc, state.layout.primaryPanel.outer, kThemePanel, RGB(40, 64, 79), s(16));
        }
        if (rectHasArea(state.layout.secondaryPanel.outer) && IsWindowVisible(state.squadList)) {
            drawRoundedPanel(hdc, state.layout.secondaryPanel.outer, kThemePanel, RGB(40, 64, 79), s(16));
        }
        if (rectHasArea(state.layout.footerPanel.outer) && IsWindowVisible(state.transferList)) {
            drawRoundedPanel(hdc, state.layout.footerPanel.outer, kThemePanel, RGB(40, 64, 79), s(16));
        }
        if (rectHasArea(state.layout.detailPanel.outer) && IsWindowVisible(state.detailEdit)) {
            drawRoundedPanel(hdc, state.layout.detailPanel.outer, RGB(15, 27, 37), RGB(44, 72, 90), s(16));
        }
        if (rectHasArea(state.layout.newsPanel.outer) && IsWindowVisible(state.newsList)) {
            drawRoundedPanel(hdc, state.layout.newsPanel.outer, RGB(15, 27, 37), RGB(44, 72, 90), s(16));
        }
        if (state.currentPage == GuiPage::Dashboard && rectHasArea(state.layout.spotlightBand)) {
            drawDashboardSpotlights(state, hdc, state.layout.spotlightBand);
        } else if (pageUsesInsightStrip(state) && rectHasArea(state.layout.spotlightBand)) {
            drawContextSpotlights(state, hdc, state.layout.spotlightBand);
        }
        if (rectHasArea(state.layout.contextCard)) {
            drawContextTeamLogo(state, hdc);
        }
    };

    if (rectHasArea(state.layout.scrollViewport)) {
        ScopedClipRect scrollClip(hdc, state.layout.scrollViewport);
        drawScrollableChrome();
    } else {
        drawScrollableChrome();
    }

    if (state.currentPage != GuiPage::NewCareer) {
        RECT menuTitle = state.layout.sideMenuTitle;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, kThemeMuted);
        HGDIOBJ oldFont = SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
        DrawTextW(hdc, L"Secciones", -1, &menuTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldFont);
    }

    if (state.currentPage == GuiPage::Tactics) {
        RECT boardRect = shrinkRect(state.layout.primaryPanel.body, s(2), s(2));
        if (rectHasArea(boardRect)) {
            ScopedClipRect boardViewportClip(
                hdc,
                state.layout.scrollViewport);
            ScopedClipRect boardClip(
                hdc,
                state.layout.primaryPanel.body);
            if (RectVisible(hdc, &boardRect)) drawTacticsBoard(state, hdc);
        }
    }
}

}  // namespace gui_win32

#endif
