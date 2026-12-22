#include "gui/gui_dialogs.h"
#include "engine/player_identity.h"
#include "career/team_management.h"
#include "career/season_cup.h"
#include "career/league_fixture_dates.h"
#ifdef _WIN32
#include "gui/gui_internal.h"
#include "gui/gui_view_builders.h"
#include "development/training_impact_system.h"
#include "transfers/transfer_market.h"
#include "utils/utils.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace gui_win32::dialogs {
namespace {

constexpr COLORREF edge = RGB(39, 69, 82);
constexpr COLORREF mint = RGB(84, 221, 161);
constexpr COLORREF blue = RGB(108, 175, 250);
constexpr COLORREF red = RGB(255, 132, 127);
constexpr int headerHeight = 62;
constexpr int saleList = 8811;
constexpr int messageBody = 8812;
constexpr int filterQuery = 8820;
constexpr int filterReset = 8821;
constexpr int filterFirst = 8830;
constexpr int comparisonTable = 8850;
constexpr int sheetBody = 8860;
constexpr int newerSeasons = 8861;
constexpr int olderSeasons = 8862, sheetProfile = 8863;
constexpr int lineupCard = 8870, lineupSave = 8872, lineupLoad = 8874, lineupHint = 8876;
constexpr int lineupCompare = 8877, lineupStats = 8878;
constexpr int opponentBody = 8880;
constexpr int trainingBody = 8890, trainingFirst = 8891;
constexpr int seasonsPerPage = 4;
constexpr UINT_PTR frameId = 0xF100;

RECT workArea(HWND owner) {
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor)) return monitor.rcWork;
    RECT area{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    return area;
}

std::wstring caption(HWND window) {
    std::wstring value(GetWindowTextLengthW(window) + 1, L'\0');
    value.resize(GetWindowTextW(window, value.data(), static_cast<int>(value.size())));
    return value;
}

HFONT font(int pixels, int weight) {
    return CreateFontW(-pixels, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH, L"Segoe UI");
}

void fill(HDC dc, RECT r, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void text(HDC dc, RECT r, const std::wstring& value, HFONT face, COLORREF color, UINT align = DT_LEFT) {
    auto old = SelectObject(dc, face);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, value.c_str(), -1, &r, align | DT_NOPREFIX | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(dc, old);
}

struct Frame {
    Panel panel;
    double scale;
    int px(int n) const { return static_cast<int>(std::lround(n * scale)); }
    int top() const { return panel == Panel::Edit ? 1 : panel == Panel::Main ? px(31) : px(headerHeight); }
    HFONT regular = font(px(15), FW_NORMAL);
    HFONT bold = font(px(15), FW_SEMIBOLD);
    HFONT small = font(px(12), FW_BOLD);
    HFONT heading = font(px(21), FW_SEMIBOLD);
    HBRUSH surface = CreateSolidBrush(kThemePanel);
    HBRUSH input = CreateSolidBrush(kThemeInput);
    HWND primary = nullptr;
    int hover = 0;
    Frame(Panel p, double s) : panel(p), scale(s) {}
    ~Frame() {
        for (HFONT face : {regular, bold, small, heading}) DeleteObject(face);
        DeleteObject(surface);
        DeleteObject(input);
    }
    bool resizable() const {
        return panel == Panel::Main || panel == Panel::Summary || panel == Panel::Archive || panel == Panel::Report;
    }
    COLORREF accent() const {
        switch (panel) {
            case Panel::Error: return red;
            case Panel::Warning: case Panel::Question: return kThemeAccent;
            case Panel::Notice: case Panel::Archive: case Panel::World: case Panel::Report: return blue;
            default: return mint;
        }
    }
    const wchar_t* section() const {
        switch (panel) {
            case Panel::Notice: return L"INFORMACI\u00d3N";
            case Panel::Warning: return L"AVISO";
            case Panel::Question: return L"CONFIRMACI\u00d3N";
            case Panel::Error: return L"ERROR";
            case Panel::Job: return L"CARRERA";
            case Panel::Archive: case Panel::World: return L"HISTORIAL";
            case Panel::Summary: case Panel::Report: return L"PARTIDO";
            case Panel::Renewal: return L"PLANTILLA";
            case Panel::Cups: return L"COPAS";
            case Panel::Ceremony: return L"PREMIACIÓN";
            case Panel::TeamDuties: return L"TÁCTICAS";
            case Panel::PlayerProfile: return L"PLANTILLA";
            case Panel::PlayerSheet: return L"FICHA DEL JUGADOR";
            case Panel::IndividualTraining: return L"ENTRENAMIENTO INDIVIDUAL";
            case Panel::LineupPresets:
            case Panel::Opponent: return L"TÁCTICAS";
            default: return L"FICHAJES";
        }
    }
};

int windowHit(HWND window, const Frame& frame, LPARAM lp) {
    RECT r{};
    GetWindowRect(window, &r);
    const int x = static_cast<short>(LOWORD(lp)) - r.left;
    const int y = static_cast<short>(HIWORD(lp)) - r.top;
    const int w = r.right - r.left;
    const int h = r.bottom - r.top;
    if (frame.resizable() && !IsZoomed(window)) {
        const int grip = frame.px(5);
        if (y < grip) return x < grip ? HTTOPLEFT : x >= w - grip ? HTTOPRIGHT : HTTOP;
        if (y >= h - grip) return x < grip ? HTBOTTOMLEFT : x >= w - grip ? HTBOTTOMRIGHT : HTBOTTOM;
        if (x < grip) return HTLEFT;
        if (x >= w - grip) return HTRIGHT;
    }
    if (y >= frame.top()) return HTNOWHERE;
    if (frame.panel == Panel::Main) {
        if (x >= w-frame.px(44)) return HTCLOSE;
        if (x >= w-frame.px(88)) return HTMAXBUTTON;
        if (x >= w-frame.px(132)) return HTMINBUTTON;
        return HTCAPTION;
    }
    if (y >= frame.px(13) && y < frame.px(49)) {
        if (x >= w - frame.px(52) && x < w - frame.px(16)) return HTCLOSE;
        if (frame.resizable() && x >= w - frame.px(94) && x < w - frame.px(58)) return HTMAXBUTTON;
    }
    return HTCAPTION;
}

void paintHeader(HWND window, const Frame& frame, HDC supplied = nullptr) {
    RECT bounds{};
    GetWindowRect(window, &bounds);
    const int w = bounds.right - bounds.left, h = bounds.bottom - bounds.top;
    if (w <= 2 || h <= 2 || IsIconic(window)) return;
    HDC dc = supplied ? supplied : GetWindowDC(window);
    if (!dc) return;
    const int saved = SaveDC(dc);
    auto s = [&](int n){ return frame.px(n); };
    const int top = frame.top();
    fill(dc, {0, 0, w, top}, kThemeHeader);
    fill(dc, {0, 0, w, 1}, edge);
    fill(dc, {0, 0, 1, h}, edge);
    fill(dc, {w-1, 0, w, h}, edge);
    fill(dc, {0, h-1, w, h}, edge);
    fill(dc, {0, top-1, w, top}, edge);
    if (frame.panel == Panel::Edit) {
        RestoreDC(dc, saved);
        if (!supplied) ReleaseDC(window,dc);
        return;
    }
    const bool main = frame.panel == Panel::Main;
    if (main) {
        const auto icon = reinterpret_cast<HICON>(GetClassLongPtrW(window,GCLP_HICONSM));
        if (icon) DrawIconEx(dc,s(11),s(6),icon,s(19),s(19),0,nullptr,DI_NORMAL);
        text(dc, {s(39), 0, w-s(136), top}, gameWindowTitle(), frame.small, mint);
    } else {
        fill(dc, {s(17), s(13), s(20), s(49)}, frame.accent());
        const int right = w - s(frame.resizable() ? 104 : 62);
        auto title = caption(window);
        const std::wstring prefix = gameWindowTitle() + L" - ";
        if (title.find(prefix) == 0) title.erase(0, prefix.size());
        if (title.empty()) title = gameWindowTitle();
        const std::wstring eyebrow = title == gameWindowTitle() ? frame.section()
            : gameWindowTitle() + L"   /   " + frame.section();
        text(dc, {s(31), s(7), right, s(26)}, eyebrow, frame.small, frame.accent());
        text(dc, {s(30), s(24), right, s(54)}, title, frame.heading, kThemeText);
    }
    for (int hit : {HTCLOSE, HTMAXBUTTON, HTMINBUTTON}) {
        if (hit == HTMINBUTTON && !main) continue;
        if (hit == HTMAXBUTTON && !frame.resizable()) continue;
        const int x = w - s(main ? (hit == HTCLOSE ? 44 : hit == HTMAXBUTTON ? 88 : 132)
                                 : (hit == HTCLOSE ? 52 : 94));
        RECT button = main ? RECT{x,1,x+s(44),top-1} : RECT{x, s(13), x + s(36), s(49)};
        const bool hovered = frame.hover == hit;
        if (main) fill(dc,button,hovered ? (hit==HTCLOSE ? RGB(143,45,54) : edge) : kThemeHeader);
        else drawRoundedPanel(dc, button, hovered ? (hit == HTCLOSE ? RGB(95,38,49) : kThemeSelection)
                                              : kThemePanelAlt, hovered ? frame.accent() : edge, s(10));
        HPEN pen = CreatePen(PS_SOLID, std::max(1,s(2)), hovered ? kThemeText : RGB(177,202,216));
        auto old = SelectObject(dc, pen);
        const int cx = x+s(main ? 22 : 18), cy = top/2, d = s(main ? 5 : 6);
        if (hit == HTCLOSE) {
            MoveToEx(dc, cx-d, cy-d, nullptr); LineTo(dc, cx+d, cy+d);
            MoveToEx(dc, cx-d, cy+d, nullptr); LineTo(dc, cx+d, cy-d);
        } else if (hit == HTMINBUTTON) {
            MoveToEx(dc,cx-d,cy,nullptr); LineTo(dc,cx+d,cy);
        } else {
            auto brush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
            Rectangle(dc, cx-d, cy-d, cx+d+1, cy+d+1);
            if (IsZoomed(window)) {
                MoveToEx(dc, cx-d, cy-d+3, nullptr); LineTo(dc, cx+d, cy-d+3);
            }
            SelectObject(dc, brush);
        }
        SelectObject(dc, old);
        DeleteObject(pen);
    }
    RestoreDC(dc, saved);
    if (!supplied) ReleaseDC(window, dc);
}

void drawButton(const DRAWITEMSTRUCT& item, const Frame& frame) {
    const bool option = (frame.panel == Panel::TransferFilters && item.CtlID >= filterFirst) ||
                        (frame.panel == Panel::IndividualTraining && item.CtlID >= trainingFirst);
    const bool checked = option && GetWindowLongPtrW(item.hwndItem, GWLP_USERDATA);
    const bool primary = item.hwndItem == frame.primary || checked ||
        (frame.panel == Panel::LineupPresets && (item.CtlID == lineupLoad || item.CtlID == lineupLoad + 1));
    const bool enabled = !(item.itemState & ODS_DISABLED);
    const bool pressed = item.itemState & ODS_SELECTED;
    const bool focus = item.itemState & ODS_FOCUS;
    POINT pointer{};
    GetCursorPos(&pointer);
    ScreenToClient(item.hwndItem, &pointer);
    const bool hot = enabled && (pressed || PtInRect(&item.rcItem, pointer));
    const COLORREF accent = primary ? mint : blue;
    const COLORREF bg = !enabled ? RGB(24,34,42) :
        primary ? (pressed ? RGB(14,61,48) : hot ? RGB(19,108,76) : RGB(14,76,58)) :
                  (pressed ? kThemeInput : hot ? RGB(32,57,77) : kThemePanelAlt);
    fill(item.hDC, item.rcItem, kThemePanel);
    drawRoundedPanel(item.hDC, item.rcItem, bg, enabled && (hot || focus) ? accent :
                     primary && enabled ? kThemeAccentGreen : edge, frame.px(11));
    RECT label = item.rcItem;
    if (pressed) OffsetRect(&label, 0, 1);
    const auto title = (checked ? L"\u2713  " : L"") + caption(item.hwndItem);
    text(item.hDC, label, title, frame.bold, enabled ? kThemeText : kThemeMuted, DT_CENTER);
    if (enabled && focus) fill(item.hDC, {frame.px(10),label.bottom-3,label.right-frame.px(10),label.bottom-1},accent);
}

LRESULT CALLBACK buttonProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR) {
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(hwnd, buttonProc, id);
    if (msg == WM_MOUSEMOVE) {
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
        TrackMouseEvent(&track);
        InvalidateRect(hwnd, nullptr, FALSE);
    }
    if (msg == WM_MOUSELEAVE) InvalidateRect(hwnd, nullptr, FALSE);
    if (msg == WM_GETDLGCODE) return DLGC_BUTTON | DLGC_DEFPUSHBUTTON;
    if (msg == BM_SETSTYLE) return 0;
    return DefSubclassProc(hwnd, msg, wp, lp);
}

void drawRow(const DRAWITEMSTRUCT& item, const Frame& frame) {
    RECT r = item.rcItem;
    const bool selected = item.itemState & ODS_SELECTED;
    fill(item.hDC, r, selected ? RGB(14,69,57) : (item.itemID % 2 ? kThemePanelAlt : kThemeInput));
    if (item.itemID == static_cast<UINT>(-1)) return;
    if (selected) fill(item.hDC, {r.left, r.top, r.left+frame.px(3), r.bottom}, mint);
    const LRESULT len = SendMessageW(item.hwndItem, LB_GETTEXTLEN, item.itemID, 0);
    if (len < 0) return;
    std::wstring line(static_cast<size_t>(len)+1, L'\0');
    SendMessageW(item.hwndItem, LB_GETTEXT, item.itemID, reinterpret_cast<LPARAM>(line.data()));
    line.resize(static_cast<size_t>(len));
    r.left += frame.px(12);
    r.right -= frame.px(12);
    if (item.CtlID == saleList) {
        const auto a = line.find(L'\t'), b = line.rfind(L'\t');
        const bool unavailable = !SendMessageW(item.hwndItem, LB_GETITEMDATA, item.itemID, 0);
        const auto color = unavailable ? kThemeMuted : selected ? mint : kThemeText;
        text(item.hDC, {r.left, r.top, r.left+frame.px(66), r.bottom}, line.substr(0,a),frame.small,unavailable?kThemeMuted:blue);
        text(item.hDC, {r.left+frame.px(70), r.top, r.right-frame.px(146), r.bottom},
             line.substr(a+1,b-a-1),frame.bold,color);
        text(item.hDC, r,line.substr(b+1),frame.bold,unavailable?kThemeMuted:kThemeAccent,DT_RIGHT);
    } else {
        text(item.hDC,r,line,frame.regular,selected ? mint : kThemeText);
    }
}

bool isType(HWND hwnd, const wchar_t* type) {
    wchar_t name[32]{};
    GetClassNameW(hwnd, name, 32);
    return lstrcmpiW(name, type) == 0;
}

struct TrainingView {
    const Player& player;
    const std::vector<development::IndividualPlan>& plans;
    development::TrainingAdvice advice;
    int choice = 0;
};

void drawTraining(const DRAWITEMSTRUCT& item, const Frame& frame, const TrainingView& view) {
    HDC dc = item.hDC;
    const int saved = SaveDC(dc);
    const auto box = [&](int x, int y, int w, int h) {
        return RECT{frame.px(x), frame.px(y), frame.px(x+w), frame.px(y+h)};
    };
    const auto paragraph = [&](int y, const std::string& value) {
        RECT area = box(18,y,468,48);
        SelectObject(dc,frame.regular);
        SetTextColor(dc,kThemeText);
        SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,utf8ToWide(value).c_str(),-1,&area,DT_LEFT|DT_WORDBREAK|DT_NOPREFIX);
    };
    const auto& p = view.player;
    const auto& choice = view.plans[view.choice];
    const auto* advice = development::individualPlan(p,view.advice.plan);
    fill(dc,item.rcItem,kThemePanel);
    fill(dc,box(0,0,504,72),kThemeInput);
    const auto metric = [&](int left, const wchar_t* title, int value, COLORREF color) {
        text(dc,box(left,9,126,20),title,frame.small,kThemeMuted,DT_CENTER);
        text(dc,box(left,30,126,32),std::to_wstring(value),frame.heading,color,DT_CENTER);
    };
    metric(0,L"MEDIA",p.skill,mint);
    metric(126,L"POTENCIAL",p.potential,blue);
    metric(252,L"RESISTENCIA",p.stamina,kThemeText);
    metric(378,L"FORMA",p.currentForm,kThemeText);
    fill(dc,box(0,83,504,117),kThemePanelAlt);
    fill(dc,box(0,83,4,117),blue);
    text(dc,box(18,92,464,19),L"CONSEJO DEL CUERPO TÉCNICO",frame.small,blue);
    text(dc,box(18,112,464,27),advice ? utf8ToWide(advice->label) : L"Plan general",frame.heading,kThemeText);
    paragraph(145,view.advice.reason);
    fill(dc,box(0,211,504,138),kThemePanelAlt);
    fill(dc,box(0,211,4,138),mint);
    text(dc,box(18,220,464,19),L"PLAN SELECCIONADO",frame.small,mint);
    text(dc,box(18,241,464,27),utf8ToWide(choice.label),frame.heading,kThemeText);
    paragraph(273,choice.description);
    const bool aligned = development::individualGrowthBonus(p,choice.key) > 0;
    const bool general = choice.key == "Equilibrado";
    const auto hint = p.injured ? L"El trabajo queda en pausa durante la lesión." :
        p.skill >= p.potential ? L"Sin margen para subir su media por ahora." :
        general ? L"Desarrollo general del jugador." :
        aligned ? L"Favorece su progresión en el entrenamiento semanal." :
                  L"En su posición este plan no da ventaja semanal.";
    text(dc,box(18,315,468,25),hint,frame.bold,aligned && !p.injured && p.skill < p.potential ? mint : kThemeMuted);
    RestoreDC(dc,saved);
}

struct SheetView {
    const PlayerSheet& player;
    int offset = 0;
    int rows() const { return std::min(seasonsPerPage, static_cast<int>(player.seasons.size())); }
    int height() const { return 420 + 30 * rows(); }
};

void drawProgress(HDC dc, const Frame& frame, const PlayerSheet& player) {
    const auto px = [&](int n){ return frame.px(n); };
    const auto& samples = player.progress;
    const auto& first = samples.front();
    const auto& last = samples.back();
    const auto label = [&](int x, int y, int w, const std::wstring& value, HFONT font,
                           COLORREF color, UINT align = DT_LEFT) {
        text(dc,{px(x),px(y),px(x+w),px(y+22)},value,font,color,align);
    };
    label(432,89,236,L"Evoluci\u00f3n semanal",frame.bold,kThemeText);
    label(650,89,156,L"Temporada " + std::to_wstring(player.seasons.front().season),frame.small,kThemeMuted,DT_RIGHT);
    if (samples.size() == 1) {
        label(432,136,374,L"Primera medici\u00f3n   \u00b7   Semana " + std::to_wstring(last.week),frame.bold,blue);
        label(432,173,180,L"Media  " + utf8ToWide(last.skill.label()),frame.bold,mint);
        label(612,173,194,L"Potencial  " + utf8ToWide(player.potential.label()),frame.bold,kThemeAccent,DT_RIGHT);
        fill(dc,{px(432),px(205),px(806),px(214)},edge);
        fill(dc,{px(432),px(205),px(432+374*last.skill.low/100),px(214)},mint);
        const int target = px(432+374*player.potential.high/100);
        fill(dc,{target-px(2),px(200),target+px(2),px(219)},kThemeAccent);
        label(432,243,374,L"Al avanzar una semana ver\u00e1s los cambios",frame.regular,kThemeMuted);
        label(432,265,374,L"de media y forma del jugador.",frame.regular,kThemeMuted);
        return;
    }

    const auto change = [](PlayerSheet::Rating a, PlayerSheet::Rating b) {
        if (a.low != a.high || b.low != b.high) return std::wstring(L" estimada");
        const int n = b.low - a.low;
        return (n > 0 ? L"  +" : L"  ") + std::to_wstring(n);
    };
    label(432,119,173,L"Media" + change(first.skill,last.skill),frame.bold,mint);
    label(615,119,191,L"Forma" + change(first.form,last.form),frame.bold,blue);
    int low = 100, high = 0;
    for (const auto& point : samples) {
        low = std::min({low,point.skill.low,point.form.low});
        high = std::max({high,point.skill.high,point.form.high});
    }
    low = std::max(0,(low-5)/10*10);
    high = std::min(100,(high+14)/10*10);
    const auto x = [&](int week) { return px(467 + (week-first.week)*323/(last.week-first.week)); };
    const auto y = [&](int value) { return px(265 - (value-low)*106/std::max(1,high-low)); };
    for (int tick : {low,(low+high)/2,high}) {
        const int pos = y(tick);
        text(dc,{px(425),pos-px(10),px(457),pos+px(10)},std::to_wstring(tick),frame.small,kThemeMuted,DT_RIGHT);
        fill(dc,{px(466),pos,px(796),pos+1},edge);
    }
    const size_t stride = (samples.size()+4)/6;
    for (size_t i=0; i<samples.size(); ++i) {
        if (i!=0 && (samples.size()-1-i)%stride) continue;
        const int mid=x(samples[i].week);
        text(dc,{mid-px(19),px(274),mid+px(19),px(302)},L"S"+std::to_wstring(samples[i].week),
             frame.small,kThemeMuted,DT_CENTER);
    }
    auto plot = [&](auto member, COLORREF color, COLORREF band) {
        std::vector<POINT> points;
        const bool estimated = (last.*member).low != (last.*member).high;
        for (const auto& sample : samples) points.push_back({x(sample.week),y((sample.*member).low)});
        if (estimated) {
            // La banda representa el intervalo de scouting sin marcar el valor interno.
            for (auto it=samples.rbegin(); it!=samples.rend(); ++it) {
                points.push_back({x(it->week),y(((*it).*member).high)});
            }
            auto pen = CreatePen(PS_SOLID,1,color);
            auto oldPen = SelectObject(dc,pen);
            auto oldBrush = SelectObject(dc,GetStockObject(DC_BRUSH));
            SetDCBrushColor(dc,band);
            Polygon(dc,points.data(),static_cast<int>(points.size()));
            SelectObject(dc,oldBrush);
            SelectObject(dc,oldPen);
            DeleteObject(pen);
            return;
        }
        auto pen = CreatePen(PS_SOLID,px(2),color);
        auto oldPen = SelectObject(dc,pen);
        Polyline(dc,points.data(),static_cast<int>(points.size()));
        SelectObject(dc,oldPen);
        DeleteObject(pen);
        for (auto point : points) {
            const int r=px(3);
            fill(dc,{point.x-r,point.y-r,point.x+r,point.y+r},color);
        }
    };
    plot(&PlayerSheet::Sample::form,blue,RGB(25,68,102));
    plot(&PlayerSheet::Sample::skill,mint,RGB(12,85,67));
}

// Banderas pequeñas dibujadas en GDI. Windows no siempre combina los emojis regionales.
bool drawNation(HDC dc,const Frame& frame,const std::string& country) {
    const auto px=[&](int v){return frame.px(v);};
    const auto rect=[&](int x,int y,int w,int h,COLORREF c) {
        fill(dc,{px(16+x),px(76+y),px(16+x+w),px(76+y+h)},c);
    };
    const auto star=[&](int x,int y,COLORREF color) {
        text(dc,{px(16+x),px(76+y),px(28+x),px(88+y)},L"★",frame.small,color,DT_CENTER);
    };
    const COLORREF white=RGB(255,255,255),scarlet=RGB(214,37,49),navy=RGB(18,62,143),
                   sky=RGB(107,185,237),yellow=RGB(255,207,45),green=RGB(22,146,73);
    const auto stripes=[&](COLORREF a,COLORREF b,COLORREF c) {
        rect(0,0,30,6,a); rect(0,6,30,6,b); rect(0,12,30,6,c);
    };
    const auto vertical=[&](COLORREF a,COLORREF b,COLORREF c) {
        rect(0,0,10,18,a); rect(10,0,10,18,b); rect(20,0,10,18,c);
    };
    if (country=="Chile") {
        rect(0,0,30,9,white); rect(0,9,30,9,scarlet); rect(0,0,10,9,navy); star(-1,-1,white);
    } else if (country=="Argentina") {
        stripes(sky,white,sky); rect(13,7,4,4,yellow);
    } else if (country=="Uruguay") {
        rect(0,0,30,18,white);
        for (int i=2;i<18;i+=4) rect(0,i,30,2,navy);
        rect(0,0,10,10,white); star(-1,-1,RGB(230,161,12));
    } else if (country=="Brasil") {
        rect(0,0,30,18,green);
        for (int i=0;i<7;++i) rect(3+i*2,8-i,24-i*4,2+2*i,yellow);
        rect(12,6,6,6,navy);
    } else if (country=="Perú") vertical(scarlet,white,scarlet);
    else if (country=="Bolivia") stripes(scarlet,yellow,green);
    else if (country=="Paraguay") { stripes(scarlet,white,navy); rect(14,8,2,2,green); }
    else if (country=="Colombia" || country=="Ecuador") {
        rect(0,0,30,9,yellow); rect(0,9,30,5,navy); rect(0,14,30,4,scarlet);
        if (country=="Ecuador") rect(13,6,4,6,RGB(115,84,48));
    } else if (country=="Venezuela") {
        stripes(yellow,navy,scarlet);
        for (int i=0;i<8;++i) rect(8+2*i,8,1,1,white);
    } else if (country=="España") { stripes(scarlet,yellow,scarlet); rect(0,4,30,10,yellow); }
    else if (country=="México") { vertical(green,white,scarlet); rect(13,8,4,3,RGB(125,93,50)); }
    else if (country=="Italia") vertical(green,white,scarlet);
    else if (country=="Francia") vertical(navy,white,scarlet);
    else if (country=="Alemania") stripes(RGB(0,0,0),scarlet,yellow);
    else if (country=="Portugal") { rect(0,0,30,18,scarlet); rect(0,0,12,18,green); star(6,3,yellow); }
    else if (country=="Estados Unidos") {
        rect(0,0,30,18,white);
        for (int i=0;i<18;i+=3) rect(0,i,30,2,scarlet);
        rect(0,0,13,10,navy); star(0,-1,white);
    } else if (country=="Panamá") {
        rect(0,0,30,18,white); rect(15,0,15,9,scarlet); rect(0,9,15,9,navy);
        star(2,-1,navy); star(17,7,scarlet);
    } else return false;
    return true;
}

void drawPlayerSheet(const DRAWITEMSTRUCT& item, const Frame& frame, const SheetView& view) {
    HDC dc = item.hDC;
    const int saved = SaveDC(dc);
    const auto& p = view.player;
    const auto px = [&](int n){ return frame.px(n); };
    const auto box = [&](int x, int y, int w, int h) {
        return RECT{px(x),px(y),px(x+w),px(y+h)};
    };
    fill(dc,item.rcItem,kThemePanel);
    fill(dc,box(0,0,824,66),kThemeInput);
    fill(dc,box(0,0,4,66),mint);
    const auto jersey = p.shirtNumber>0 ? L"#"+std::to_wstring(p.shirtNumber)+L"   " : L"";
    text(dc,box(17,5,438,29),jersey+utf8ToWide(p.club),frame.heading,kThemeText);
    std::wstring meta = utf8ToWide(p.position) + L"   \u00b7   " + std::to_wstring(p.age) + L" a\u00f1os";
    if (!p.role.empty()) meta += L"   \u00b7   " + utf8ToWide(p.role);
    text(dc,box(17,34,438,25),meta,frame.regular,kThemeMuted);
    const auto metric = [&](int left, const wchar_t* name, PlayerSheet::Rating rating, COLORREF color) {
        fill(dc,box(left,12,1,42),edge);
        text(dc,box(left,7,120,20),name,frame.small,kThemeMuted,DT_CENTER);
        text(dc,box(left,25,120,33),utf8ToWide(rating.label()),frame.heading,color,DT_CENTER);
    };
    metric(464,L"MEDIA",p.progress.back().skill,mint);
    metric(584,L"POTENCIAL",p.potential,kThemeAccent);
    metric(704,L"FORMA",p.progress.back().form,blue);
    fill(dc,box(0,66,824,38),RGB(16,47,58));
    const bool flag=drawNation(dc,frame,p.nationality);
    text(dc,box(flag?55:17,71,172,27),p.nationality.empty()?L"País sin dato":utf8ToWide(p.nationality),frame.bold,kThemeText);
    text(dc,box(236,71,240,27),utf8ToWide(p.specificPosition),frame.bold,mint);
    const std::wstring alternatives=p.alternatives.empty()?L"Sin posición secundaria":L"También   "+utf8ToWide(p.alternatives);
    text(dc,box(485,71,320,27),alternatives,frame.regular,kThemeMuted,DT_RIGHT);
    OffsetViewportOrgEx(dc,0,px(38),nullptr);
    fill(dc,box(0,78,402,234),kThemePanelAlt);
    fill(dc,box(414,78,410,234),kThemePanelAlt);
    text(dc,box(16,89,180,22),L"Atributos",frame.bold,kThemeText);
    const auto scale = p.confidence < 0 ? std::wstring(L"Escala de 0 a 100")
        : L"Scouting al " + std::to_wstring(p.confidence) + L"%";
    text(dc,box(162,89,222,22),scale,frame.small,kThemeMuted,DT_RIGHT);
    int y = 119;
    for (const auto& attribute : p.attributes) {
        const auto& rating = attribute.second;
        text(dc,box(16,y,119,25),attribute.first,frame.regular,kThemeText);
        fill(dc,box(139,y+9,176,7),edge);
        fill(dc,box(139,y+9,176*rating.high/100,7),RGB(35,116,96));
        fill(dc,box(139,y+9,176*rating.low/100,7),mint);
        text(dc,box(319,y,65,25),utf8ToWide(rating.label()),frame.bold,kThemeText,DT_RIGHT);
        y += 26;
    }
    drawProgress(dc,frame,p);
    text(dc,box(0,322,410,30),L"Estad\u00edsticas por temporada",frame.bold,kThemeText);
    text(dc,box(414,322,410,30),L"Totales del jugador en todos sus clubes",frame.small,kThemeMuted,DT_RIGHT);
    const wchar_t* columns[] = {L"Temporada",L"PJ",L"Titular",L"Goles",L"Asist.",L"Amarillas",L"Rojas",L"Media"};
    const auto cell = [&](int col, int top, const std::wstring& value, HFONT face, COLORREF color) {
        const int left = col == 0 ? 14 : 166+(col-1)*94;
        text(dc,box(left,top,col==0 ? 152 : 94,28),value,face,color,col ? DT_CENTER : DT_LEFT);
    };
    fill(dc,box(0,354,824,28),kThemeInput);
    for (int col=0; col<8; ++col) cell(col,354,columns[col],frame.small,kThemeMuted);
    for (int row=0; row<view.rows(); ++row) {
        const int index = view.offset+row;
        if (index>=static_cast<int>(p.seasons.size())) break;
        const auto& stats = p.seasons[index];
        const int top = 382+row*30;
        fill(dc,box(0,top,824,30),!index ? RGB(13,56,49) : row%2 ? kThemePanel : kThemePanelAlt);
        cell(0,top,L"T"+std::to_wstring(stats.season)+(index ? L"" : L"   \u00b7   Actual"),frame.bold,index ? kThemeText : mint);
        int col = 1;
        for (int n : {stats.matches,stats.starts,stats.goals,stats.assists,stats.yellowCards,stats.redCards}) {
            cell(col++,top,std::to_wstring(n),frame.regular,kThemeText);
        }
        cell(7,top,utf8ToWide(stats.skill.label()),frame.bold,mint);
    }
    RestoreDC(dc,saved);
}

const wchar_t* lineupTitle(int index) {
    return index == 0 ? L"Principal" : L"Rotación";
}

std::wstring lineupReplacements(const LineupPreset& saved, const LineupPreset& plan) {
    std::wstring changes;
    if (!saved.valid() || !plan.valid()) return changes;
    const auto slots = tacticLineupSlots(saved.formation);
    for (size_t i = 0; i < saved.starters.size(); ++i) {
        if (saved.starters[i] == plan.starters[i]) continue;
        changes += utf8ToWide(slots[i] + "   " + saved.starters[i]) + L" → " +
                   utf8ToWide(plan.starters[i]) + L"\n";
    }
    for (size_t i = 0; i < saved.bench.size(); ++i) {
        if (saved.bench[i] == plan.bench[i]) continue;
        changes += L"Suplente " + std::to_wstring(i+1) + L"   " + utf8ToWide(saved.bench[i]) +
                   L" → " + utf8ToWide(plan.bench[i]) + L"\n";
    }
    return changes;
}

void drawLineupCard(const DRAWITEMSTRUCT& item, const Frame& frame, const Team& team) {
    const int index = item.CtlID - lineupCard;
    const auto& saved = team.lineupPresets[index];
    const auto s = [&](int n) { return frame.px(n); };
    auto line = [&](int x, int y, int width, const std::wstring& value, HFONT face, COLORREF color, UINT align = DT_LEFT) {
        text(item.hDC, {s(x),s(y),s(x+width),s(y+22)}, value, face, color, align);
    };
    const COLORREF accent = index == 0 ? mint : blue;
    fill(item.hDC, item.rcItem, kThemePanel);
    drawRoundedPanel(item.hDC, item.rcItem, kThemeInput, edge, s(14));
    line(15,14,220,lineupTitle(index),frame.heading,accent);
    if (!saved.valid()) {
        line(10,137,380,L"Sin alineación guardada",frame.bold,kThemeText,DT_CENTER);
        line(10,167,380,L"Arma el equipo en la cancha y elige",frame.regular,kThemeMuted,DT_CENTER);
        line(10,189,380,L"«Guardar aquí» para conservarlo.",frame.regular,kThemeMuted,DT_CENTER);
        return;
    }
    line(274,14,110,utf8ToWide(saved.formation),frame.heading,accent,DT_RIGHT);
    line(15,47,172,L"TITULARES",frame.small,kThemeMuted);
    line(208,47,178,L"SUPLENTES",frame.small,kThemeMuted);
    const auto slots = tacticLineupSlots(saved.formation);
    auto row = [&](int x, int y, const std::wstring& role, const std::string& name) {
        const bool available = std::any_of(team.players.begin(),team.players.end(),[&](const Player& p) {
            return p.name == name && !p.injured && p.matchesSuspended <= 0;
        });
        line(x,y,36,role,frame.small,accent);
        line(x+37,y,141,utf8ToWide(name),frame.regular,available ? kThemeText : red);
    };
    for (int i=0; i<11; ++i) row(15,71+i*21,utf8ToWide(slots[i].substr(0,3)),saved.starters[i]);
    for (int i=0; i<7; ++i) row(208,71+i*21,std::to_wstring(i+1),saved.bench[i]);
    const auto plan = team.prepareLineupPreset(index);
    if (!plan.valid()) line(15,310,370,L"Faltan jugadores para completar los 18.",frame.bold,red);
    else if (!lineupReplacements(saved,plan).empty())
        line(15,310,370,L"Hay bajas. Revisa los relevos al cargar.",frame.bold,kThemeAccent);
    else line(15,310,370,L"Los 18 jugadores están disponibles.",frame.bold,mint);
}

void drawLineupComparison(const DRAWITEMSTRUCT& item, const Frame& frame, const Career& career) {
    const auto comparison = compareLineups(career);
    const auto& sides = comparison.sides;
    const auto px = [&](int n) { return frame.px(n); };
    auto rect = [&](int x, int y, int w, int h) {
        return RECT{px(x), px(y), px(x+w), px(y+h)};
    };
    auto label = [&](int x, int y, int w, const std::wstring& value, HFONT face,
                     COLORREF color, UINT align = DT_CENTER) {
        text(item.hDC, rect(x,y,w,26), value, face, color, align);
    };
    fill(item.hDC, item.rcItem, kThemePanel);
    drawRoundedPanel(item.hDC, item.rcItem, kThemeInput, edge, px(16));
    for (int i = 0; i < 2; ++i) {
        const auto& preset = career.myTeam->lineupPresets[i];
        const int x = i ? 537 : 22;
        label(x, 7, 150, lineupTitle(i), frame.heading, i ? blue : mint, DT_LEFT);
        label(x+151, 8, 104, sides[i].saved ? utf8ToWide(preset.formation) : L"Sin guardar",
              frame.bold, kThemeMuted, DT_RIGHT);
    }
    const bool replacements = (sides[0].ready && (sides[0].injured || sides[0].otherAbsences)) ||
                              (sides[1].ready && (sides[1].injured || sides[1].otherAbsences));
    label(280, 8, 254, replacements ? L"XI CON RELEVOS" : L"ONCE PREVISTO",
          frame.small, kThemeMuted);
    fill(item.hDC, rect(16,39,782,1), edge);

    struct Row { const wchar_t* name; int LineupMetrics::*value; bool lowerWins; bool roster; };
    const Row rows[] = {
        {L"Media del XI",       &LineupMetrics::skill,         false, false},
        {L"Estado físico",      &LineupMetrics::fitness,       false, false},
        {L"Ataque",             &LineupMetrics::attack,        false, false},
        {L"Defensa",            &LineupMetrics::defense,       false, false},
        {L"Titulares cansados", &LineupMetrics::tired,         true,  false},
        {L"Fuera de posición",  &LineupMetrics::misplaced,     true,  false},
        {L"Lesionados",         &LineupMetrics::injured,       true,  true},
        {L"Otras bajas",        &LineupMetrics::otherAbsences, true,  true}
    };
    int y = 44;
    for (const auto& row : rows) {
        if (row.value == &LineupMetrics::injured) fill(item.hDC, rect(16,y,782,1), edge);
        label(302,y,210,row.name,frame.regular,kThemeText);
        for (int i = 0; i < 2; ++i) {
            const auto& side = sides[i];
            const auto& other = sides[1-i];
            const bool known = row.roster ? side.saved : side.ready;
            const bool comparable = known && (row.roster ? other.saved : other.ready);
            const int value = side.*row.value;
            const int opposite = other.*row.value;
            const bool better = comparable && (row.lowerWins ? value < opposite : value > opposite);
            const auto number = std::to_wstring(value) + (row.value == &LineupMetrics::fitness ? L" %" : L"");
            label(i ? 516 : 238, y, 60, known ? number : L"—", frame.bold,
                  !known ? kThemeMuted : better ? mint : kThemeText);
            if (!row.lowerWins && known) {
                const int width = MulDiv(std::clamp(value,0,100), 206, 100);
                fill(item.hDC, rect(i ? 586 : 22,y+10,206,6), edge);
                fill(item.hDC, rect(i ? 586 : 228-width,y+10,width,6), i ? blue : mint);
            }
        }
        y += 26;
    }
    for (int i = 0; i < 2; ++i) {
        if (!sides[i].saved) continue;
        const int x = i ? 586 : 22;
        const int available = 18 - sides[i].injured - sides[i].otherAbsences;
        label(x,200,206,L"CONVOCATORIA GUARDADA",frame.small,kThemeMuted);
        label(x,223,206,std::to_wstring(available) + L" de 18 disponibles",frame.bold,
              available == 18 ? kThemeText : red);
    }

    const bool ready = sides[0].ready && sides[1].ready;
    const auto pick = comparison.recommended;
    const auto title = pick >= 0 ? std::wstring(L"Sugiero ") + lineupTitle(pick) :
                       ready ? L"Sin preferencia" : L"Por completar";
    const auto fixture = comparison.opponent.empty() ? L"Sin rival esta fecha" :
                         L"Próximo rival  ·  " + utf8ToWide(comparison.opponent);
    drawRoundedPanel(item.hDC, rect(12,259,790,75), RGB(16,43,48), RGB(39,88,85), px(12));
    label(27,264,220,L"ASISTENTE TÉCNICO",frame.small,mint,DT_LEFT);
    label(260,264,527,fixture,frame.bold,kThemeMuted,DT_RIGHT);
    label(27,293,196,title,frame.heading,kThemeText,DT_LEFT);
    label(229,294,558,utf8ToWide(comparison.reason),frame.regular,kThemeText,DT_LEFT);
}

std::wstring planLabel(const std::string& value) {
    if (value == "Contra-presion") return L"Contrapresión";
    if (value == "Preparacion partido") return L"Preparación de partido";
    if (value == "Recuperacion") return L"Recuperación";
    if (value == "Balon parado") return L"Balón parado";
    return value.empty() ? L"Sin definir" : utf8ToWide(value);
}

void drawOpponentPreview(const DRAWITEMSTRUCT& item, const Frame& frame, const OpponentPreview& view) {
    HDC dc = item.hDC;
    auto rect = [&](int x, int y, int w, int h) {
        return RECT{frame.px(x),frame.px(y),frame.px(x+w),frame.px(y+h)};
    };
    auto label = [&](int x, int y, int w, const std::wstring& value, HFONT face,
                     COLORREF color, UINT align = DT_LEFT) {
        text(dc,rect(x,y,w,25),value,face,color,align);
    };
    const auto n = [](int value) { return std::to_wstring(value); };
    const COLORREF gold = RGB(247,199,104);
    const COLORREF riskColor = view.risk >= 72 ? red : view.risk >= 50 ? gold : mint;
    fill(dc,item.rcItem,kThemePanel);
    drawRoundedPanel(dc,rect(0,0,814,73),kThemeInput,edge,frame.px(14));
    label(17,10,507,utf8ToWide(view.name),frame.heading,kThemeText);
    label(17,38,575,utf8ToWide(view.venue + "   ·   " + view.date + "   ·   " +
          view.formation + "   ·   " + view.mentality),frame.regular,kThemeMuted);
    label(535,11,260,L"Riesgo " + utf8ToWide(view.riskLabel) + L"   " + n(view.risk) + L"/100",
          frame.bold,riskColor,DT_RIGHT);
    fill(dc,rect(635,46,160,5),edge);
    fill(dc,rect(635,46,MulDiv(view.risk,160,100),5),riskColor);

    for (int x : {0,414}) {
        drawRoundedPanel(dc,rect(x,84,400,212),kThemeInput,edge,frame.px(14));
        fill(dc,rect(x+16,222,368,1),edge);
    }
    label(17,93,367,L"MEDIA POR LÍNEA  ·  ONCE PROBABLE",frame.small,blue);
    label(431,93,365,L"ESTILO DEL RIVAL",frame.small,blue);
    const wchar_t* lines[] = {L"Defensa",L"Mediocampo",L"Ataque"};
    const wchar_t* traits[] = {L"Presión",L"Línea defensiva",L"Anchura"};
    const int levels[] = {view.pressing,view.defensiveLine,view.width};
    for (int i = 0; i < 3; ++i) {
        const int y = 125 + i*31;
        label(17,y,115,lines[i],frame.regular,kThemeText);
        const auto value = view.strengths[i];
        label(337,y,45,value ? n(*value) : L"—",frame.bold,kThemeText,DT_RIGHT);
        fill(dc,rect(132,y+9,200,7),edge);
        if (value) fill(dc,rect(132,y+9,MulDiv(std::clamp(*value,0,100),200,100),7),blue);
        label(431,y,140,traits[i],frame.regular,kThemeText);
        for (int k = 0; k < 5; ++k) {
            fill(dc,rect(580+33*k,y+9,29,7),k<levels[i] ? mint : edge);
        }
        label(748,y,48,n(levels[i]) + L"/5",frame.bold,kThemeText,DT_RIGHT);
    }
    label(17,228,364,L"JUGADOR A VIGILAR",frame.small,gold);
    if (view.keyPlayer.empty()) {
        label(17,256,364,L"Sin jugadores de campo disponibles",frame.regular,kThemeMuted);
    } else {
        label(17,256,260,utf8ToWide(view.keyPlayer),frame.bold,kThemeText);
        label(282,256,100,utf8ToWide(view.keyPosition) + L"  ·  " + n(view.keySkill),frame.bold,gold,DT_RIGHT);
    }
    const int pick = view.lineups.recommended;
    label(431,228,365,L"TU PLANTEL",frame.small,mint);
    const auto choice = pick >= 0 ? std::wstring(L"Sugiero ") + lineupTitle(pick) :
        view.lineups.sides[0].ready && view.lineups.sides[1].ready ? L"Sin preferencia" :
        L"Revisa tus alineaciones";
    label(431,256,215,choice,frame.bold,kThemeText);
    label(649,256,147,n(view.heavyLegs) + L" con carga o lesión",frame.regular,
          view.heavyLegs >= 4 ? gold : kThemeMuted,DT_RIGHT);

    drawRoundedPanel(dc,rect(0,307,814,117),RGB(16,43,48),RGB(39,88,85),frame.px(14));
    label(17,314,380,L"INSTRUCCIÓN DE PARTIDO",frame.small,mint);
    label(431,314,366,L"ENTRENAMIENTO",frame.small,mint);
    auto change = [](const std::string& from, const std::string& to) {
        return from == to ? planLabel(to) + L"  (se mantiene)" : planLabel(from) + L"  →  " + planLabel(to);
    };
    label(17,341,391,change(view.currentInstruction,view.plan.instruction),frame.bold,kThemeText);
    label(431,341,369,change(view.currentTraining,view.plan.training),frame.bold,kThemeText);
    fill(dc,rect(17,374,780,1),RGB(39,88,85));
    label(17,384,780,utf8ToWide(view.plan.reason),frame.regular,kThemeText);
}

struct Comparison {
    const TransferPreviewItem& first;
    const TransferPreviewItem& second;
};

void drawComparison(const DRAWITEMSTRUCT& item, const Frame& frame, const Comparison& pair) {
    const auto px = [&](int n) { return frame.px(n); };
    HDC dc = item.hDC;
    const int saved = SaveDC(dc);
    const int width = item.rcItem.right;
    const int labels = px(155);
    const int middle = (width + labels) / 2;
    fill(dc, item.rcItem, kThemePanel);
    const auto heading = [&](int left, int right, const TransferPreviewItem& p, COLORREF color) {
        fill(dc, {left, 0, right, px(66)}, kThemeInput);
        fill(dc, {left, 0, right, px(3)}, color);
        text(dc, {left+px(6),px(6),right-px(6),px(38)}, utf8ToWide(p.player),frame.heading,color,DT_CENTER);
        text(dc, {left+px(6),px(36),right-px(6),px(60)}, utf8ToWide(p.club),frame.regular,kThemeText,DT_CENTER);
    };
    text(dc, {px(12),0,labels,px(66)}, L"INFORME",frame.small,kThemeMuted);
    const auto& a = pair.first;
    const auto& b = pair.second;
    heading(labels,middle-px(2),a,mint);
    heading(middle+px(2),width,b,blue);
    int n = 0;
    const auto row = [&](const wchar_t* name, const std::string& left, const std::string& right) {
        const int y = px(72+n*28), bottom = px(100+n*28);
        fill(dc,{0,y,width,bottom},n++ % 2 ? kThemePanel : kThemePanelAlt);
        text(dc,{px(12),y,labels,bottom},name,frame.regular,kThemeMuted);
        text(dc,{labels,y,middle-px(2),bottom},utf8ToWide(left),frame.bold,kThemeText,DT_CENTER);
        text(dc,{middle+px(2),y,width,bottom},utf8ToWide(right),frame.bold,kThemeText,DT_CENTER);
    };
    row(L"Posici\u00f3n",a.position,b.position);
    row(L"Edad",std::to_string(a.age),std::to_string(b.age));
    row(L"Media",a.skillLabel,b.skillLabel);
    row(L"Potencial",a.potentialLabel,b.potentialLabel);
    row(L"Costo estimado",a.expectedFeeLabel,b.expectedFeeLabel);
    row(L"Comisi\u00f3n",a.expectedAgentFeeLabel,b.expectedAgentFeeLabel);
    row(L"Salario",a.expectedWageLabel,b.expectedWageLabel);
    row(L"Contrato (sem.)",std::to_string(a.contractWeeks),std::to_string(b.contractWeeks));
    row(L"Rol previsto",a.expectedRole,b.expectedRole);
    row(L"Mercado",a.marketLabel,b.marketLabel);
    row(L"Confianza",std::to_string(a.scoutingConfidence)+"%",std::to_string(b.scoutingConfidence)+"%");
    RestoreDC(dc,saved);
}

constexpr int cupCanvas=9110, cupPage=9111, cupBall=9115, cupComplete=9118;
constexpr int cupPrevious=9119, cupNext=9120, cupPrize=9121, cupAwards=9122, cupLeague=9123;
constexpr int cupRows=7;
struct CupsView {
    AppState& state;
    int page=0, offset=0;
    std::vector<std::string> lines{};
    std::string headline, subtitle, hint;
    bool changed=false;
};
struct CeremonyView {
    const Career::Trophy& award;
    int tick=0;
};

void trophy(HDC dc,const Frame& frame,int x,int y) {
    const auto s=[&](int n){return frame.px(n);};
    const auto saved=SaveDC(dc);
    const auto gold=RGB(244,184,62);
    const auto shine=RGB(255,229,142);
    auto pen=CreatePen(PS_SOLID,std::max(1,s(3)),gold);
    SelectObject(dc,pen);
    SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
    for (int side:{-1,1}) {
        const int cx=x+side*20;
        Ellipse(dc,s(cx-11),s(y+6),s(cx+11),s(y+28));
    }
    SelectObject(dc,GetStockObject(NULL_PEN));
    SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc,gold);
    POINT body[]={{s(x-23),s(y+3)},{s(x+23),s(y+3)},{s(x+17),s(y+26)},
                  {s(x+5),s(y+37)},{s(x-5),s(y+37)},{s(x-17),s(y+26)}};
    Polygon(dc,body,6);
    fill(dc,{s(x-4),s(y+34),s(x+4),s(y+46)},gold);
    fill(dc,{s(x-15),s(y+45),s(x+15),s(y+50)},shine);
    fill(dc,{s(x-19),s(y+50),s(x+19),s(y+56)},RGB(180,116,34));
    fill(dc,{s(x-24),s(y),s(x+24),s(y+5)},shine);
    text(dc,{s(x-16),s(y+5),s(x+16),s(y+32)},L"★",frame.heading,RGB(109,64,12),DT_CENTER);
    RestoreDC(dc,saved);
    DeleteObject(pen);
}

void drawCupPanel(const DRAWITEMSTRUCT& item,const Frame& f,const CupsView& v) {
    HDC dc=item.hDC;
    const auto box=[&](int x,int y,int w,int h) {return RECT{f.px(x),f.px(y),f.px(x+w),f.px(y+h)};};
    const auto& c=v.state.career;
    fill(dc,item.rcItem,kThemePanel);
    drawRoundedPanel(dc,box(0,0,784,92),RGB(12,45,55),RGB(37,83,89),f.px(14));
    trophy(dc,f,47,17);
    text(dc,box(92,10,655,33),utf8ToWide(v.headline),f.heading,kThemeText);
    text(dc,box(92,45,674,34),utf8ToWide(v.subtitle),f.regular,mint);
    text(dc,box(8,96,760,34),utf8ToWide(v.hint),f.regular,kThemeMuted);
    for (int i=0;i<cupRows && i+v.offset<static_cast<int>(v.lines.size());++i) {
        const auto& line=v.lines[i+v.offset];
        const int y=134+i*37;
        const bool mine=c.myTeam && line.find(c.myTeam->name)!=std::string::npos;
        fill(dc,box(0,y,784,35),mine?RGB(11,61,55):i%2?kThemePanelAlt:kThemeInput);
        if (mine) fill(dc,box(0,y,4,35),mint);
        text(dc,box(15,y,754,35),utf8ToWide(line),mine?f.bold:f.regular,mine?mint:kThemeText);
    }
    if (v.lines.empty()) {
        const wchar_t* message=v.page==0 && c.cupActive?L"Elige una bolilla para formar el primer cruce.":
            v.page==1?L"Los marcadores aparecerán al jugarse las eliminatorias.":
            v.page==3?L"Los trofeos aparecen al terminar cada competición.":L"No hay más cruces pendientes.";
        text(dc,box(10,196,764,56),message,f.bold,kThemeMuted,DT_CENTER);
    }
    if (v.lines.size()>cupRows) {
        const auto page=std::to_wstring(v.offset/cupRows+1)+L" / "+std::to_wstring((v.lines.size()+cupRows-1)/cupRows);
        text(dc,box(644,6,122,33),page,f.small,kThemeMuted,DT_RIGHT);
    }
}

void drawCeremony(const DRAWITEMSTRUCT& item,const Frame& f,const CeremonyView& v) {
    const int w=item.rcItem.right,h=item.rcItem.bottom;
    if (w<=0 || h<=0) return;
    HDC dc=CreateCompatibleDC(item.hDC);
    auto bitmap=CreateCompatibleBitmap(item.hDC,w,h);
    auto old=SelectObject(dc,bitmap);
    fill(dc,item.rcItem,RGB(9,37,46));
    const COLORREF gold=RGB(255,208,92);
    const auto label=[&](int y,int height,const std::wstring& title,HFONT face,COLORREF color) {
        text(dc,{f.px(12),f.px(y),w-f.px(12),f.px(y+height)},title,face,color,DT_CENTER);
    };
    for (int i=0;i<76;++i) {
        int x=(i*73+v.tick/3)%618;
        if (x>74 && x<544) continue;
        int y=(i*37+v.tick*(2+i%4))%277;
        fill(dc,{f.px(x),f.px(y),f.px(x+4),f.px(y+7)},i%3==0?gold:i%3==1?mint:blue);
    }
    label(10,29,L"TEMPORADA "+std::to_wstring(v.award.season),f.small,mint);
    trophy(dc,f,310,49+std::max(0,24-2*v.tick));
    label(115,29,utf8ToWide(v.award.competition),f.bold,kThemeText);
    label(149,30,L"★     CAMPEÓN     ★",f.bold,gold);
    label(181,39,utf8ToWide(v.award.club),f.heading,kThemeText);
    label(232,28,utf8ToWide(v.award.detail),f.regular,mint);
    BitBlt(item.hDC,0,0,w,h,dc,0,0,SRCCOPY);
    SelectObject(dc,old);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

LRESULT CALLBACK frameProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
    auto& frame = *reinterpret_cast<Frame*>(ref);
    const bool main = frame.panel == Panel::Main;
    if (main && msg != WM_NCDESTROY) {
        // F11 removes WS_SYSMENU. Leave the entire monitor to the game in that mode.
        if (!(GetWindowLongPtrW(hwnd,GWL_STYLE) & WS_SYSMENU) ||
            (msg != WM_GETMINMAXINFO && msg != WM_PRINT && msg != WM_NCMOUSELEAVE &&
             (msg < WM_NCCALCSIZE || msg > WM_NCMBUTTONDBLCLK))) {
            return DefSubclassProc(hwnd,msg,wp,lp);
        }
    }
    switch (msg) {
        case WM_NCDESTROY: {
            RemoveWindowSubclass(hwnd, frameProc, id);
            const auto result = DefSubclassProc(hwnd, msg, wp, lp);
            delete &frame;
            return result;
        }
        case WM_NCCALCSIZE: {
            auto& rect = *reinterpret_cast<RECT*>(lp);
            rect.top += frame.top();
            ++rect.left;
            --rect.right;
            --rect.bottom;
            if (main || frame.panel == Panel::Summary) return DefSubclassProc(hwnd, msg, wp, lp);
            return 0;
        }
        case WM_NCHITTEST: {
            const int hit = windowHit(hwnd, frame, lp);
            if (hit != HTNOWHERE) return hit;
            break;
        }
        case WM_NCLBUTTONDOWN:
            if (wp == HTMINBUTTON) { ShowWindow(hwnd,SW_MINIMIZE); return 0; }
            if (wp == HTCLOSE) { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
            if (wp >= HTLEFT && wp <= HTBOTTOMRIGHT) {
                SendMessageW(hwnd, WM_SYSCOMMAND, SC_SIZE | (wp-HTLEFT+WMSZ_LEFT), lp);
                return 0;
            }
            if (wp == HTMAXBUTTON) {
                ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
                return 0;
            }
            break;
        case WM_NCLBUTTONDBLCLK:
            if (wp == HTCAPTION && frame.resizable()) {
                ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
            }
            return 0;
        case WM_NCRBUTTONUP:
            if (wp == HTCAPTION) return 0;
            break;
        case WM_NCMOUSEMOVE:
        case WM_NCMOUSELEAVE: {
            const int hover = msg == WM_NCMOUSEMOVE && (wp == HTCLOSE || wp == HTMAXBUTTON || wp == HTMINBUTTON)
                                ? static_cast<int>(wp) : 0;
            if (frame.hover != hover) {
                frame.hover = hover;
                if (hover) {
                    TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE | TME_NONCLIENT, hwnd, 0};
                    TrackMouseEvent(&track);
                }
                paintHeader(hwnd, frame);
            }
            if (hover) return 0;
            break;
        }
        case WM_GETMINMAXINFO:
            if (frame.resizable()) {
                auto& info = *reinterpret_cast<MINMAXINFO*>(lp);
                const RECT area = workArea(hwnd);
                info.ptMinTrackSize = {std::min<LONG>(area.right-area.left,frame.panel == Panel::Archive ? 838 : 580),
                                       std::min<LONG>(area.bottom-area.top, 340)};
                info.ptMaxSize = {area.right-area.left, area.bottom-area.top};
                MONITORINFO monitor{};
                monitor.cbSize = sizeof(monitor);
                GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST), &monitor);
                info.ptMaxPosition = {area.left-monitor.rcMonitor.left, area.top-monitor.rcMonitor.top};
                return 0;
            }
            break;
        case WM_NCACTIVATE:
        case WM_NCPAINT:
            if ((main || frame.panel == Panel::Summary) && msg == WM_NCPAINT) DefSubclassProc(hwnd,msg,wp,lp);
            paintHeader(hwnd, frame);
            return TRUE;
        case WM_PRINT: {
            const auto result = DefSubclassProc(hwnd, msg, wp, lp);
            if (lp & PRF_NONCLIENT) paintHeader(hwnd,frame,reinterpret_cast<HDC>(wp));
            return result;
        }
        case WM_ERASEBKGND:
        case WM_PRINTCLIENT:
            if (frame.panel != Panel::Summary) {
                RECT client{};
                GetClientRect(hwnd, &client);
                FillRect(reinterpret_cast<HDC>(wp), &client, frame.surface);
                return TRUE;
            }
            break;
        case WM_CTLCOLORDLG:
            return reinterpret_cast<LRESULT>(frame.surface);
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC dc = reinterpret_cast<HDC>(wp);
            HWND child = reinterpret_cast<HWND>(lp);
            const bool input = msg != WM_CTLCOLORSTATIC || isType(child,L"Edit");
            SetTextColor(dc, IsWindowEnabled(child) ? kThemeText : kThemeMuted);
            SetBkColor(dc, input ? kThemeInput : kThemePanel);
            return reinterpret_cast<LRESULT>(input ? frame.input : frame.surface);
        }
        case WM_DRAWITEM: {
            const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (!item) break;
            if (item->CtlID==cupCanvas && frame.panel==Panel::Cups) {
                auto* view=reinterpret_cast<const CupsView*>(GetWindowLongPtrW(hwnd,DWLP_USER));
                if (view) drawCupPanel(*item,frame,*view);
                return TRUE;
            }
            if (item->CtlID==cupCanvas && frame.panel==Panel::Ceremony) {
                auto* view=reinterpret_cast<const CeremonyView*>(GetWindowLongPtrW(hwnd,DWLP_USER));
                if (view) drawCeremony(*item,frame,*view);
                return TRUE;
            }
            if (frame.panel == Panel::IndividualTraining && item->CtlID == trainingBody) {
                auto* view = reinterpret_cast<const TrainingView*>(GetWindowLongPtrW(hwnd,DWLP_USER));
                if (view) drawTraining(*item,frame,*view);
                return TRUE;
            }
            if (frame.panel == Panel::Opponent && item->CtlID == opponentBody) {
                auto* view = reinterpret_cast<const OpponentPreview*>(GetWindowLongPtrW(hwnd,DWLP_USER));
                if (view) drawOpponentPreview(*item,frame,*view);
                return TRUE;
            }
            if (frame.panel == Panel::LineupPresets && item->CtlID == lineupStats) {
                auto* state = reinterpret_cast<const AppState*>(GetWindowLongPtrW(hwnd,DWLP_USER));
                if (state && state->career.myTeam) drawLineupComparison(*item,frame,state->career);
                return TRUE;
            }
            if (frame.panel == Panel::LineupPresets && (item->CtlID == lineupCard || item->CtlID == lineupCard+1)) {
                auto* state = reinterpret_cast<const AppState*>(GetWindowLongPtrW(hwnd,DWLP_USER));
                if (state && state->career.myTeam) drawLineupCard(*item,frame,*state->career.myTeam);
                return TRUE;
            }
            if (frame.panel == Panel::PlayerSheet && item->CtlID == sheetBody) {
                auto* view = reinterpret_cast<const SheetView*>(GetWindowLongPtrW(hwnd,DWLP_USER));
                if (view) drawPlayerSheet(*item,frame,*view);
                return TRUE;
            }
            if (frame.panel == Panel::Comparison && item->CtlID == comparisonTable) {
                auto* pair = reinterpret_cast<const Comparison*>(GetWindowLongPtrW(hwnd,DWLP_USER));
                if (pair) drawComparison(*item,frame,*pair);
                return TRUE;
            }
            if (item->CtlType == ODT_BUTTON) { drawButton(*item, frame); return TRUE; }
            if (item->CtlType == ODT_LISTBOX) { drawRow(*item, frame); return TRUE; }
            break;
        }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

// Forms use a logical pixel grid. Scale their children once, before showing the dialog.
double scaleFor(HWND owner, int width, int height) {
    const RECT work = workArea(owner);
    HDC dc = GetDC(owner);
    const double dpi = dc ? GetDeviceCaps(dc, LOGPIXELSY) / 96.0 : 1.0;
    if (dc) ReleaseDC(owner,dc);
    return std::min({dpi, (work.right-work.left-18.0)/width,
                          (work.bottom-work.top-18.0)/(height+headerHeight)});
}

void attach(HWND window, Panel panel, int width, int height, double scale) {
    auto style = std::make_unique<Frame>(panel,scale);
    Frame& frame = *style;
    if (!SetWindowSubclass(window,frameProc,frameId,reinterpret_cast<DWORD_PTR>(style.get()))) return;
    style.release(); // frameProc owns the fonts and brushes until WM_NCDESTROY.
    const bool dynamic = frame.resizable();
    for (HWND child=GetWindow(window,GW_CHILD); child; child=GetWindow(child,GW_HWNDNEXT)) {
        RECT r{};
        GetWindowRect(child,&r);
        MapWindowPoints(HWND_DESKTOP,window,reinterpret_cast<POINT*>(&r),2);
        const bool button = isType(child,L"Button");
        const bool edit = isType(child,L"Edit");
        const bool list = isType(child,L"ListBox");
        const bool combo = isType(child,L"ComboBox");
        auto bits = GetWindowLongPtrW(child,GWL_STYLE);
        if (button || list || combo || edit) bits |= WS_TABSTOP;
        if (button) {
            if (panel==Panel::TransferFilters || panel==Panel::PlayerSheet || panel==Panel::LineupPresets ||
                panel==Panel::Opponent || panel==Panel::IndividualTraining ||
                panel==Panel::TeamDuties || panel==Panel::PlayerProfile ||
                panel==Panel::Cups || panel==Panel::Ceremony) {
                if (GetDlgCtrlID(child)==IDOK) frame.primary=child;
            } else if (!frame.primary && panel!=Panel::Edit && GetDlgCtrlID(child)!=IDNO) frame.primary=child;
            bits = (bits & ~BS_TYPEMASK) | BS_OWNERDRAW;
        }
        if (edit || list) {
            bits &= ~WS_BORDER;
            SetWindowLongPtrW(child,GWL_EXSTYLE,GetWindowLongPtrW(child,GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);
        }
        if (isType(child,L"Static")) bits |= SS_NOPREFIX;
        SetWindowLongPtrW(child,GWL_STYLE,bits);
        if (button) SetWindowSubclass(child,buttonProc,frameId,0);
        const bool lead = isType(child,L"Static") && r.top < 25;
        HFONT face = button || lead ? frame.bold : frame.regular;
        SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(face),FALSE);
        const auto fit = [&](int value){return dynamic ? value : frame.px(value);};
        const int inset = edit && !(bits & ES_MULTILINE) ? frame.px(3) : 0;
        SetWindowPos(child,nullptr,fit(r.left),fit(r.top)+inset,fit(r.right-r.left),
                     combo ? frame.px(248) : fit(r.bottom-r.top)-inset,
                     SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
        if (list) SendMessageW(child, LB_SETITEMHEIGHT,0,frame.px(panel==Panel::Sale ? 34 : 28));
        if (edit) {
            SendMessageW(child,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(frame.px(9),frame.px(9)));
            if (GetDlgCtrlID(child)==messageBody) {
                RECT inside{};
                GetClientRect(child,&inside);
                InflateRect(&inside,-frame.px(13),-frame.px(10));
                SendMessageW(child,EM_SETRECTNP,0,reinterpret_cast<LPARAM>(&inside));
            }
        }
        if (edit || list) styleScrollbar(child);
        if (edit || combo) styleInput(child);
    }
    const RECT area = workArea(window);
    const int w=std::min<int>(area.right-area.left,(dynamic ? width : frame.px(width))+2);
    const int h=std::min<int>(area.bottom-area.top,(dynamic ? height : frame.px(height))+frame.top()+1);
    RECT owner = area;
    if (HWND parent = GetWindow(window, GW_OWNER)) GetWindowRect(parent,&owner);
    const int x=std::clamp<LONG>((owner.left+owner.right-w)/2,area.left,area.right-w);
    const int y=std::clamp<LONG>((owner.top+owner.bottom-h)/2,area.top,area.bottom-h);
    SetWindowPos(window,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    if (panel==Panel::Summary) styleScrollbar(window);
}

struct EditMenu {
    HWND edit;
    POINT point;
    bool readOnly;
};

struct Form {
    Panel panel;
    int width;
    int height;
    DLGPROC proc;
    LPARAM data;
};

INT_PTR CALLBACK dispatch(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* f = reinterpret_cast<Form*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if (msg == WM_INITDIALOG) {
        f = reinterpret_cast<Form*>(lp);
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,lp);
        SetWindowPos(hwnd,nullptr,0,0,f->width,f->height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        const auto result = f->proc(hwnd,msg,wp,f->data);
        if (IsWindow(hwnd)) {
            attach(hwnd,f->panel,f->width,f->height,scaleFor(GetWindow(hwnd,GW_OWNER),f->width,f->height));
            if (f->panel==Panel::Edit) {
                const auto& menu=*reinterpret_cast<EditMenu*>(f->data);
                RECT rect{};
                GetWindowRect(hwnd,&rect);
                const auto area=workArea(menu.edit);
                const auto x=std::clamp<LONG>(menu.point.x,area.left,area.right-(rect.right-rect.left));
                const auto y=std::clamp<LONG>(menu.point.y,area.top,area.bottom-(rect.bottom-rect.top));
                SetWindowPos(hwnd,nullptr,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
            }
        }
        return result;
    }
    return f ? f->proc(hwnd,msg,wp,lp) : FALSE;
}

INT_PTR run(HWND owner, Form f) {
    struct alignas(DWORD) Template {
        DLGTEMPLATE dialog{};
        WORD menu=0, windowClass=0, title=0;
    } layout;
    layout.dialog.style=WS_POPUP|WS_CLIPCHILDREN|DS_CENTER;
    layout.dialog.cx=210;
    layout.dialog.cy=140;
    return DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&layout.dialog,owner,
                                   dispatch,reinterpret_cast<LPARAM>(&f));
}

HWND control(HWND parent, const wchar_t* type, const wchar_t* label, int id,
             DWORD style, int x, int y, int w, int h) {
    return CreateWindowExW(0,type,label,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
}

void setFilterOption(HWND hwnd, int index, bool checked) {
    HWND button = GetDlgItem(hwnd,filterFirst+index);
    if (!button) return;
    SetWindowLongPtrW(button,GWLP_USERDATA,checked);
    InvalidateRect(button,nullptr,FALSE);
}

INT_PTR CALLBACK filtersProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    const auto& options = transferFilterOptions();
    const int count = static_cast<int>(options.size());
    constexpr int positions = 5; // Todas, ARQ, DEF, MED y DEL.
    auto checked = [&](int i) { return GetWindowLongPtrW(GetDlgItem(hwnd,filterFirst+i),GWLP_USERDATA) != 0; };
    if (msg==WM_INITDIALOG) {
        const auto& filters = *reinterpret_cast<const TransferFilters*>(lp);
        SetWindowLongPtrW(hwnd,DWLP_USER,lp);
        SetWindowTextW(hwnd,L"Combinar filtros");
        control(hwnd,L"STATIC",L"Jugador o club (opcional)",0,SS_LEFT,22,15,540,23);
        HWND query = control(hwnd,L"EDIT",utf8ToWide(filters.query).c_str(),filterQuery,
                             ES_AUTOHSCROLL|WS_TABSTOP,22,40,556,34);
        SendMessageW(query,EM_LIMITTEXT,80,0);
        control(hwnd,L"STATIC",L"Posici\u00f3n",0,SS_LEFT,22,88,550,23);
        control(hwnd,L"STATIC",L"El jugador debe cumplir todos los criterios marcados.",0,SS_LEFT,22,164,556,23);
        bool anyPosition = false;
        for (int i=0; i<count; ++i) {
            const bool position = i<positions;
            const int slot = i-positions;
            const int x = position ? 22+i*113 : 22+(slot%2)*283;
            const int y = position ? 113 : 193+(slot/2)*42;
            control(hwnd,L"BUTTON",i==0 ? L"Todas" : utf8ToWide(options[i]).c_str(),filterFirst+i,
                    WS_TABSTOP,x,y,position ? 104 : 273,34);
            const bool active = std::find(filters.criteria.begin(),filters.criteria.end(),options[i]) != filters.criteria.end();
            setFilterOption(hwnd,i,active);
            if (position && active) anyPosition=true;
        }
        setFilterOption(hwnd,0,!anyPosition);
        control(hwnd,L"BUTTON",L"Limpiar",filterReset,WS_TABSTOP,22,378,115,36);
        control(hwnd,L"BUTTON",L"Cancelar",IDCANCEL,WS_TABSTOP,315,378,116,36);
        control(hwnd,L"BUTTON",L"Aplicar filtros",IDOK,WS_TABSTOP,441,378,137,36);
        SendMessageW(hwnd,DM_SETDEFID,IDOK,0);
        return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(hwnd,IDCANCEL);
        return TRUE;
    }
    if (msg!=WM_COMMAND || HIWORD(wp)!=BN_CLICKED) return FALSE;
    const int id = LOWORD(wp);
    if (id==IDOK) {
        auto& filters = *reinterpret_cast<TransferFilters*>(GetWindowLongPtrW(hwnd,DWLP_USER));
        filters.query = getWindowTextUtf8(GetDlgItem(hwnd,filterQuery));
        filters.criteria.clear();
        for (int i=1; i<count; ++i) if (checked(i)) filters.criteria.push_back(options[i]);
        EndDialog(hwnd,IDOK);
    } else if (id==filterReset) {
        SetDlgItemTextW(hwnd,filterQuery,L"");
        for (int i=0; i<count; ++i) setFilterOption(hwnd,i,i==0);
        SetFocus(GetDlgItem(hwnd,filterQuery));
    } else if (id>=filterFirst && id<filterFirst+count) {
        const int index = id-filterFirst;
        if (index<positions) {
            for (int i=0; i<positions; ++i) setFilterOption(hwnd,i,i==index);
        } else {
            setFilterOption(hwnd,index,!checked(index));
        }
    } else return FALSE;
    return TRUE;
}

void selectTraining(HWND hwnd, TrainingView& view, int index) {
    view.choice = index;
    for (int i = 0; i < static_cast<int>(view.plans.size()); ++i) {
        HWND button = GetDlgItem(hwnd,trainingFirst+i);
        SetWindowLongPtrW(button,GWLP_USERDATA,i==index);
        InvalidateRect(button,nullptr,FALSE);
    }
    EnableWindow(GetDlgItem(hwnd,IDOK), view.plans[index].key != view.player.developmentPlan);
    InvalidateRect(GetDlgItem(hwnd,trainingBody),nullptr,FALSE);
}

INT_PTR CALLBACK trainingProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* view = reinterpret_cast<TrainingView*>(GetWindowLongPtrW(hwnd,DWLP_USER));
    if (msg == WM_INITDIALOG) {
        view = reinterpret_cast<TrainingView*>(lp);
        SetWindowLongPtrW(hwnd,DWLP_USER,lp);
        const auto& p = view->player;
        const auto title = utf8ToWide(p.name + "   ·   " + normalizePosition(p.position) + "   ·   " +
                                      std::to_string(p.age) + " años");
        SetWindowTextW(hwnd,title.c_str());
        control(hwnd,L"STATIC",L"Elige un plan",0,SS_LEFT,20,17,204,24);
        for (int i = 0; i < static_cast<int>(view->plans.size()); ++i) {
            const auto& plan = view->plans[i];
            control(hwnd,L"BUTTON",utf8ToWide(plan.label).c_str(),trainingFirst+i,WS_TABSTOP,18,49+i*46,202,38);
            if (plan.key == p.developmentPlan) view->choice = i;
        }
        control(hwnd,L"STATIC",L"",trainingBody,SS_OWNERDRAW,234,14,504,349);
        const auto* current = development::individualPlan(p,p.developmentPlan);
        const auto label = L"Plan actual   ·   " + utf8ToWide(current ? current->label : p.developmentPlan);
        control(hwnd,L"STATIC",label.c_str(),0,SS_LEFT,20,390,396,26);
        control(hwnd,L"BUTTON",L"Cancelar",IDCANCEL,WS_TABSTOP,430,381,130,36);
        control(hwnd,L"BUTTON",L"Aplicar plan",IDOK,WS_TABSTOP,572,381,166,36);
        selectTraining(hwnd,*view,view->choice);
        SendMessageW(hwnd,DM_SETDEFID,IDCANCEL,0);
        SetFocus(GetDlgItem(hwnd,trainingFirst+view->choice));
        return FALSE;
    }
    if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL)) {
        EndDialog(hwnd,IDCANCEL);
        return TRUE;
    }
    if (msg != WM_COMMAND || !view || HIWORD(wp) != BN_CLICKED) return FALSE;
    const int id = LOWORD(wp);
    if (id >= trainingFirst && id < trainingFirst + static_cast<int>(view->plans.size())) {
        selectTraining(hwnd,*view,id-trainingFirst);
        return TRUE;
    }
    if (id == IDOK && IsWindowEnabled(GetDlgItem(hwnd,IDOK))) {
        EndDialog(hwnd,IDOK);
        return TRUE;
    }
    return FALSE;
}

constexpr int dutyBase=8900, numberBox=8910, nationBox=8911, roleBox=8912, secondaryBox=8913;
constexpr int profileAlert=8914;

HWND selectionBox(HWND hwnd,int id,int x,int y,int width) {
    return control(hwnd,L"COMBOBOX",L"",id,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,x,y,width,240);
}
void addChoice(HWND box,const std::wstring& text,int value,bool selected) {
    const LRESULT row=SendMessageW(box,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(text.c_str()));
    if (row<0) return;
    SendMessageW(box,CB_SETITEMDATA,row,value);
    if (selected) SendMessageW(box,CB_SETCURSEL,row,0);
}
int selectedValue(HWND hwnd,int id) {
    const auto box=GetDlgItem(hwnd,id);
    const auto row=SendMessageW(box,CB_GETCURSEL,0,0);
    if (row==CB_ERR) return -1;
    return static_cast<int>(SendMessageW(box,CB_GETITEMDATA,row,0));
}

INT_PTR CALLBACK ceremonyProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        SetWindowLongPtrW(hwnd,DWLP_USER,lp);
        SetWindowTextW(hwnd,L"Entrega del trofeo");
        control(hwnd,L"STATIC",L"",cupCanvas,SS_OWNERDRAW,18,12,620,278);
        control(hwnd,L"BUTTON",L"Continuar",IDOK,WS_TABSTOP,232,302,192,40);
        SetTimer(hwnd,1,40,nullptr);
        SetFocus(GetDlgItem(hwnd,IDOK));
        return FALSE;
    }
    if (msg==WM_TIMER && wp==1) {
        auto& view=*reinterpret_cast<CeremonyView*>(GetWindowLongPtrW(hwnd,DWLP_USER));
        if (++view.tick>=100) KillTimer(hwnd,1);
        InvalidateRect(GetDlgItem(hwnd,cupCanvas),nullptr,FALSE);
        return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(wp)==IDCANCEL || LOWORD(wp)==IDOK))) {
        KillTimer(hwnd,1);
        EndDialog(hwnd,IDOK);
        return TRUE;
    }
    return FALSE;
}

void updateCupPanel(HWND hwnd,CupsView& v) {
    auto& c=v.state.career;
    auto& awards=c.cups.honours;
    const int games=season_cup::pairs(c);
    const bool drawing=v.page==0 && c.cupActive && c.cups.national && c.cups.drawn<games;
    v.lines.clear();
    if (v.page==0) {
        v.headline=season_cup::label(c);
        if (c.cupActive) v.headline+="   ·   "+std::to_string(c.cupRemainingTeams.size())+" clubes";
        v.subtitle=season_cup::status(c);
        v.lines=season_cup::fixtures(c);
        if (drawing) {
            v.hint=std::to_string(c.cups.drawn)+" de "+std::to_string(games)+
                " cruces. Elige una bolilla o espera el sorteo automático del miércoles.";
        } else if (c.cupActive) {
            v.hint=c.cups.national
                ? "32 clubes · ocho grupos · seis jornadas de ida y vuelta · avanzan los dos primeros de cada grupo."
                : std::to_string(games)+" partidos   ·   "+
                  std::to_string(c.cupRemainingTeams.size()-2*games)+" pases directos   ·   Sede neutral y penales si hay empate.";
        } else {
            v.hint="Consulta el marcador en Resultados y los títulos en Palmarés.";
        }
    } else if (v.page==1) {
        v.headline="Resultados de copa";
        v.subtitle="Copa Chile, Copa de la Liga y Supercopa de Chile";
        v.hint="Los resultados más recientes aparecen primero. T indica la temporada.";
        v.lines=season_cup::results(c);
    } else if (v.page==2) {
        const auto& s=c.cups.super;
        v.headline=domestic::superName;
        v.subtitle=season_cup::superStatus(c);
        v.hint="Dos semifinales y una final en sede neutral. Los empates se definen por penales.";
        if (s.year) {
            for (int r=1;r<=3;++r) {
                const auto m=domestic::superMatch(c,r);
                std::string clubs=(m.home.empty()?"Ganador SF1":m.home)+"  vs  "+(m.away.empty()?"Ganador SF2":m.away);
                for (auto it=c.worldMatchHistory.rbegin();it!=c.worldMatchHistory.rend();++it) {
                    if (it->season!=c.currentSeason) break;
                    if (it->competition!=domestic::superName || it->round!=r) continue;
                    clubs=it->homeTeam+"  "+std::to_string(it->homeGoals)+" - "+std::to_string(it->awayGoals)+"  "+it->awayTeam;
                    if (it->verdict.find("Penales")==0) clubs+=" · "+it->verdict.substr(0,it->verdict.find(" · "));
                    break;
                }
                v.lines.push_back(std::to_string(m.january)+"/01   19:00    "+m.stage+"   ·   "+clubs);
            }
            v.lines.push_back("Estadio "+domestic::venue(c)+"    ·    Clasificados de "+std::to_string(s.year-1));
        } else v.lines.push_back("La próxima Supercopa comienza en enero de la siguiente temporada.");
        v.lines.push_back("Próxima edición    ·    1º y 2º de Primera División y los campeones de ambas copas.");
        v.lines.push_back("Copa Chile    ·    "+(c.cupChampion.empty()?"Por definir":c.cupChampion));
        v.lines.push_back("Copa de la Liga    ·    "+(c.cups.league.champion.empty()?"Por definir":c.cups.league.champion));
    } else if (v.page==4) {
        const auto& l=c.cups.league;
        v.headline=domestic::leagueName;
        v.subtitle="Cuatro grupos · Avanza el primero de cada grupo · Semifinales de ida y vuelta";
        v.hint="El campeón clasifica a la próxima Supercopa. Consulta los marcadores en Resultados.";
        if (l.seeds.empty()) v.lines.push_back("Disponible desde la próxima temporada completa de Primera División.");
        if (!l.champion.empty()) v.subtitle="Campeón   ·   "+l.champion;
        if (l.played<9 && !l.seeds.empty()) {
            const int week=l.weeks[l.played];
            v.subtitle="Próxima fecha   ·   "+footballito_calendar::projectedLeagueMatchDateLabel(
                footballito_calendar::leagueDateAnchor(c),c.currentWeek,week,3)+"   20:30";
        }
        int firstGroup=0;
        if (c.myTeam) for (int g=0;g<4;++g)
            for (const auto& row:domestic::table(c,g)) if (l.seeds[row.seed]==c.myTeam->name) firstGroup=g;
        const auto next=domestic::leagueMatches(c,l.played+1);
        if (l.played>=6) for (const auto& m:next)
            v.lines.push_back(m.stage+"    ·    "+m.home+"   vs   "+m.away);
        for (int page=0;page<4 && !l.seeds.empty();++page) {
            int g=(firstGroup+page)%4;
            const std::string group=std::string("Grupo ")+char('A'+g);
            v.lines.push_back(group+"    ·    Clasifica el líder tras seis fechas");
            for (const auto& row:domestic::table(c,g)) {
                const auto& club=l.seeds[row.seed];
                v.lines.push_back((c.myTeam && club==c.myTeam->name?"★  ":"")+club+"    ·    "+
                    std::to_string(row.points)+" pts    ·    "+std::to_string(row.games)+" PJ    ·    "+
                    std::to_string(row.gf)+" GF    ·    "+std::to_string(row.ga)+" GC");
            }
            for (const auto& m:next) if (m.stage.find(group)==0)
                v.lines.push_back("F"+std::to_string(m.round)+"    ·    "+m.home+"   vs   "+m.away);
        }
    } else {
        v.headline="Palmarés nacional";
        v.subtitle="Campeones de liga y copas";
        v.hint="Elige un título para volver a ver la entrega del trofeo.";
        for (auto it=awards.rbegin();it!=awards.rend();++it)
            v.lines.push_back("T"+std::to_string(it->season)+"    ·    "+it->competition+"     ·     "+it->club);
    }
    for (int i=0;i<5;++i) EnableWindow(GetDlgItem(hwnd,i==4?cupLeague:cupPage+i),v.page!=i);
    for (int i=0;i<3;++i) {
        const int remaining=2*(games-c.cups.drawn);
        ShowWindow(GetDlgItem(hwnd,cupBall+i),drawing && (i==0 || remaining>2)?SW_SHOWNA:SW_HIDE);
    }
    ShowWindow(GetDlgItem(hwnd,cupComplete),drawing?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(hwnd,cupPrize),v.page==3 && !awards.empty()?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(hwnd,cupAwards),v.page==3 && !awards.empty()?SW_SHOWNA:SW_HIDE);
    EnableWindow(GetDlgItem(hwnd,cupPrevious),v.offset>0);
    EnableWindow(GetDlgItem(hwnd,cupNext),v.offset+cupRows<static_cast<int>(v.lines.size()));
    InvalidateRect(GetDlgItem(hwnd,cupCanvas),nullptr,FALSE);
}

INT_PTR CALLBACK cupsProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) SetWindowLongPtrW(hwnd,DWLP_USER,lp);
    auto* view=reinterpret_cast<CupsView*>(GetWindowLongPtrW(hwnd,DWLP_USER));
    if (!view) return FALSE;
    auto& v=*view;
    auto& c=v.state.career;
    if (msg==WM_INITDIALOG) {
        SetWindowTextW(hwnd,L"Competiciones nacionales");
        const wchar_t* tabs[]={L"Grupos y cruces",L"Resultados",L"Supercopa",L"Palmarés",L"Copa de la Liga"};
        for (int i=0;i<5;++i) control(hwnd,L"BUTTON",tabs[i],i==4?cupLeague:cupPage+i,WS_TABSTOP,18+i*158,12,152,34);
        control(hwnd,L"STATIC",L"",cupCanvas,SS_OWNERDRAW,18,57,784,394);
        for (int i=0;i<3;++i) {
            const auto label=L"Bolilla "+std::to_wstring(1+i);
            control(hwnd,L"BUTTON",label.c_str(),cupBall+i,WS_TABSTOP,18+i*117,462,110,36);
        }
        control(hwnd,L"BUTTON",L"Completar sorteo",cupComplete,WS_TABSTOP,371,462,195,36);
        control(hwnd,L"BUTTON",L"Anterior",cupPrevious,WS_TABSTOP,582,462,104,36);
        control(hwnd,L"BUTTON",L"Siguiente",cupNext,WS_TABSTOP,694,462,108,36);
        const auto box=selectionBox(hwnd,cupAwards,18,464,365);
        SendMessageW(box,CB_SETDROPPEDWIDTH,535,0);
        const auto& titles=c.cups.honours;
        for (int i=static_cast<int>(titles.size())-1;i>=0;--i) {
            const auto& a=titles[i];
            addChoice(box,utf8ToWide("T"+std::to_string(a.season)+" · "+a.competition+" · "+a.club),i,
                      i==static_cast<int>(titles.size())-1);
        }
        control(hwnd,L"BUTTON",L"Ver premiación",cupPrize,WS_TABSTOP,394,462,172,36);
        control(hwnd,L"STATIC",L"Los cruces se conservan al guardar la carrera.",0,SS_LEFT,20,524,555,26);
        control(hwnd,L"BUTTON",L"Volver al club",IDOK,WS_TABSTOP,622,514,180,38);
        updateCupPanel(hwnd,v);
        SetFocus(GetDlgItem(hwnd,IDOK));
        return FALSE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(wp)==IDCANCEL || LOWORD(wp)==IDOK))) {
        EndDialog(hwnd,IDOK);
        return TRUE;
    }
    if (msg!=WM_COMMAND || HIWORD(wp)!=BN_CLICKED) return FALSE;
    const int id=LOWORD(wp);
    if (id==cupLeague || (id>=cupPage && id<cupPage+4)) {v.page=id==cupLeague?4:id-cupPage; v.offset=0;}
    else if (id==cupPrevious) v.offset=std::max(0,v.offset-cupRows);
    else if (id==cupNext && v.offset+cupRows<static_cast<int>(v.lines.size())) v.offset+=cupRows;
    else if (id==cupPrize) {
        const int index=selectedValue(hwnd,cupAwards);
        if (index>=0 && index<static_cast<int>(c.cups.honours.size())) {
            const auto& a=c.cups.honours[index];
            CeremonyView ceremony{a};
            run(hwnd,{Panel::Ceremony,656,362,ceremonyProc,reinterpret_cast<LPARAM>(&ceremony)});
        }
        return TRUE;
    } else if (v.page==0 && id>=cupBall && id<=cupComplete) {
        if (!season_cup::draw(c,id==cupComplete ? 0 : id-cupBall)) return TRUE;
        if (id==cupComplete) while (season_cup::draw(c,0)) {}
        v.changed=true;
        v.offset=((c.cups.drawn-1)/cupRows)*cupRows;
        if (!c.cups.national && c.cups.drawn==season_cup::pairs(c)) {
            if (c.myTeam) {
                const auto& clubs=c.cupRemainingTeams;
                const auto found=std::find(clubs.begin(),clubs.end(),c.myTeam->name);
                if (found!=clubs.end()) {
                    const int pos=static_cast<int>(found-clubs.begin());
                    const int row=pos<2*c.cups.drawn ? pos/2 : pos-c.cups.drawn;
                    v.offset=row/cupRows*cupRows;
                }
            }
            c.addNews("Sorteo de Copa Chile · "+season_cup::status(c));
            SetFocus(GetDlgItem(hwnd,IDOK));
        }
    } else return FALSE;
    updateCupPanel(hwnd,v);
    return TRUE;
}

INT_PTR CALLBACK dutiesProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) SetWindowLongPtrW(hwnd,DWLP_USER,lp);
    auto* team=reinterpret_cast<Team*>(GetWindowLongPtrW(hwnd,DWLP_USER));
    if (!team) return FALSE;
    std::string* fields[]={&team->captain,&team->penaltyTaker,&team->freeKickTaker,&team->cornerTaker};
    if (msg==WM_INITDIALOG) {
        SetWindowTextW(hwnd,L"Capitán y balón parado");
        control(hwnd,L"STATIC",L"Elige a los encargados del equipo",0,SS_LEFT,24,14,576,24);
        control(hwnd,L"STATIC",L"Las cifras indican liderazgo para el capitán y precisión para los lanzadores.",
                0,SS_LEFT,24,43,592,35);
        const wchar_t* labels[]={L"Capitán",L"Penales",L"Tiros libres",L"Córneres"};
        for (int i=0;i<4;++i) {
            const int y=88+i*56;
            control(hwnd,L"STATIC",labels[i],0,SS_LEFT,24,y+4,134,25);
            auto combo=selectionBox(hwnd,dutyBase+i,164,y,434);
            addChoice(combo,i?L"Automático":L"Sin asignar",0,true);
            for (size_t j=0;j<team->players.size();++j) {
                const auto& p=team->players[j];
                const auto label=L"#"+std::to_wstring(p.shirtNumber)+L"   "+utf8ToWide(p.name)+
                    L"   ·   "+std::to_wstring(i?p.setPieceSkill:p.leadership)+
                    (p.injured?L"   ·   Lesionado":p.matchesSuspended?L"   ·   Sancionado":L"");
                addChoice(combo,label,static_cast<int>(j)+1,*fields[i]==p.name);
            }
        }
        control(hwnd,L"STATIC",L"Si un lanzador no está en cancha, lo reemplaza un compañero disponible.",
                0,SS_LEFT,24,314,574,40);
        control(hwnd,L"BUTTON",L"Cancelar",IDCANCEL,WS_TABSTOP,276,366,148,38);
        control(hwnd,L"BUTTON",L"Aplicar",IDOK,WS_TABSTOP,436,366,162,38);
        SetFocus(GetDlgItem(hwnd,dutyBase));
        return FALSE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(hwnd,IDCANCEL);
        return TRUE;
    }
    if (msg==WM_COMMAND && LOWORD(wp)==IDOK) {
        std::string picked[4];
        for (int i=0;i<4;++i) {
            const int v=selectedValue(hwnd,dutyBase+i);
            if (v<0 || v>static_cast<int>(team->players.size())) return TRUE;
            if (v>0) picked[i]=team->players[v-1].name;
        }
        for (int i=0;i<4;++i) *fields[i]=picked[i];
        EndDialog(hwnd,IDOK);
        return TRUE;
    }
    return FALSE;
}

struct ProfileView {
    Team& team;
    Player& player;
    std::vector<std::string> primary=player_identity::choices(player.position);
    std::vector<std::string> positions=player_identity::choices();
    std::vector<std::string> nations={"","Chile","Argentina","Uruguay","Brasil","Paraguay","Perú","Colombia",
        "Venezuela","Ecuador","Bolivia","Panamá","México","Estados Unidos","España","Italia","Francia","Portugal","Alemania"};
};

INT_PTR CALLBACK profileProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) SetWindowLongPtrW(hwnd,DWLP_USER,lp);
    auto* view=reinterpret_cast<ProfileView*>(GetWindowLongPtrW(hwnd,DWLP_USER));
    if (!view) return FALSE;
    auto& p=view->player;
    if (msg==WM_INITDIALOG) {
        SetWindowTextW(hwnd,utf8ToWide(p.name).c_str());
        control(hwnd,L"STATIC",L"Dorsal",0,SS_LEFT,20,15,100,24);
        auto shirt=selectionBox(hwnd,numberBox,20,44,104);
        for (int n=1;n<=99;++n) if (player_identity::available(view->team,p,n))
            addChoice(shirt,L"#"+std::to_wstring(n),n,n==p.shirtNumber);
        control(hwnd,L"STATIC",L"Nacionalidad",0,SS_LEFT,144,15,240,24);
        auto nation=selectionBox(hwnd,nationBox,144,44,232);
        auto& nations=view->nations;
        if (std::find(nations.begin(),nations.end(),p.nationality)==nations.end()) nations.push_back(p.nationality);
        for (size_t i=0;i<nations.size();++i)
            addChoice(nation,i?utf8ToWide(nations[i]):L"Sin dato",static_cast<int>(i),nations[i]==p.nationality);
        control(hwnd,L"STATIC",L"Posición principal",0,SS_LEFT,396,15,306,24);
        auto primary=selectionBox(hwnd,roleBox,396,44,306);
        const auto roleLabel=[](const std::string& code) {
            return utf8ToWide(code+"   ·   "+player_identity::positionName(code));
        };
        for (size_t i=0;i<view->primary.size();++i) {
            const auto& code=view->primary[i];
            addChoice(primary,roleLabel(code),static_cast<int>(i),code==(p.specificPosition.empty()?p.position:p.specificPosition));
        }
        control(hwnd,L"STATIC",p.automaticShirt?L"Dorsal asignado automáticamente. Solo se ofrecen números libres.":
                L"Puedes elegir otro número libre y especializar su puesto dentro de su línea.",0,SS_LEFT,20,86,682,32);
        control(hwnd,L"STATIC",L"Posiciones secundarias",0,SS_LEFT,20,131,330,22);
        control(hwnd,L"STATIC",L"Pulsa cada puesto para marcarlo o quitarlo.",0,SS_LEFT,20,158,350,37);
        const auto list=control(hwnd,L"LISTBOX",L"",secondaryBox,LBS_MULTIPLESEL|LBS_NOINTEGRALHEIGHT|
                                  WS_VSCROLL|WS_TABSTOP,20,199,330,204);
        for (size_t i=0;i<view->positions.size();++i) {
            const auto& code=view->positions[i];
            const auto label=roleLabel(code);
            SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
            if (std::find(p.secondaryPositions.begin(),p.secondaryPositions.end(),code)!=p.secondaryPositions.end())
                SendMessageW(list,LB_SETSEL,TRUE,i);
        }
        control(hwnd,L"STATIC",L"Trayectoria en esta carrera",0,SS_LEFT,372,131,330,22);
        control(hwnd,L"STATIC",L"El club más reciente aparece primero.",0,SS_LEFT,372,158,330,36);
        const auto history=utf8ToWide(player_identity::history(p));
        control(hwnd,L"EDIT",history.c_str(),8915,ES_MULTILINE|ES_READONLY|WS_VSCROLL,372,199,330,204);
        control(hwnd,L"STATIC",L"",profileAlert,SS_LEFT,20,415,682,36);
        control(hwnd,L"BUTTON",L"Cancelar",IDCANCEL,WS_TABSTOP,380,453,148,38);
        control(hwnd,L"BUTTON",L"Aplicar",IDOK,WS_TABSTOP,540,453,162,38);
        SetFocus(shirt);
        return FALSE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(hwnd,IDCANCEL);
        return TRUE;
    }
    if (msg==WM_COMMAND && LOWORD(wp)==IDOK) {
        const int role=selectedValue(hwnd,roleBox),nation=selectedValue(hwnd,nationBox);
        if (role<0 || role>=static_cast<int>(view->primary.size()) ||
            nation<0 || nation>=static_cast<int>(view->nations.size())) return TRUE;
        std::vector<std::string> extra;
        for (size_t i=0;i<view->positions.size();++i)
            if (SendDlgItemMessageW(hwnd,secondaryBox,LB_GETSEL,i,0)>0) extra.push_back(view->positions[i]);
        if (!player_identity::edit(view->team,p,selectedValue(hwnd,numberBox),view->primary[role],extra)) {
            SetDlgItemTextW(hwnd,profileAlert,L"Usa un dorsal libre y quita la posición principal de las secundarias.");
            return TRUE;
        }
        p.nationality=view->nations[nation];
        EndDialog(hwnd,IDOK);
        return TRUE;
    }
    return FALSE;
}

INT_PTR CALLBACK sheetProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* view = reinterpret_cast<SheetView*>(GetWindowLongPtrW(hwnd,DWLP_USER));
    if (msg==WM_INITDIALOG) {
        view = reinterpret_cast<SheetView*>(lp);
        SetWindowLongPtrW(hwnd,DWLP_USER,lp);
        SetWindowTextW(hwnd,utf8ToWide(view->player.name).c_str());
        control(hwnd,L"STATIC",L"",sheetBody,SS_OWNERDRAW,18,12,824,view->height());
        const int y = view->height()+26;
        if (view->player.seasons.size()>seasonsPerPage) {
            EnableWindow(control(hwnd,L"BUTTON",L"\u2039 Recientes",newerSeasons,WS_TABSTOP,18,y,125,35),FALSE);
            control(hwnd,L"BUTTON",L"Anteriores \u203a",olderSeasons,WS_TABSTOP,153,y,125,35);
        } else if (view->player.confidence >= 0) {
            const auto hint = view->player.seasons.size()==1
                ? L"Al cerrar la temporada se conservar\u00e1n sus estad\u00edsticas."
                : L"La media de las temporadas anteriores corresponde al cierre de cada una.";
            control(hwnd,L"STATIC",hint,0,SS_LEFT,18,y+7,500,26);
        }
        if (view->player.confidence < 0) {
            const int x = view->player.seasons.size()>seasonsPerPage ? 292 : 18;
            const auto label = L"Plan   ·   " + utf8ToWide(view->player.trainingPlan);
            control(hwnd,L"STATIC",label.c_str(),0,SS_LEFT,x,y+7,399-x,26);
            control(hwnd,L"BUTTON",L"Dorsal y perfil",sheetProfile,WS_TABSTOP,408,y,160,35);
            control(hwnd,L"BUTTON",L"Entrenar",IDC_INDIVIDUAL_TRAINING,WS_TABSTOP,580,y,120,35);
        } else {
            control(hwnd,L"BUTTON",L"Trayectoria",sheetProfile,WS_TABSTOP,540,y,160,35);
        }
        control(hwnd,L"BUTTON",L"Cerrar",IDOK,WS_TABSTOP,712,y,130,35);
        SetFocus(GetDlgItem(hwnd,IDOK));
        return FALSE;
    }
    if (msg==WM_COMMAND && LOWORD(wp)==sheetProfile) {
        EndDialog(hwnd,sheetProfile);
        return TRUE;
    }
    if (msg==WM_COMMAND && LOWORD(wp)==IDC_INDIVIDUAL_TRAINING && view && view->player.confidence<0) {
        EndDialog(hwnd,IDC_INDIVIDUAL_TRAINING);
        return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL))) {
        EndDialog(hwnd,IDOK);
        return TRUE;
    }
    if (msg==WM_COMMAND && view && (LOWORD(wp)==newerSeasons || LOWORD(wp)==olderSeasons)) {
        const int count = static_cast<int>(view->player.seasons.size());
        const int next = view->offset + (LOWORD(wp)==olderSeasons ? seasonsPerPage : -seasonsPerPage);
        if (next>=0 && next<count) view->offset = next;
        EnableWindow(GetDlgItem(hwnd,newerSeasons),view->offset>0);
        EnableWindow(GetDlgItem(hwnd,olderSeasons),view->offset+seasonsPerPage<count);
        InvalidateRect(GetDlgItem(hwnd,sheetBody),nullptr,FALSE);
        return TRUE;
    }
    return FALSE;
}

INT_PTR CALLBACK lineupProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        auto& state = *reinterpret_cast<AppState*>(lp);
        SetWindowLongPtrW(hwnd,DWLP_USER,lp);
        SetWindowTextW(hwnd,L"Mis alineaciones");
        const auto summary = std::wstring(state.tacticLineupDraftDirty ? L"Borrador" : L"En cancha") +
            L"   ·   " + utf8ToWide(tacticsFormation(state)) + L"   ·   " +
            std::to_wstring(state.tacticLineupDraftXI.size()) + L" titulares y " +
            std::to_wstring(state.tacticLineupDraftBench.size()) + L" suplentes";
        control(hwnd,L"STATIC",summary.c_str(),0,SS_LEFT,20,12,595,23);
        control(hwnd,L"BUTTON",L"Comparar",lineupCompare,WS_TABSTOP,634,5,198,32);
        HWND stats = control(hwnd,L"STATIC",L"",lineupStats,SS_OWNERDRAW,18,42,814,346);
        ShowWindow(stats,SW_HIDE);
        for (int i=0; i<2; ++i) {
            const int x = 18 + i*414;
            control(hwnd,L"STATIC",L"",lineupCard+i,SS_OWNERDRAW,x,42,400,346);
            control(hwnd,L"BUTTON",L"Guardar aquí",lineupSave+i,WS_TABSTOP,x,399,192,36);
            HWND load = control(hwnd,L"BUTTON",L"Cargar borrador",lineupLoad+i,WS_TABSTOP,x+202,399,198,36);
            EnableWindow(load,state.career.myTeam->prepareLineupPreset(i).valid());
        }
        control(hwnd,L"STATIC",L"Al cargar podrás revisar los cambios en la cancha antes de aplicarlos.",
                lineupHint,SS_LEFT,20,457,660,26);
        control(hwnd,L"BUTTON",L"Cerrar",IDCANCEL,WS_TABSTOP,696,449,136,36);
        SendMessageW(hwnd,DM_SETDEFID,IDCANCEL,0);
        SetFocus(GetDlgItem(hwnd,IDCANCEL));
        return FALSE;
    }
    if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL)) {
        EndDialog(hwnd,IDCANCEL);
        return TRUE;
    }
    if (msg != WM_COMMAND || HIWORD(wp) != BN_CLICKED) return FALSE;
    const int id = LOWORD(wp);
    if (id == lineupCompare) {
        HWND stats = GetDlgItem(hwnd,lineupStats);
        const bool comparing = !IsWindowVisible(stats);
        if (!comparing) ShowWindow(stats,SW_HIDE);
        for (int i=0; i<2; ++i) {
            ShowWindow(GetDlgItem(hwnd,lineupCard+i),comparing ? SW_HIDE : SW_SHOWNA);
        }
        if (comparing) ShowWindow(stats,SW_SHOWNA);
        SetDlgItemTextW(hwnd,lineupCompare,comparing ? L"Ver jugadores" : L"Comparar");
        SetDlgItemTextW(hwnd,lineupHint,comparing ?
            L"La cifra verde indica ventaja. Otras bajas incluyen sanciones y salidas del club." :
            L"Al cargar podrás revisar los cambios en la cancha antes de aplicarlos.");
        return TRUE;
    }
    if (id < lineupSave || id > lineupLoad+1) return FALSE;
    auto& state = *reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd,DWLP_USER));
    if (!state.career.myTeam) return TRUE;
    const bool saving = id < lineupLoad;
    const int index = id - (saving ? lineupSave : lineupLoad);
    const auto& team = *state.career.myTeam;
    const auto& saved = team.lineupPresets[index];
    if (saving) {
        if (saved.valid()) {
            const auto question = std::wstring(L"¿Reemplazar la alineación «") + lineupTitle(index) +
                                  L"» por la formación y los jugadores que ves en la cancha?";
            if (message(hwnd,question.c_str(),L"Reemplazar alineación",MB_YESNO|MB_DEFBUTTON2) != IDYES) return TRUE;
        }
        if (!saveLineupPreset(state,index)) {
            message(hwnd,L"Elige 11 titulares y 7 suplentes disponibles, sin repetir jugadores.",
                    L"Revisa la convocatoria",MB_OK|MB_ICONWARNING);
            return TRUE;
        }
        EnableWindow(GetDlgItem(hwnd,lineupLoad+index),TRUE);
        InvalidateRect(GetDlgItem(hwnd,lineupCard+index),nullptr,FALSE);
        InvalidateRect(GetDlgItem(hwnd,lineupStats),nullptr,FALSE);
        const auto hint = std::wstring(lineupTitle(index)) + L" guardada. Guarda la partida para conservarla.";
        SetDlgItemTextW(hwnd,lineupHint,hint.c_str());
        return TRUE;
    }
    const auto plan = team.prepareLineupPreset(index);
    if (!plan.valid()) return TRUE;
    const auto changes = lineupReplacements(saved,plan);
    if (!changes.empty() || state.tacticLineupDraftDirty) {
        std::wstring question;
        if (!changes.empty()) question = L"Relevos por bajas en el plantel\n\n" + changes +
            L"\nLa alineación guardada se conservará.\n\n";
        if (state.tacticLineupDraftDirty) question += L"Se reemplazará el borrador actual.\n";
        question += L"¿Cargar «" + std::wstring(lineupTitle(index)) + L"» para revisarla en la cancha?";
        if (message(hwnd,question.c_str(),L"Cargar alineación",MB_YESNO|MB_DEFBUTTON2) != IDYES) return TRUE;
    }
    EndDialog(hwnd,id);
    return TRUE;
}

INT_PTR CALLBACK opponentProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        const auto& view = *reinterpret_cast<const OpponentPreview*>(lp);
        SetWindowLongPtrW(hwnd,DWLP_USER,lp);
        SetWindowTextW(hwnd,L"Informe del próximo rival");
        control(hwnd,L"STATIC",L"",opponentBody,SS_OWNERDRAW,18,13,814,424);
        const auto energy = L"Energía del DT   " + std::to_wstring(view.energy) + L" → " +
            std::to_wstring(std::max(0,view.energy-view.plan.energyCost)) + L"     ·     Se conserva tu alineación.";
        control(hwnd,L"STATIC",energy.c_str(),0,SS_LEFT,20,460,480,26);
        control(hwnd,L"BUTTON",L"Cerrar",IDCANCEL,WS_TABSTOP,516,451,126,36);
        control(hwnd,L"BUTTON",L"Aplicar plan",IDOK,WS_TABSTOP,654,451,178,36);
        SendMessageW(hwnd,DM_SETDEFID,IDCANCEL,0);
        SetFocus(GetDlgItem(hwnd,IDCANCEL));
        return FALSE;
    }
    if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL)) {
        EndDialog(hwnd,IDCANCEL);
        return TRUE;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == IDOK && HIWORD(wp) == BN_CLICKED) {
        EndDialog(hwnd,IDOK);
        return TRUE;
    }
    return FALSE;
}

INT_PTR CALLBACK comparisonProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        SetWindowLongPtrW(hwnd,DWLP_USER,lp);
        SetWindowTextW(hwnd,L"Comparar jugadores");
        control(hwnd,L"STATIC",L"",comparisonTable,SS_OWNERDRAW,18,15,744,380);
        control(hwnd,L"STATIC",L"Los rangos reflejan la confianza del informe de scouting.",0,SS_LEFT,23,416,570,25);
        control(hwnd,L"BUTTON",L"Cerrar",IDOK,WS_TABSTOP,632,407,130,36);
        return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL))) {
        EndDialog(hwnd,IDOK);
        return TRUE;
    }
    return FALSE;
}

struct Notice {
    std::wstring body;
    std::wstring title;
    bool question;
    bool scroll;
    int preferred;
};

INT_PTR CALLBACK noticeProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        const auto& notice=*reinterpret_cast<Notice*>(lp);
        SetWindowTextW(hwnd,notice.title.c_str());
        RECT r{};
        GetClientRect(hwnd,&r);
        const int right=r.right-18, y=r.bottom-53;
        auto body=control(hwnd,L"EDIT",L"",messageBody,ES_READONLY|ES_MULTILINE|ES_AUTOVSCROLL|
            (notice.scroll ? WS_VSCROLL : 0),18,16,right-18,y-32);
        SendMessageW(body,EM_LIMITTEXT,notice.body.size()+1,0);
        SetWindowTextW(body,notice.body.c_str());
        SendMessageW(body,EM_SETSEL,0,0);
        if (notice.question) {
            control(hwnd,L"BUTTON",L"No",IDNO,WS_TABSTOP,right-274,y,130,36);
            control(hwnd,L"BUTTON",L"S\u00ed",IDYES,WS_TABSTOP,right-134,y,134,36);
        } else {
            control(hwnd,L"BUTTON",L"Aceptar",IDOK,WS_TABSTOP,right-134,y,134,36);
        }
        SendMessageW(hwnd,DM_SETDEFID,notice.preferred,0);
        SetFocus(GetDlgItem(hwnd,notice.preferred));
        return FALSE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(hwnd,GetDlgItem(hwnd,IDNO)?IDNO:IDOK);
        return TRUE;
    }
    if (msg==WM_COMMAND && HIWORD(wp)==BN_CLICKED) {
        int result=LOWORD(wp);
        if (result==IDYES || result==IDNO || result==IDOK) {
            EndDialog(hwnd,result);
            return TRUE;
        }
    }
    return FALSE;
}

INT_PTR CALLBACK saleProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        const auto& career=*reinterpret_cast<const Career*>(lp);
        const auto& team=*career.myTeam;
        SetWindowTextW(hwnd,L"Vender jugador");
        control(hwnd,L"STATIC",L"Elige un jugador de tu plantilla para revisar la venta.",0,SS_LEFT,18,14,580,26);
        auto list=control(hwnd,L"LISTBOX",L"",saleList,WS_VSCROLL|LBS_HASSTRINGS|LBS_OWNERDRAWFIXED|
            LBS_NOINTEGRALHEIGHT|LBS_NOTIFY|WS_TABSTOP,18,48,584,306);
        auto button=control(hwnd,L"BUTTON",L"Revisar venta",IDOK,WS_TABSTOP,432,369,170,35);
        control(hwnd,L"BUTTON",L"Cancelar",IDCANCEL,WS_TABSTOP,288,369,134,35);
        bool found=false;
        for (const auto& player: team.players) {
            const bool available=!player.onLoan &&
                !transfer_market::hasPendingPreContract(career,team.name,player.name);
            const auto line=utf8ToWide(player.position+"\t"+player.name+"\t"+
                (available ? formatMoneyValue(transfer_market::directSaleFee(player)) : "No disponible"));
            const auto index=SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(line.c_str()));
            if (index<0) { EndDialog(hwnd,0); return TRUE; }
            SendMessageW(list,LB_SETITEMDATA,index,available);
            if (!found && available) {
                SendMessageW(list,LB_SETCURSEL,index,0);
                found=true;
            }
        }
        EnableWindow(button,found);
        SendMessageW(hwnd,DM_SETDEFID,IDOK,0);
        return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(hwnd,0);
        return TRUE;
    }
    if (msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==saleList)) {
        HWND list=GetDlgItem(hwnd,saleList);
        const auto row=SendMessageW(list,LB_GETCURSEL,0,0);
        const bool valid=row>=0 && SendMessageW(list,LB_GETITEMDATA,row,0)==TRUE;
        EnableWindow(GetDlgItem(hwnd,IDOK),valid);
        if (valid && (LOWORD(wp)==IDOK || HIWORD(wp)==LBN_DBLCLK)) EndDialog(hwnd,row+1);
        return TRUE;
    }
    return FALSE;
}

} // namespace

int message(HWND owner,const wchar_t* body,const wchar_t* title,UINT flags) {
    const bool question=(flags&MB_TYPEMASK)==MB_YESNO;
    Panel panel=question ? Panel::Question : Panel::Notice;
    if ((flags&MB_ICONMASK)==MB_ICONWARNING) panel=Panel::Warning;
    if ((flags&MB_ICONMASK)==MB_ICONERROR) panel=Panel::Error;
    Notice notice{{},title ? title : gameWindowTitle().c_str(),question,false,
                  question ? ((flags&MB_DEFMASK)==MB_DEFBUTTON2 ? IDNO : IDYES) : IDOK};
    for (auto p=body; p && *p; ++p) {
        if (*p==L'\n' && (p==body || p[-1]!=L'\r')) notice.body+=L'\r';
        notice.body+=*p;
    }
    const int width=notice.body.size()>310 ? 662 : 528;
    HDC dc=GetDC(owner);
    HFONT face=font(15,FW_NORMAL);
    auto old=SelectObject(dc,face);
    RECT size{0,0,width-85,0};
    DrawTextW(dc,notice.body.c_str(),-1,&size,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX|DT_EDITCONTROL);
    SelectObject(dc,old);
    DeleteObject(face);
    ReleaseDC(owner,dc);
    const RECT area=workArea(owner);
    const int limit=std::clamp<int>((area.bottom-area.top)*2/3-120,165,470);
    const int needed=std::max<int>(62,size.bottom+34);
    notice.scroll=needed>limit || size.right>width-85;
    const auto result=run(owner,{panel,width,std::min(needed,limit)+85,noticeProc,reinterpret_cast<LPARAM>(&notice)});
    return result==-1 ? (question?IDNO:IDCANCEL) : static_cast<int>(result);
}

INT_PTR form(HWND owner, Panel panel, DLGPROC proc, LPARAM data) {
    int w=640,h=508;
    switch(panel) {
        case Panel::Incoming: w=572; h=309; break;
        case Panel::Job: w=610; h=425; break;
        case Panel::Club: h=315; break;
        default: break;
    }
    return run(owner,{panel,w,h,proc,data});
}

bool editMarketFilters(HWND owner, TransferFilters& filters) {
    return run(owner,{Panel::TransferFilters,600,434,filtersProc,reinterpret_cast<LPARAM>(&filters)})==IDOK;
}

void showComparison(HWND owner, const TransferPreviewItem& first, const TransferPreviewItem& second) {
    Comparison pair{first,second};
    run(owner,{Panel::Comparison,780,460,comparisonProc,reinterpret_cast<LPARAM>(&pair)});
}

void showLineupPresets(AppState& state) {
    const auto choice = run(state.window,{Panel::LineupPresets,850,500,lineupProc,reinterpret_cast<LPARAM>(&state)});
    if (choice == lineupLoad || choice == lineupLoad+1) loadLineupPreset(state,choice-lineupLoad);
}

bool confirmOpponentPlan(HWND owner, const Career& career) {
    if (!career.myTeam) return false;
    const auto view = buildOpponentPreview(career);
    if (view.name.empty()) {
        const auto prompt = L"Tu club no tiene rival de liga esta fecha.\n\n¿Aplicar la preparación general?\n\n" +
            planLabel(view.plan.instruction) + L"  ·  " + planLabel(view.plan.training) +
            L"\nEnergía del DT   " + std::to_wstring(view.energy) + L" → " +
            std::to_wstring(std::max(0,view.energy-view.plan.energyCost));
        return message(owner,prompt.c_str(),L"Semana sin rival de liga",MB_YESNO|MB_DEFBUTTON2) == IDYES;
    }
    return run(owner,{Panel::Opponent,850,502,opponentProc,reinterpret_cast<LPARAM>(&view)}) == IDOK;
}

void showCups(AppState& state) {
    if (state.actionInProgress || state.simulationProgressActive || state.matchCenter.live ||
        (state.currentPage!=GuiPage::League && state.currentPage!=GuiPage::Calendar)) return;
    CupsView view{state,0,0,{},"","","",false};
    run(state.window,{Panel::Cups,820,570,cupsProc,reinterpret_cast<LPARAM>(&view)});
    if (view.changed) {
        refreshCurrentPage(state);
        setStatus(state,"Copa Chile · "+season_cup::status(state.career));
    }
}

void showCeremony(AppState& state,int index) {
    const auto& trophies=state.career.cups.honours;
    if (index<0 || index>=static_cast<int>(trophies.size())) return;
    CeremonyView view{trophies[index]};
    run(state.window,{Panel::Ceremony,656,362,ceremonyProc,reinterpret_cast<LPARAM>(&view)});
}

void showPlayerProfile(AppState& state) {
    if (!state.career.myTeam || state.actionInProgress || state.simulationProgressActive || state.matchCenter.live ||
        (state.currentPage!=GuiPage::Squad && state.currentPage!=GuiPage::Youth)) return;
    auto& team=*state.career.myTeam;
    const int i=team_mgmt::playerIndexByName(team,state.selectedPlayerName);
    if (i<0 || i>=static_cast<int>(team.players.size())) return;
    ProfileView view{team,team.players[i]};
    if (run(state.window,{Panel::PlayerProfile,722,511,profileProc,reinterpret_cast<LPARAM>(&view)})==IDOK) {
        refreshCurrentPage(state);
        setStatus(state,"Perfil actualizado para "+view.player.name+".");
    }
}

void showTeamDuties(AppState& state) {
    if (!state.career.myTeam || state.currentPage!=GuiPage::Tactics || state.actionInProgress ||
        state.matchCenter.live || state.simulationProgressActive) return;
    if (run(state.window,{Panel::TeamDuties,622,424,dutiesProc,reinterpret_cast<LPARAM>(state.career.myTeam)})==IDOK) {
        refreshCurrentPage(state);
        setStatus(state,"Capitán y lanzadores actualizados.");
    }
}

SheetAction showPlayerSheet(HWND owner, const PlayerSheet& player) {
    if (player.progress.empty() || player.seasons.empty()) return SheetAction::Close;
    SheetView view{player};
    const auto id=run(owner,{Panel::PlayerSheet,860,view.height()+78,sheetProc,reinterpret_cast<LPARAM>(&view)});
    if (id==IDC_INDIVIDUAL_TRAINING) return SheetAction::Training;
    return id==sheetProfile ? SheetAction::Profile : SheetAction::Close;
}

std::string chooseIndividualTraining(HWND owner, const Player& player) {
    TrainingView view{player,development::individualPlans(player),development::individualTrainingAdvice(player)};
    const auto result = run(owner,{Panel::IndividualTraining,756,434,trainingProc,reinterpret_cast<LPARAM>(&view)});
    return result == IDOK ? view.plans[view.choice].key : std::string{};
}

std::string pickSalePlayer(HWND owner, const Career& career) {
    if (!career.myTeam) return {};
    const auto chosen=run(owner,{Panel::Sale,620,420,saleProc,reinterpret_cast<LPARAM>(&career)});
    if (!career.myTeam || chosen<=0 || static_cast<size_t>(chosen)>career.myTeam->players.size()) return {};
    return career.myTeam->players[static_cast<size_t>(chosen-1)].name;
}

namespace {

INT_PTR CALLBACK editProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        const auto& menu = *reinterpret_cast<EditMenu*>(lp);
        const auto selection = SendMessageW(menu.edit, EM_GETSEL, 0, 0);
        const bool selected = LOWORD(selection) != HIWORD(selection);
        int y = 6;
        auto add = [&](int command, const wchar_t* label, bool enabled) {
            auto button = control(hwnd,L"BUTTON",label,command,WS_TABSTOP,6,y,192,29);
            EnableWindow(button,enabled);
            y += 32;
        };
        if (!menu.readOnly) {
            add(WM_UNDO,L"Deshacer",SendMessageW(menu.edit,EM_CANUNDO,0,0));
            add(WM_CUT,L"Cortar",selected);
        }
        add(WM_COPY,L"Copiar",selected);
        if (!menu.readOnly) {
            add(WM_PASTE,L"Pegar",IsClipboardFormatAvailable(CF_UNICODETEXT));
            add(WM_CLEAR,L"Eliminar",selected);
        }
        add(EM_SETSEL,L"Seleccionar todo",GetWindowTextLengthW(menu.edit)>0);
        return TRUE;
    }
    if (GetWindowLongPtrW(hwnd,DWLP_USER)) return FALSE;
    if (msg == WM_COMMAND && HIWORD(wp) == BN_CLICKED) {
        SetWindowLongPtrW(hwnd,DWLP_USER,1);
        EndDialog(hwnd,LOWORD(wp)==IDCANCEL ? 0 : LOWORD(wp));
        return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_ACTIVATE && LOWORD(wp)==WA_INACTIVE)) {
        SetWindowLongPtrW(hwnd,DWLP_USER,1);
        EndDialog(hwnd,0);
        return TRUE;
    }
    return FALSE;
}

LRESULT CALLBACK inputProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR combo) {
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(hwnd,inputProc,id);
    if (!combo && msg == WM_CONTEXTMENU) {
        POINT origin{static_cast<short>(LOWORD(lp)),static_cast<short>(HIWORD(lp))};
        if (lp==-1) {
            GetCaretPos(&origin);
            ClientToScreen(hwnd,&origin);
        }
        EditMenu menu{hwnd,origin,(GetWindowLongPtrW(hwnd,GWL_STYLE)&ES_READONLY)!=0};
        const auto command=run(GetAncestor(hwnd,GA_ROOT),{Panel::Edit,204,menu.readOnly ? 73 : 201,
                                                        editProc,reinterpret_cast<LPARAM>(&menu)});
        if (IsWindow(hwnd)) {
            SetFocus(hwnd);
            if (command==EM_SETSEL) SendMessageW(hwnd,EM_SETSEL,0,-1);
            else if (command==WM_COPY || command==WM_PASTE || command==WM_CUT || command==WM_CLEAR || command==WM_UNDO)
                SendMessageW(hwnd,static_cast<UINT>(command),0,0);
        }
        return 0;
    }
    if (combo && (msg==WM_PAINT || msg==WM_PRINTCLIENT)) {
        PAINTSTRUCT ps{};
        HDC dc = msg==WM_PAINT ? BeginPaint(hwnd,&ps) : reinterpret_cast<HDC>(wp);
        RECT r{};
        GetClientRect(hwnd,&r);
        const bool open = SendMessageW(hwnd,CB_GETDROPPEDSTATE,0,0);
        const bool enabled = IsWindowEnabled(hwnd);
        const bool focused = GetFocus()==hwnd || open;
        const int saved = SaveDC(dc);
        fill(dc,r,kThemePanel);
        drawRoundedPanel(dc,r,kThemeInput,focused ? mint : edge,8);
        const int x=r.right-15, y=r.bottom/2;
        text(dc,{9,1,r.right-29,r.bottom-1},caption(hwnd),
             reinterpret_cast<HFONT>(SendMessageW(hwnd,WM_GETFONT,0,0)),enabled ? kThemeText : kThemeMuted);
        HPEN pen=CreatePen(PS_SOLID,2,focused ? mint : kThemeMuted);
        auto old=SelectObject(dc,pen);
        const int d=open ? -2 : 2;
        MoveToEx(dc,x-5,y-d,nullptr);
        LineTo(dc,x,y+d);
        LineTo(dc,x+5,y-d);
        SelectObject(dc,old);
        DeleteObject(pen);
        RestoreDC(dc,saved);
        if (msg==WM_PAINT) EndPaint(hwnd,&ps);
        return 0;
    }
    if (combo && msg==WM_ERASEBKGND) return 1;
    const auto result = DefSubclassProc(hwnd,msg,wp,lp);
    if (combo && (msg==CB_SETCURSEL || msg==CB_SHOWDROPDOWN || msg==WM_KILLFOCUS ||
                  msg==WM_SETFOCUS || msg==WM_ENABLE || msg==WM_KEYDOWN || msg==WM_LBUTTONUP))
        InvalidateRect(hwnd,nullptr,FALSE);
    return result;
}

} // namespace

void styleInput(HWND control) {
    const bool combo=isType(control,L"ComboBox");
    if (combo && (GetWindowLongPtrW(control,GWL_STYLE)&3)!=CBS_DROPDOWNLIST) return;
    SetWindowSubclass(control,inputProc,frameId,combo);
    if (combo) {
        COMBOBOXINFO info{};
        info.cbSize=sizeof(info);
        if (GetComboBoxInfo(control,&info) && info.hwndList) styleScrollbar(info.hwndList);
    }
}

void styleMain(HWND window) {
    SetWindowTextW(window, gameWindowTitle().c_str());
    auto frame = std::make_unique<Frame>(Panel::Main,scaleFor(window,500,240));
    if (!SetWindowSubclass(window,frameProc,frameId,reinterpret_cast<DWORD_PTR>(frame.get()))) return;
    frame.release();
    SetWindowPos(window,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
}

void styleWindow(HWND window,Panel panel) {
    switch (panel) {
        case Panel::Archive: SetWindowTextW(window,L"Historial de partidos"); break;
        case Panel::World: SetWindowTextW(window,L"Historial global de resultados"); break;
        case Panel::Report: SetWindowTextW(window,L"Informe del partido"); break;
        case Panel::Summary: SetWindowTextW(window,L"Resumen final del partido"); break;
        default: break;
    }
    RECT size{};
    GetWindowRect(window,&size);
    if (panel==Panel::World) attach(window,panel,1072,628,scaleFor(window,1072,628));
    else attach(window,panel,size.right-size.left,size.bottom-size.top-32,1.0);
}

bool routeKey(HWND window,MSG& msg) {
    if (msg.message!=WM_KEYDOWN || (msg.hwnd!=window && !IsChild(window,msg.hwnd))) return false;
    if (isType(msg.hwnd,L"ComboBox") && SendMessageW(msg.hwnd,CB_GETDROPPEDSTATE,0,0)) return false;
    if (msg.wParam==VK_ESCAPE) {
        PostMessageW(window,WM_CLOSE,0,0);
        return true;
    }
    if (msg.wParam==VK_TAB) {
        HWND next=GetNextDlgTabItem(window,GetFocus(),GetKeyState(VK_SHIFT)<0);
        if (next) SetFocus(next);
        return next!=nullptr;
    }
    if (msg.wParam==VK_RETURN && isType(msg.hwnd,L"Button")) {
        SendMessageW(msg.hwnd,BM_CLICK,0,0);
        return true;
    }
    return false;
}

} // namespace gui_win32::dialogs
#endif
