#pragma once

// FOOTBALLITO_MODERN_MATCH_1454Q5
// Reskin exclusivamente grafico del encabezado / zona informativa de Match Center.
// No toca la simulacion ni la serializacion y no captura interacciones.
#include "footballito_match_sequence_1454q14d.h" // FOOTBALLITO_SEQUENCE_1454Q14D
#include "footballito_match_motion_1454q14c.h" // FOOTBALLITO_SMOOTH_1454Q14C
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
#include "footballito_pitch_1454q3.h"
#include "footballito_match_motion_1454q14b.h" // FOOTBALLITO_MOTION_1454Q14B
#include "gui/gui_dialogs.h"
#include "gui/match_pitch_picker.h"
#include "gui/match_controls.h"
#include "gui/match_advice.h"
#include "simulation/player_rating_system.h"

namespace gui_win32 {
bool drawDashboardClubCrest(HDC dc, const RECT& rect, const std::string& teamName);
}

namespace footballito_match_modern_1454q5 {
struct ViewData {
    std::string homeTeam;
    std::string awayTeam;
    // Contexto corto de la transmisión: competición/jornada, sin afectar el motor.
    std::string matchContext;
    std::string venue;
    std::string phase;
    std::string detail;
    std::vector<std::string> events;
    std::string tactics;
    std::string instruction;
    int minute = 0;
    bool paused = false;
    bool playbackHoldingResult = false; // FOOTBALLITO_PRESENTATION_1454Q14E
    int simulationClockMinute = -1; // FOOTBALLITO_CLOCK_1454Q14E2
    double animationFrame = 0;
    bool halftime = false;
    int halftimeStartFrame = -1;
    // FOOTBALLITO_EVENT2D_1454Q10B - acciones recibidas del motor.
    int eventType = 0;
    int eventZone = 0;
    bool eventAway = false;
    double eventElapsedFrames = 0;
    match_formation::Teams teams{};
    std::array<const std::vector<std::string>*, 2> playerNames{};
    const player_rating_system::PlayerLiveRating* selectedRating = nullptr;
    int energy = -1;
    bool canChange = false;
    bool userIsHome = true, canOrder = false;
    gui_win32::MatchControls* controls = nullptr;
    const std::vector<gui_win32::VisualMatchAction2D>* actions = nullptr;
    match_advice::Suggestion advice;
    RECT* changeRect = nullptr;
    int shooterIndex = -1, assisterIndex = -1;
    const gui_win32::VisualMatchAction2D* goal = nullptr;
    int homeShotsOnTarget = 0;
    int awayShotsOnTarget = 0;
    bool shotsOnTargetAvailable = false;
};

inline int w(const RECT& r) { return r.right - r.left; }
inline int h(const RECT& r) { return r.bottom - r.top; }
inline COLORREF background() { return RGB(7, 20, 32); }
inline COLORREF panelColor() { return RGB(10, 31, 46); }
inline COLORREF borderColor() { return RGB(34, 77, 99); }
inline COLORREF muted() { return RGB(147, 178, 194); }
inline COLORREF white() { return RGB(237, 248, 250); }
inline COLORREF gold() { return RGB(239, 188, 78); }
inline COLORREF green() { return RGB(46, 200, 132); }
inline COLORREF blue() { return RGB(66, 153, 235); }

inline int px(int v, int dpi) { return std::max(1, MulDiv(v, std::max(72, dpi), 96)); }

inline HFONT font(int size, int weight, int dpi) {
    return CreateFontW(-px(size, dpi), 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

inline std::wstring wide(const std::string& value) {
    if (value.empty()) return std::wstring();
    UINT codepage = CP_UTF8;
    int length = MultiByteToWideChar(codepage, MB_ERR_INVALID_CHARS,
        value.c_str(), static_cast<int>(value.size()), nullptr, 0);
    if (!length) {
        codepage = CP_ACP;
        length = MultiByteToWideChar(codepage, 0, value.c_str(),
            static_cast<int>(value.size()), nullptr, 0);
    }
    if (length <= 0) return L"";
    std::wstring result(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(codepage, 0, value.c_str(),
        static_cast<int>(value.size()), &result[0], length);
    return result;
}

inline void fill(HDC dc, RECT r, COLORREF color) {
    if (w(r) <= 0 || h(r) <= 0) return;
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &r, brush);
    DeleteObject(brush);
}

inline void panel(HDC dc, RECT r, COLORREF fillColor, COLORREF frameColor, int radius) {
    if (w(r) <= 0 || h(r) <= 0) return;
    HBRUSH brush = CreateSolidBrush(fillColor);
    HPEN pen = CreatePen(PS_SOLID, 1, frameColor);
    HGDIOBJ prevBrush = SelectObject(dc, brush);
    HGDIOBJ prevPen = SelectObject(dc, pen);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
    SelectObject(dc, prevBrush);
    SelectObject(dc, prevPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

inline void label(HDC dc, RECT r, const std::wstring& str,
                  HFONT face, COLORREF color, UINT align = DT_LEFT,
                  bool multiline = false) {
    if (str.empty() || w(r) <= 0 || h(r) <= 0) return;
    const HGDIOBJ old = SelectObject(dc, face ? static_cast<HGDIOBJ>(face)
                                               : GetStockObject(DEFAULT_GUI_FONT));
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, str.c_str(), -1, &r,
        align | (multiline ? (DT_WORDBREAK | DT_TOP | DT_NOPREFIX | DT_END_ELLIPSIS) :
                 (DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX)));
    SelectObject(dc, old);
}

inline std::string trim(const std::string& v) {
    const size_t a = v.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    const size_t b = v.find_last_not_of(" \t\r\n");
    return v.substr(a, b - a + 1);
}

inline std::string scoreFromPhase(const std::string& phase) {
    // Formato actual: "EN VIVO | 67' | Local 1 - 0 Visitante".
    // Extraer solo cifras que realmente aparezcan en la fase.
    for (size_t i = 0; i < phase.size(); ++i) {
        if (phase[i] < '0' || phase[i] > '9') continue;
        size_t a = i;
        while (i < phase.size() && phase[i] >= '0' && phase[i] <= '9') ++i;
        if (i - a > 2) continue;
        size_t sep = i;
        while (sep < phase.size() && phase[sep] == ' ') ++sep;
        if (sep >= phase.size() || phase[sep] != '-') continue;
        ++sep;
        while (sep < phase.size() && phase[sep] == ' ') ++sep;
        const size_t b = sep;
        while (sep < phase.size() && phase[sep] >= '0' && phase[sep] <= '9') ++sep;
        if (sep > b && sep - b <= 2)
            return phase.substr(a, i - a) + " - " + phase.substr(b, sep - b);
    }
    // En los primeros cuadros del directo el motor todavía no ha publicado
    // la línea completa; un partido que acaba de comenzar debe mostrar 0-0,
    // no dos guiones que parecen un marcador roto.
    return phase.rfind("EN VIVO |", 0) == 0 ? "0 - 0" : "- : -";
}

inline std::string statSegment(const std::string& detail, const char* labelName) {
    const std::string labelText(labelName);
    const size_t p = detail.find(labelText);
    if (p == std::string::npos) return "";
    const size_t start = p + labelText.size();
    const size_t end = detail.find('|', start);
    return trim(detail.substr(start, end == std::string::npos ?
        std::string::npos : end - start));
}

inline bool statValues(const std::string& segment, double& left, double& right) {
    size_t pos = segment.find_first_of("0123456789");
    if (pos == std::string::npos) return false;
    char* endFirst = nullptr;
    left = std::strtod(segment.c_str() + pos, &endFirst);
    if (!endFirst || endFirst == segment.c_str() + pos) return false;
    const size_t after = static_cast<size_t>(endFirst - segment.c_str());
    pos = segment.find_first_of("0123456789", after);
    if (pos == std::string::npos) return false;
    char* endSecond = nullptr;
    right = std::strtod(segment.c_str() + pos, &endSecond);
    return endSecond && endSecond != segment.c_str() + pos &&
        std::isfinite(left) && std::isfinite(right) && left >= 0 && right >= 0;
}

inline std::wstring clockLabel(const ViewData& data) {
    if (data.playbackHoldingResult) {
        const auto minute = std::to_wstring(std::max(0, data.minute));
        return L"Jugada " + minute + L"′ · Reloj " +
               std::to_wstring(std::max(0, data.simulationClockMinute)) + L"′";
    }
    const std::string prefix = "EN VIVO | ";
    if (data.phase.rfind(prefix, 0) == 0) {
        const auto end = data.phase.find('\'', prefix.size());
        if (end != std::string::npos && end > prefix.size() && end - prefix.size() <= 8) {
            const auto time = data.phase.substr(prefix.size(), end - prefix.size());
            if (time.find_first_not_of("0123456789+") == std::string::npos) return wide(time) + L"′";
        }
    }
    return std::to_wstring(std::max(0, data.minute)) + L"′";
}
// FOOTBALLITO_KITS_1454Q7
// Colores deportivos aproximados por club para el visor 2D. Pueden existir
// indumentarias especiales no representadas aqui. No modifica las bases de datos.
struct KitColors {
    COLORREF shirt;
    COLORREF trim;
    COLORREF number;
};
inline std::string asciiLower(std::string value) {
    for (char& c : value) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    }
    return value;
}
inline bool contains(const std::string& name, const char* part) {
    return name.find(part) != std::string::npos;
}
inline KitColors kitOf(const std::string& club, bool awayKit) {
    const std::string n = asciiLower(club);
    const COLORREF W = RGB(245,247,247), K = RGB(18,28,36);
    const COLORREF B = RGB(34,91,194), G = RGB(27,137,82);
    const COLORREF R = RGB(204,45,53), Y = RGB(244,200,53);
    const COLORREF O = RGB(228,114,32), V = RGB(129,66,161);
    const COLORREF C = RGB(80,179,216);
    if (contains(n,"colo-colo")) return awayKit ? KitColors{K,W,W} : KitColors{W,K,K};
    if (contains(n,"catolica") || contains(n,"católica")) return awayKit ? KitColors{B,W,W} : KitColors{W,B,B};
    if (contains(n,"universidad de chile")) return awayKit ? KitColors{R,W,W} : KitColors{B,R,W};
    if (contains(n,"audax")) return awayKit ? KitColors{W,G,G} : KitColors{G,W,W};
    if (contains(n,"ohiggins") || contains(n,"o'higgins")) return awayKit ? KitColors{W,C,B} : KitColors{C,W,K};
    if (contains(n,"cobreloa") || contains(n,"cobresal")) return awayKit ? KitColors{W,O,O} : KitColors{O,W,K};
    if (contains(n,"everton")) return awayKit ? KitColors{Y,B,B} : KitColors{B,Y,W};
    if (contains(n,"palestino")) return awayKit ? KitColors{G,R,W} : KitColors{W,R,K};
    if (contains(n,"coquimbo")) return awayKit ? KitColors{K,Y,W} : KitColors{Y,K,K};
    if (contains(n,"huachipato")) return awayKit ? KitColors{W,B,B} : KitColors{B,K,W};
    if (contains(n,"serena") || contains(n,"san marcos")) return awayKit ? KitColors{W,R,R} : KitColors{R,W,W};
    if (contains(n,"nublense") || contains(n,"ñublense") || contains(n,"union la calera") || contains(n,"unión la calera"))
        return awayKit ? KitColors{W,R,R} : KitColors{R,W,W};
    if (contains(n,"conce") && contains(n,"universidad")) return awayKit ? KitColors{B,Y,W} : KitColors{Y,B,K};
    if (contains(n,"concepcion") || contains(n,"concepción")) return awayKit ? KitColors{W,V,V} : KitColors{V,W,W};
    if (contains(n,"rangers") || contains(n,"limache")) return awayKit ? KitColors{K,R,W} : KitColors{R,K,W};
    if (contains(n,"temuco") || contains(n,"wanderers") || contains(n,"puerto montt") || contains(n,"velasquez") || contains(n,"velásquez"))
        return awayKit ? KitColors{W,G,G} : KitColors{G,W,W};
    if (contains(n,"lota schwager")) return awayKit ? KitColors{K,G,W} : KitColors{G,K,W};
    if (contains(n,"magallanes") || contains(n,"antofagasta") || contains(n,"iquique"))
        return awayKit ? KitColors{W,C,B} : KitColors{C,W,K};
    if (contains(n,"santiago morning")) return awayKit ? KitColors{K,W,W} : KitColors{W,K,K};
    if (contains(n,"santiago city")) return awayKit ? KitColors{W,B,B} : KitColors{B,W,W};
    if (contains(n,"santiago") && contains(n,"san felipe")) return awayKit ? KitColors{R,W,W} : KitColors{W,R,R};
    if (contains(n,"san luis")) return awayKit ? KitColors{K,Y,W} : KitColors{Y,K,K};
    if (contains(n,"rengo") || contains(n,"linares") || contains(n,"osorno") || contains(n,"recoleta"))
        return awayKit ? KitColors{W,B,B} : KitColors{B,W,W};
    if (contains(n,"trasandino")) return awayKit ? KitColors{W,B,B} : KitColors{B,W,W};
    if (contains(n,"unión española") || contains(n,"union espanola"))
        return awayKit ? KitColors{W,R,R} : KitColors{R,Y,W};
    if (contains(n,"curico") || contains(n,"curicó")) return awayKit ? KitColors{R,W,W} : KitColors{W,R,R};
    if (contains(n,"fernandez vial") || contains(n,"fernández vial")) return awayKit ? KitColors{K,Y,W} : KitColors{Y,K,K};
    if (contains(n,"naval")) return awayKit ? KitColors{W,B,B} : KitColors{B,W,W};
    if (contains(n,"independiente")) return awayKit ? KitColors{W,R,R} : KitColors{R,W,W};
    return awayKit ? KitColors{O,K,K} : KitColors{B,W,W};
}
inline int kitDistance(COLORREF a, COLORREF b) {
    const int dr = static_cast<int>(GetRValue(a))-static_cast<int>(GetRValue(b));
    const int dg = static_cast<int>(GetGValue(a))-static_cast<int>(GetGValue(b));
    const int db = static_cast<int>(GetBValue(a))-static_cast<int>(GetBValue(b));
    return dr*dr + dg*dg + db*db;
}
inline KitColors matchKit(const ViewData& data, bool away) {
    const auto home = kitOf(data.homeTeam, false);
    if (!away) return home;
    auto other = kitOf(data.awayTeam, true);
    if (kitDistance(home.shirt, other.shirt) < 13000) other = kitOf(data.awayTeam, false);
    if (kitDistance(home.shirt, other.shirt) < 13000) {
        const COLORREF dark = RGB(18,29,43), light = RGB(242,248,248);
        other = kitDistance(home.shirt, dark) > kitDistance(home.shirt, light)
              ? KitColors{dark,light,light} : KitColors{light,dark,dark};
    }
    return other;
}

inline std::wstring playerLabel(const ViewData& data, int team, int slot) {
    const auto& lineup = data.teams[team];
    const int roster = lineup.roster[slot];
    const auto* names = data.playerNames[team];
    std::wstring name = L"#" + std::to_wstring(lineup.shirt(slot));
    if (names && roster >= 0 && roster < static_cast<int>(names->size()))
        name += L"  " + wide((*names)[roster]);
    return name;
}

// Al fijar la ficha debajo de la cronología, los 22 dorsales quedan accesibles
// y el botón de cambio se mantiene en el mismo sitio aunque el balón se mueva.
inline int drawPlayerCard(HDC dc, const RECT& feed, const ViewData& data, int dpi, int index) {
    const auto s = [dpi](int value){ return px(value,dpi); };
    const auto* stats = data.selectedRating;
    const bool details = stats && !stats->playerName.empty();
    const bool button = data.canChange && data.changeRect;
    const bool order = data.canOrder && data.controls;
    const bool editing = order && data.controls->choosingOrder;
    std::wstring current;
    if (order) for (const auto& cmd : data.controls->orders) {
        if (cmd.player != data.teams[index/11].roster[index%11] || cmd.duty == match_orders::Duty::Normal) continue;
        if (cmd.duty==match_orders::Duty::Mark && data.teams[1-index/11].slotFor(cmd.target)<0) continue;
        current = wide(match_orders::label(cmd.duty));
        if (cmd.duty==match_orders::Duty::Mark) current += L" a #" + std::to_wstring(cmd.target+1);
    }
    const int actionHeight = editing ? 96 : (button || order) ? 33 : 0;
    const int height = 32 + (details ? 26 : 0) + (data.energy >= 0 ? 25 : 0) + actionHeight +
                       (current.empty() ? 0 : 21);
    RECT card{feed.left+s(7),feed.bottom-s(height+7),feed.right-s(7),feed.bottom-s(7)};
    const int left = card.left+s(9), right = card.right-s(9);
    const COLORREF cyan = RGB(102,235,255);
    const auto kit = matchKit(data,index>=11);
    HFONT face = font(14,FW_SEMIBOLD,dpi);
    HFONT small = font(12,FW_SEMIBOLD,dpi);
    panel(dc,card,RGB(5,27,46),cyan,s(9));
    panel(dc,{left,card.top+s(9),left+s(12),card.top+s(21)},kit.shirt,kit.trim,s(4));
    int row = card.top+s(29);
    label(dc,{left+s(18),card.top,right,row},playerLabel(data,index/11,index%11),face,white());
    if (details) {
        using match_formation::Role;
        const auto role = data.teams[index/11].role(index%11);
        const bool keeper = role == Role::Keeper;
        const wchar_t* position = keeper ? L"ARQ" : role == Role::Defender ? L"DEF" :
                                  role == Role::Midfielder ? L"MED" : L"DEL";
        const auto line = keeper ? L"Atajadas " + std::to_wstring(stats->saves)
            : L"Tiros " + std::to_wstring(stats->shots) + L"  ·  Goles " + std::to_wstring(stats->goals);
        const bool compact = w(card) < s(241);
        const int gradeLeft = right-s(compact ? 36 : 63);
        const int bottom = row+s(23);
        label(dc,{left,row,left+s(30),bottom},position,small,cyan);
        label(dc,{left+s(32),row,gradeLeft-s(stats->yellowCards ? 16 : 3),bottom},line,small,RGB(210,228,240));
        if (stats->yellowCards)
            fill(dc,{gradeLeft-s(13),row+s(5),gradeLeft-s(5),bottom-s(5)},RGB(255,213,66));
        const int score = static_cast<int>(std::lround(stats->rating*10));
        const auto value = std::to_wstring(score/10) + L"," + std::to_wstring(score%10);
        const COLORREF color = score >= 70 ? RGB(99,241,184) : score < 60 ? RGB(255,165,122) : white();
        RECT grade{gradeLeft,row,right,bottom};
        panel(dc,grade,RGB(18,54,72),RGB(43,86,106),s(7));
        label(dc,grade,compact ? value : L"Nota  " + value,small,color,DT_CENTER);
        row += s(26);
    }
    if (data.energy >= 0) {
        const int energy = std::clamp(data.energy,0,100);
        const COLORREF tint = energy<55 ? RGB(255,145,118) : energy<75 ? gold() : green();
        label(dc,{left,row,left+s(50),row+s(23)},L"Energía",small,muted());
        label(dc,{right-s(39),row,right,row+s(23)},std::to_wstring(energy)+L"%",small,tint,DT_RIGHT);
        RECT bar{left+s(53),row+s(8),right-s(42),row+s(15)};
        fill(dc,bar,RGB(36,70,85));
        bar.right = bar.left + MulDiv(w(bar),energy,100);
        if (energy > 0) fill(dc,bar,tint);
    }
    const int mid = (left+right)/2;
    const int y = card.bottom-s(actionHeight);
    if (!current.empty()) label(dc,{left,y-s(23),right,y-s(2)},current,small,gold());
    if (order) {
        auto& c=*data.controls;
        c.orderButton = {button && !editing ? mid+s(2) : left,y,right,y+s(27)};
        panel(dc,c.orderButton,RGB(22,61,85),RGB(71,155,195),s(7));
        label(dc,c.orderButton,editing ? L"Volver" : L"Órdenes",face,white(),DT_CENTER);
        if (editing && c.marking >= 0) {
            label(dc,{left,y+s(37),right,card.bottom-s(3)},L"Pulsa el dorsal del rival que quieres marcar.",small,gold(),DT_CENTER,true);
        } else if (editing) {
            const wchar_t* names[]={L"Normal",L"Atacar más",L"Quedarse",L"Marcar…"};
            for (int i=0;i<4;++i) {
                const int top=y+s(32+31*(i/2));
                auto& box=c.choices[i];
                box={i%2 ? mid+s(2) : left,top,i%2 ? right : mid-s(2),top+s(27)};
                panel(dc,box,RGB(13,69,68),RGB(74,171,156),s(6));
                label(dc,box,names[i],small,white(),DT_CENTER);
            }
        }
    }
    if (button && !editing) {
        RECT change{left,card.bottom-s(33),order ? mid-s(2) : right,card.bottom-s(6)};
        *data.changeRect = change;
        panel(dc,change,RGB(14,94,74),RGB(86,219,163),s(7));
        label(dc,change,L"Cambiar",face,white(),DT_CENTER);
    }
    if (small) DeleteObject(small);
    if (face) DeleteObject(face);
    return card.top-s(6);
}

// Vista 2D interpolada: movimientos plausibles entre los eventos reales.
// El motor entrega eventos/minutos, no posiciones GPS de los 22 futbolistas.
// Por tanto, esta representacion visual NO altera ni inventa resultados.
inline void drawLivePitch(HDC dc, const RECT& frame, const ViewData& data, int dpi,
                          footballito_match_motion_1454q14c::MotionState& motion,
                          gui_win32::PitchPicker& picker) {
    picker.beginFrame(0);
    if (data.halftime) picker.clear();
    const int saved = SaveDC(dc);
    if (!saved) return;
    IntersectClipRect(dc, frame.left, frame.top, frame.right, frame.bottom);
    panel(dc, frame, RGB(9, 45, 39), RGB(30, 93, 73), px(12,dpi));
    HFONT noteFont = font(12, FW_SEMIBOLD, dpi);
    const auto s = [dpi](int n) {return px(n,dpi);};
    const bool replaying = data.controls && data.controls->replaying;
    // La cabecera del campo tiene dos filas: la primera identifica el estadio
    // y la hora; la segunda queda reservada para la fase de la jugada. Esto
    // evita que el nombre largo del recinto se mezcle con "REMATE" o "GOL".
    const int captionEnd = frame.left + s(8) + s(150);
    int nameRight = frame.right - s(8);
    if (data.controls) {
        auto& c = *data.controls;
        c.talks = {};
        const auto captionButton = [&](RECT box, const std::wstring& text, bool active) {
            panel(dc,box,active ? RGB(18,79,69) : RGB(12,54,48),active ? green() : borderColor(),s(6));
            label(dc,box,text,noteFont,active ? white() : muted(),DT_CENTER);
        };
        c.audioButton = {frame.right-s(76),frame.top+s(3),frame.right-s(6),frame.top+s(26)};
        captionButton(c.audioButton,c.muted ? L"Sin audio" : L"Sonido",!c.muted);
        c.replayButton = {};
        nameRight = c.audioButton.left - s(4);
        if (c.replayClip.type) {
            c.replayButton = {nameRight-s(90),frame.top+s(3),nameRight,frame.top+s(26)};
            captionButton(c.replayButton,replaying ? L"Volver" :
                c.replayClip.type == 3 ? L"Repetir gol" : L"Repetir",true);
            nameRight = c.replayButton.left-s(4);
        }
    }
    std::wstring title = data.venue.empty() ? (data.controls ? L"Vista 2D" : L"Repetición 2D")
                                            : L"ESTADIO  |  " + wide(data.venue);
    if (replaying) {
        title = L"Repetición " + wide(matchClock(data.controls->replayClip.minute,
                                                 data.controls->replayClip.addedMinute));
    } else if (data.controls) {
        const auto& c = *data.controls;
        if (c.round && c.round->kickoff)
            title += L"  |  " + wide(footballito_calendar::hourLabel(c.round->kickoff));
        if (!c.weather.empty()) title += L"  |  " + wide(c.weather);
    }
    // El clima ya aparece en la cabecera principal. Rehacer esta línea como
    // una identificación corta del campo evita repetir información y deja
    // espacio para la fase de la jugada en su propia fila.
    if (!replaying) {
        title = data.venue.empty() ? L"CANCHA 2D" : L"ESTADIO  ·  " + wide(data.venue);
        if (data.controls && data.controls->round && data.controls->round->kickoff)
            title += L"  ·  " + wide(footballito_calendar::hourLabel(data.controls->round->kickoff));
    }
    const int titleRight = static_cast<int>(std::max<LONG>(frame.left+s(112), nameRight-s(4)));
    label(dc,{frame.left+s(8),frame.top,titleRight,frame.top+s(28)},title,noteFont,
          replaying ? gold() : RGB(211,244,226));
    const RECT pitch{frame.left + px(13,dpi),frame.top + px(46,dpi),
                     frame.right - px(13,dpi),frame.bottom - px(12,dpi)};
    const int pw = w(pitch), ph = h(pitch);
    if (pw < 125 || ph < 80) {
        if (noteFont) DeleteObject(noteFont);
        RestoreDC(dc,saved);
        return;
    }
    fill(dc, pitch, RGB(23, 103, 67));
    for (int j = 0; j < 12; ++j) {
        if (j % 2 == 0) {
            fill(dc, RECT{pitch.left + pw*j/12,pitch.top,
                          pitch.left + pw*(j+1)/12,pitch.bottom},RGB(27,116,73));
        }
    }
    HPEN line = CreatePen(PS_SOLID, std::max(1,px(1,dpi)),RGB(225,243,228));
    HGDIOBJ oldPen = SelectObject(dc, line);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    Rectangle(dc,pitch.left+1,pitch.top+1,pitch.right-1,pitch.bottom-1);
    MoveToEx(dc,pitch.left+pw/2,pitch.top,nullptr);
    LineTo(dc,pitch.left+pw/2,pitch.bottom);
    const int cr = std::max(9, std::min(ph/7, pw/11));
    Ellipse(dc,pitch.left+pw/2-cr,pitch.top+ph/2-cr,
            pitch.left+pw/2+cr,pitch.top+ph/2+cr);
    Rectangle(dc,pitch.left,pitch.top+ph/4,pitch.left+pw/7,pitch.bottom-ph/4);
    Rectangle(dc,pitch.right-pw/7,pitch.top+ph/4,pitch.right,pitch.bottom-ph/4);
    Rectangle(dc,pitch.left,pitch.top+ph*38/100,pitch.left+pw/23,pitch.bottom-ph*38/100);
    Rectangle(dc,pitch.right-pw/23,pitch.top+ph*38/100,pitch.right,pitch.bottom-ph*38/100);
    const int centerY = pitch.top + ph/2;
    for (int side : {-1, 1}) {
        const int x = side < 0 ? pitch.left : pitch.right;
        const int net = x + side*px(8,dpi);
        const int halfGoal = ph/16;
        Rectangle(dc, std::min(x,net), centerY-halfGoal, std::max(x,net)+1, centerY+halfGoal);
        for (int y = centerY-halfGoal+4; y < centerY+halfGoal; y += 4) {
            MoveToEx(dc, x, y, nullptr);
            LineTo(dc, net, y);
        }
        const int spot = x - side*pw/10;
        Ellipse(dc, spot-2, centerY-2, spot+3, centerY+3);
    }
    Ellipse(dc, pitch.left+pw/2-2, centerY-2, pitch.left+pw/2+3, centerY+3);
    SelectObject(dc,oldPen);
    SelectObject(dc,oldBrush);
    DeleteObject(line);

    // El ultimo evento real determina que equipo presiona y en que zona.
    // FOOTBALLITO_SMOOTHPLAY_1454Q8
    // Movimiento continuo: no hay cambios bruscos de foco cuando llega un evento.
    const double time = static_cast<double>(data.animationFrame) * 0.11;
    const double focus = 0.50 + 0.08 * std::sin(time * 0.23);
    // FOOTBALLITO_HALFTIME_1454Q9
    const double exitProgress = data.halftime
        ? std::max(0.0,std::min(1.0,
            static_cast<double>(data.animationFrame - data.halftimeStartFrame) / 16.0))
        : 0.0;
    if (data.halftime && exitProgress >= 1.0) {
        const int halfWidth = std::min(pw/2-px(10,dpi), px(186,dpi));
        const int cx = pitch.left + pw/2;
        const int band = std::min(s(18),ph/6);
        panel(dc, {cx-halfWidth,centerY-3*band,cx+halfWidth,centerY+3*band},
              RGB(8,35,41),RGB(92,208,163),s(14));
        label(dc,{cx-halfWidth,centerY-3*band,cx+halfWidth,centerY-band},
              L"Descanso  ·  Charla de vestuario",noteFont,white(),DT_CENTER);
        if (data.controls) {
            auto& c = *data.controls;
            const wchar_t* options[] = {L"Motivar",L"Felicitar",L"Exigir"};
            const wchar_t* detail[] = {L"Elige una charla o pulsa Continuar",
                L"Sube la moral, sobre todo si vas perdiendo",
                L"Más orden y calma para conservar la ventaja",
                L"Más ataque a costa de la defensa"};
            for (int i=0; i<3; ++i) {
                RECT box{cx-halfWidth+s(6)+i*(2*halfWidth-s(12))/3,centerY-band,
                         cx-halfWidth+s(2)+(i+1)*(2*halfWidth-s(12))/3,centerY+band};
                c.talks[i] = box;
                const bool active = c.talk==i+1;
                panel(dc,box,active ? RGB(12,96,78) : RGB(20,53,66),active ? green() : muted(),s(6));
                label(dc,box,options[i],noteFont,white(),DT_CENTER);
            }
            label(dc,{cx-halfWidth+s(5),centerY+band,cx+halfWidth-s(5),centerY+3*band},
                  detail[c.talk],noteFont,c.talk ? green() : muted(),DT_CENTER);
        }
        if(noteFont) DeleteObject(noteFont);
        RestoreDC(dc,saved);
        return;
    }
    // Seguir minuto del panel (actualizado por minuto), no el del motor
    // (que en esta version solo se publica a intervalos).
    bool secondHalf = data.minute > 45;
    const std::string prefix = "EN VIVO | ";
    const std::size_t clockPos = data.phase.find(prefix);
    if (clockPos != std::string::npos) {
        const int phaseMinute = std::atoi(data.phase.c_str() + clockPos + prefix.size());
        if (phaseMinute > 45 && !data.playbackHoldingResult) secondHalf = true; // FOOTBALLITO_CLOCK_1454Q14E2
    }
    if (replaying) secondHalf = data.controls->replayClip.minute > 45;
    namespace seq = footballito_match_sequence_1454q14d;
    const auto playSequence = data.halftime ? seq::Scene{} :
        seq::build(data.eventType, data.eventZone, data.eventAway, secondHalf,
                   data.eventElapsedFrames, data.teams, data.shooterIndex, data.assisterIndex);
    const auto desiredPlayerPosition = [&](int team, int i, double& x, double& y) {
        const auto base = data.teams[team].position(i, team == 1, secondHalf);
        const double run = std::sin(time*0.95 + i*1.73 + team*2.8);
        const double sway = std::cos(time*1.12 + i*1.18 + team);
        const double shift = (focus - 0.5) * (i == 0 ? 0.015 : 0.13);
        x = std::clamp(base.x + (secondHalf ? -1 : 1)*(shift + (i == 0 ? 0.002 : 0.019)*run), 0.035, 0.965);
        y = std::clamp(base.y + (i == 0 ? 0.004 : 0.025)*sway, 0.035, 0.965);
        if (data.halftime) {
            x += (0.50 - x) * exitProgress;
            y += (1.08 - y) * exitProgress;
        }
        // FOOTBALLITO_MOTION_1454Q14B: reaccion por zona, suave y no persistente.
        if (!data.halftime) {
            footballito_match_motion_1454q14b::reactToVisibleEvent(
                team, data.teams[team].role(i), data.eventType, data.eventZone, data.eventAway,
                secondHalf, data.eventElapsedFrames, x, y);
        }
    };
    // FOOTBALLITO_SMOOTH_1454Q14C: destinos en formacion y estado visual continuo.
    // Calcular exactamente 22 destinos; solo despues actualizar el interpolador.
    std::array<footballito_match_motion_1454q14c::Point, 22> targetPositions{};
    for (int team = 0; team < 2; ++team) {
        for (int slot = 0; slot < 11; ++slot) {
            auto& position = targetPositions[static_cast<std::size_t>(team * 11 + slot)];
            desiredPlayerPosition(team, slot, position.x, position.y);
            seq::supportPlayers(playSequence, team, slot, position, data.teams[team]);
        }
    }
    // Al iniciar cada mitad se parte de la formación antes de arrancar las carreras.
    if (!data.halftime && data.controls && motion.frame>=0 && secondHalf==motion.secondHalf)
        footballito_match_motion_1454q14c::coordinate(targetPositions,data.teams,data.animationFrame,
            secondHalf,playSequence,data.userIsHome ? 0 : 1,data.controls->orders);
    footballito_match_motion_1454q14c::advance(
        motion, targetPositions, data.animationFrame, data.minute,
        data.homeTeam, data.awayTeam, data.halftime, secondHalf,
        playSequence, data.eventType, data.eventElapsedFrames, data.teams);
    const auto playerPosition = [&](int team, int i, double& x, double& y) {
        const auto& position = motion.current[
            static_cast<std::size_t>(team * 11 + i)];
        x = position.x;
        y = position.y;
    };
    const int r = std::clamp(std::min(ph/22,pw/45), 7, px(12,dpi));
    picker.hitRadius = r + px(5,dpi);
    HFONT numbers = font(std::max(8, MulDiv(r, 96, dpi)),FW_BOLD,dpi);
    HGDIOBJ prevFont = SelectObject(dc, numbers ? static_cast<HGDIOBJ>(numbers) : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    for (int team = 0; team < 2; ++team) {
        const KitColors kit = matchKit(data, team == 1);
        HBRUSH shirt = CreateSolidBrush(kit.shirt);
        HPEN trim = CreatePen(PS_SOLID, std::max(1,px(1,dpi)),kit.trim);
        HGDIOBJ prevBrush = SelectObject(dc,shirt);
        HGDIOBJ prevPen = SelectObject(dc,trim);
        SetTextColor(dc,kit.number);
        for (int i=0;i<11;++i) {
            if (!data.teams[team].present(i)) continue;
            double x = 0.0, y = 0.0;
            playerPosition(team, i, x, y);
            const int pxp = pitch.left + static_cast<int>(pw*x);
            const int pyp = pitch.top + static_cast<int>(ph*y);
            if (!data.halftime)
                picker.markers[team*11+i] = {pxp,pyp,data.teams[team].roster[i]};
            const auto velocity = motion.velocity[team*11+i];
            const int shadow = px(2,dpi);
            HGDIOBJ previous = SelectObject(dc, GetStockObject(DC_BRUSH));
            SetDCBrushColor(dc, RGB(14,71,49));
            auto previousLine = SelectObject(dc, GetStockObject(NULL_PEN));
            Ellipse(dc,pxp-r+1,pyp-r+shadow,pxp+r+2,pyp+r+shadow+1);
            SelectObject(dc, previousLine);
            SelectObject(dc, previous);
            Ellipse(dc,pxp-r,pyp-r,pxp+r+1,pyp+r+1);
            const double vx = velocity.x*pw, vy = velocity.y*ph;
            if (std::hypot(vx,vy) > 2.2 && !data.halftime) {
                const double angle = std::atan2(vy,vx);
                const auto tip = [&](double a, int distance) -> POINT {
                    return {pxp + std::lround(std::cos(a)*distance), pyp + std::lround(std::sin(a)*distance)};
                };
                const POINT facing[] = {tip(angle-0.32,r),tip(angle,r+px(4,dpi)),tip(angle+0.32,r)};
                Polygon(dc,facing,3);
            }
            const int shirtNumber = data.teams[team].shirt(i);
            const std::wstring dorsal = std::to_wstring(shirtNumber);
            RECT nr{pxp-r,pyp-r-1,pxp+r+1,pyp+r+1};
            DrawTextW(dc,dorsal.c_str(),-1,&nr,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
        }
        SelectObject(dc,prevBrush);
        SelectObject(dc,prevPen);
        DeleteObject(shirt);
        DeleteObject(trim);
    }
    SelectObject(dc,prevFont);
    if (numbers) DeleteObject(numbers);

    const auto [ballX,ballY] = motion.ball;
    if (!data.halftime) {
    const int phaseEnd = captionEnd + (playSequence.active ? px(93,dpi) : 0);
    if (playSequence.active) {
        label(dc, {frame.left+s(8),frame.top+s(27),phaseEnd,frame.top+s(44)},
              seq::phaseLabel(data.eventType, playSequence.phase), noteFont, RGB(203,229,217), DT_CENTER);
    }
    const auto ring = [&](int team, int slot, COLORREF color, int extra) {
        const auto& p = motion.current[team*11+slot];
        const int cx = pitch.left + static_cast<int>(pw*p.x);
        const int cy = pitch.top + static_cast<int>(ph*p.y);
        const int radius = r + px(extra,dpi);
        HPEN pen = CreatePen(PS_SOLID,px(2,dpi),color);
        if (!pen) return;
        const auto previousPen = SelectObject(dc,pen);
        const auto previousBrush = SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
        Ellipse(dc,cx-radius,cy-radius,cx+radius+1,cy+radius+1);
        SelectObject(dc,previousBrush);
        SelectObject(dc,previousPen);
        DeleteObject(pen);
    };
    if (data.goal) {
        const int team = data.goal->away;
        const int slot = data.teams[team].slotFor(data.goal->shooterIndex);
        if (slot >= 0) {
            ring(team,slot,gold(),4);
            ring(team,slot,gold(),8);
        }
    }
    if (motion.carrier >= 0 && nameRight > phaseEnd + s(32)) {
        const int team = motion.carrier/11, slot = motion.carrier%11;
        const auto kit = matchKit(data, team==1);
        if (!motion.passing) ring(team,slot,RGB(255,242,162),4);
        std::wstring name = playerLabel(data,team,slot);
        if (motion.passing) name = L"Pase de " + name;
        const int x = phaseEnd+px(4,dpi);
        panel(dc, {x,frame.top+px(29,dpi),x+px(12,dpi),frame.top+px(41,dpi)},
              kit.shirt,kit.trim,px(4,dpi));
        label(dc, {x+px(18,dpi),frame.top+px(27,dpi),nameRight,frame.top+px(44,dpi)},
              name,noteFont,RGB(255,242,188),DT_LEFT);
    }
    const int bx = pitch.left + static_cast<int>(pw*ballX);
    const int ground = pitch.top + static_cast<int>(ph*ballY);
    const int by = ground - static_cast<int>(std::lround(motion.height*ph/68.0));
    const int ballRadius = px(5, dpi) + static_cast<int>(std::lround(motion.height*0.5));
    auto shadowPen = SelectObject(dc,GetStockObject(NULL_PEN));
    auto shadowBrush = SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc,RGB(10,57,39));
    Ellipse(dc,bx-ballRadius,ground-1,bx+ballRadius+1,ground+px(4,dpi));
    SelectObject(dc,shadowBrush);
    SelectObject(dc,shadowPen);
    HPEN markerPen = CreatePen(PS_SOLID,px(2,dpi),RGB(10,40,35));
    HBRUSH markerBrush = CreateSolidBrush(RGB(255,255,244));
    HGDIOBJ prev = SelectObject(dc,markerPen);
    HGDIOBJ prevBall = SelectObject(dc,markerBrush);
    Ellipse(dc,bx-ballRadius,by-ballRadius,bx+ballRadius+1,by+ballRadius+1);
    SelectObject(dc,prevBall);
    SelectObject(dc,prev);
    DeleteObject(markerPen);
    DeleteObject(markerBrush);
    const int selected = picker.selectedMarker();
    if (selected >= 0) {
        ring(selected/11,selected%11,RGB(102,235,255),motion.carrier==selected ? 8 : 4);
    }
    }
    // Texto de la accion REAL activa, en la propia cancha.
    const wchar_t* eventName = nullptr;
    switch (data.eventType) {
        case 1: eventName=L"REMATE"; break;
        case 2: eventName=L"OCASIÓN CLARA"; break;
        case 3: eventName=playSequence.outcome ? L"GOL" : L"ATAQUE"; break;
        case 4: eventName=playSequence.outcome ? L"REMATE DESVIADO" : L"ATAQUE"; break;
        case 5: eventName=playSequence.outcome ? L"ATAJADA" : L"ATAQUE"; break;
        case 6: eventName=L"FALTA"; break;
        case 7: eventName=L"CÓRNER"; break;
        case 8: eventName=L"FUERA DE JUEGO"; break;
        case 9: eventName=L"CONTRAATAQUE"; break;
        case 10: eventName=L"SUSTITUCIÓN"; break;
        case 11: eventName=L"EXPULSIÓN"; break;
        case 12: eventName=L"AMARILLA"; break;
        case 13: eventName=L"LESIÓN"; break;
        default: break;
    }
    if (data.goal && !data.halftime) {
        const auto& goal = *data.goal;
        const int half = std::min(pw/2 - px(8,dpi), px(193,dpi));
        const int mid = pitch.left + pw/2;
        const RECT banner{mid-half, pitch.bottom-px(36,dpi), mid+half, pitch.bottom-px(5,dpi)};
        panel(dc, banner, RGB(32, 35, 27), gold(), px(10,dpi));
        HFONT face = font(15,FW_BOLD,dpi);
        const std::wstring tag = L"¡GOL!  " + wide(matchClock(goal.minute,goal.addedMinute));
        const int tagWidth = px(goal.addedMinute ? 106 : 88,dpi);
        label(dc, {banner.left+px(5,dpi), banner.top, banner.left+tagWidth, banner.bottom},
              tag, face, gold(), DT_CENTER);
        const auto kit = matchKit(data, goal.away);
        const int dot = banner.left + tagWidth + px(5,dpi);
        panel(dc, {dot,banner.top+px(9,dpi),dot+px(13,dpi),banner.top+px(22,dpi)},
              kit.shirt,kit.trim,px(4,dpi));
        label(dc, {dot+px(20,dpi),banner.top,banner.right-px(8,dpi),banner.bottom},
              wide(goal.scorer.empty() ? (goal.away ? data.awayTeam : data.homeTeam) : goal.scorer),
              face, white());
        if (face) DeleteObject(face);
    } else if (eventName && !data.halftime) {
        label(dc,RECT{pitch.left+px(9,dpi),pitch.bottom-px(28,dpi),
                      pitch.right-px(9,dpi),pitch.bottom-px(7,dpi)},
              eventName,noteFont,RGB(245,246,225),DT_CENTER);
    }
    if (noteFont) DeleteObject(noteFont);
    RestoreDC(dc,saved);
}

inline int drawAdvice(HDC dc, const RECT& feed, const ViewData& data, int dpi, HFONT body, HFONT small) {
    const auto s=[&](int value){return px(value,dpi);};
    const auto& tip=data.advice;
    if (!data.controls || tip.outgoing<0) return feed.bottom-s(10);
    auto& c=*data.controls;
    c.suggestedOut=tip.outgoing;
    c.suggestedIn=tip.incoming;
    RECT card{feed.left+s(7),feed.bottom-s(142),feed.right-s(7),feed.bottom-s(7)};
    panel(dc,card,RGB(11,42,53),RGB(117,139,106),s(8));
    const int l=card.left+s(8), r=card.right-s(8), t=card.top;
    label(dc,{l,t+s(3),r,t+s(26)},L"Asistente técnico",body,gold());
    label(dc,{l,t+s(26),r-s(39),t+s(50)},wide(tip.name),body,white());
    if (tip.energy>=0) label(dc,{r-s(39),t+s(26),r,t+s(50)},std::to_wstring(tip.energy)+L"%",small,gold(),DT_RIGHT);
    label(dc,{l,t+s(49),r,t+s(71)},tip.booked ? L"Amarilla · Riesgo de expulsión" : L"Cansancio",small,RGB(255,180,131));
    if (tip.incoming>=0) {
        label(dc,{l,t+s(72),r-s(39),t+s(95)},L"↑ "+wide(tip.replacement),small,green());
        label(dc,{r-s(39),t+s(72),r,t+s(95)},std::to_wstring(tip.fresh)+L"%",small,green(),DT_RIGHT);
        c.suggestButton={l,t+s(100),r-s(68),t+s(128)};
        panel(dc,c.suggestButton,RGB(13,90,70),RGB(63,193,157),s(6));
        label(dc,c.suggestButton,L"Ver cambio",small,white(),DT_CENTER);
    } else label(dc,{l,t+s(72),r,t+s(95)},L"Sin relevo recomendado",small,muted());
    c.ignoreButton={tip.incoming>=0 ? r-s(63) : l,t+s(100),r,t+s(128)};
    panel(dc,c.ignoreButton,RGB(19,49,65),borderColor(),s(6));
    label(dc,c.ignoreButton,L"Ignorar",small,white(),DT_CENTER);
    return card.top-s(6);
}

inline void drawRound(HDC dc,const RECT& stats,const ViewData& data,int dpi,HFONT body,HFONT small) {
    if (!data.controls) return;
    auto& c=*data.controls;
    const auto s=[&](int value){return px(value,dpi);};
    const int l=stats.left+s(7), r=stats.right-s(7), y=stats.top+s(7);
    const auto button=[&](RECT box,const std::wstring& caption,bool active) {
        panel(dc,box,active ? RGB(13,78,70) : RGB(16,48,66),active ? RGB(69,192,158) : borderColor(),s(6));
        label(dc,box,caption,small,active ? white() : muted(),DT_CENTER);
    };
    const wchar_t* names[]={L"Datos",L"Partidos",L"Tabla"};
    for (int i=0;i<3;++i) {
        c.tabs[i]={l+(r-l)*i/3,y,l+(r-l)*(i+1)/3-s(2),y+s(28)};
        button(c.tabs[i],names[i],c.tab==i);
    }
    if (!c.tab) return;
    const bool scores=c.tab==1;
    const auto* day=c.round.get();
    const int minute=std::max(0,data.minute-(data.playbackHoldingResult ? 1 : 0));
    const auto heading=scores ? L"Otros partidos" : L"Tabla provisional";
    label(dc,{l+s(3),y+s(31),r,y+s(57)},heading,body,white());
    label(dc,{r-s(33),y+s(31),r,y+s(57)},std::to_wstring(minute)+L"′",small,green(),DT_RIGHT);
    if (!day || (scores ? day->games.empty() : day->before.empty())) {
        label(dc,{l+s(4),y+s(77),r-s(4),stats.bottom-s(5)},
              scores ? L"No hay otros partidos hoy." : L"Este partido no suma puntos de liga.",small,muted(),DT_CENTER,true);
        return;
    }
    const int start=y+s(scores ? 61 : 84), bottom=stats.bottom-s(42);
    const int perPage=std::max(1,(bottom-start)/s(scores ? 63 : 27));
    const int count=static_cast<int>(scores ? day->games.size() : day->before.size());
    c.pages=(count+perPage-1)/perPage;
    std::vector<match_day::Standing> table;
    const auto& myClub=data.userIsHome ? data.homeTeam : data.awayTeam;
    if (!scores) {
        match_day::Score own;
        const auto visible=scoreFromPhase(data.phase);
        const auto dash=visible.find(" - ");
        if (dash!=std::string::npos) {
            own.home=std::atoi(visible.c_str());
            own.away=std::atoi(visible.c_str()+dash+3);
        }
        if (data.actions) for (const auto& action : *data.actions) {
            if (action.minute>minute) continue;
            if (action.type==12) ++(action.away ? own.awayYellows : own.homeYellows);
            if (action.type==11) ++(action.away ? own.awayReds : own.homeReds);
        }
        table=day->tableAt(minute,own);
        if (c.page<0) for (int i=0;i<count;++i) if (table[i].club==myClub) c.page=i/perPage;
        label(dc,{l,start-s(23),r,start},L"  #   Club",small,muted());
        label(dc,{r-s(91),start-s(23),r-s(64),start},L"PJ",small,muted(),DT_CENTER);
        label(dc,{r-s(64),start-s(23),r-s(32),start},L"DG",small,muted(),DT_CENTER);
        label(dc,{r-s(32),start-s(23),r,start},L"Pts",small,muted(),DT_CENTER);
    }
    c.page=std::clamp(c.page,0,c.pages-1);
    for (int i=0;i<perPage && c.page*perPage+i<count;++i) {
        const int n=c.page*perPage+i, top=start+i*(bottom-start)/perPage;
        const int end=start+(i+1)*(bottom-start)/perPage-s(2);
        if (scores) {
            const auto& game=day->games[n];
            const int elapsed = game.minuteAt(day->kickoff,minute);
            const auto score=game.at(elapsed);
            const auto time = elapsed < 0 ? wide(footballito_calendar::hourLabel(game.kickoff)) :
                elapsed >= 90 ? L"Final" : std::to_wstring(elapsed)+L"′";
            const int third=(end-top)/3;
            panel(dc,{l,top,r,end},RGB(13,40,57),borderColor(),s(6));
            label(dc,{r-s(53),top,r-s(6),top+third},time,small,elapsed<0 ? gold() : green(),DT_RIGHT);
            label(dc,{l+s(6),top,r-s(54),top+third},wide(day->before.empty() ? "Amistoso" :
                  divisionDisplay(game.division)),small,muted());
            for (int k=0;k<2;++k) {
                int a=top+(k+1)*third;
                label(dc,{l+s(6),a,r-s(26),a+third},wide(k ? game.away : game.home),body,white());
                label(dc,{r-s(26),a,r-s(3),a+third},elapsed<0 ? L"–" : std::to_wstring(k ? score.away : score.home),body,green(),DT_CENTER);
            }
        } else {
            const auto& row=table[n];
            const bool mine=row.club==myClub;
            if (mine || i%2==0) fill(dc,{l,top,r,end},mine ? RGB(13,78,70):RGB(16,45,61));
            label(dc,{l,top,l+s(23),end},std::to_wstring(n+1),small,mine ? green() : muted(),DT_CENTER);
            auto shortName=wide(row.club);
            for (const std::wstring prefix : {L"Club Deportivo ",L"Club ",L"CSD ",L"CD "})
                if (shortName.find(prefix)==0) {shortName.erase(0,prefix.size());break;}
            if (shortName.find(L"Universidad ")==0) shortName.replace(0,12,L"U. ");
            if (shortName.find(L"Deportes ")==0) shortName.replace(0,9,L"Dep. ");
            label(dc,{l+s(24),top,r-s(91),end},shortName,small,white());
            label(dc,{r-s(91),top,r-s(64),end},std::to_wstring(row.played),small,muted(),DT_CENTER);
            label(dc,{r-s(64),top,r-s(32),end},std::to_wstring(row.difference),small,muted(),DT_CENTER);
            label(dc,{r-s(32),top,r,end},std::to_wstring(row.points),body,green(),DT_CENTER);
        }
    }
    c.prev={l,bottom+s(5),l+s(55),stats.bottom-s(7)};
    c.next={r-s(55),bottom+s(5),r,stats.bottom-s(7)};
    button(c.prev,L"‹",c.page>0);
    button(c.next,L"›",c.page+1<c.pages);
    label(dc,{c.prev.right,bottom+s(4),c.next.left,stats.bottom-s(6)},
          std::to_wstring(c.page+1)+L" / "+std::to_wstring(c.pages),small,white(),DT_CENTER);
}

// Devolver la zona animada al temporizador evita duplicar la geometría del campo.
inline RECT draw(HDC dc, const RECT& area, const ViewData& data, int dpi,
                 footballito_match_motion_1454q14c::MotionState& motion,
                 gui_win32::PitchPicker& picker) {
    const int save = SaveDC(dc);
    if (!save) return {};
    IntersectClipRect(dc, area.left, area.top, area.right, area.bottom);
    const auto s = [&](int value) { return px(value, dpi); };
    const int gap = s(10);
    const int headerHeight = std::min(s(88), h(area) / 4);
    RECT top{area.left, area.top, area.right, area.top + headerHeight};
    const int bodyTop = top.bottom + gap;
    const int side = w(area) * 23 / 100;
    RECT feed{area.left, bodyTop, area.left + side, area.bottom};
    RECT stats{area.right - side, bodyTop, area.right, area.bottom};
    RECT pitch{feed.right + gap, bodyTop, stats.left - gap, area.bottom};
    if (RectVisible(dc, &pitch)) drawLivePitch(dc, pitch, data, dpi, motion, picker);
    if (!RectVisible(dc, &top) && !RectVisible(dc, &feed) && !RectVisible(dc, &stats)) {
        RestoreDC(dc, save);
        return pitch;
    }

    HFONT heading = font(15, FW_SEMIBOLD, dpi);
    HFONT body = font(14, FW_NORMAL, dpi);
    HFONT small = font(12, FW_SEMIBOLD, dpi);
    HFONT scoreFace = font(34, FW_BOLD, dpi);
    HFONT clubFace = font(21, FW_BOLD, dpi);
    const COLORREF homeAccent = RGB(96, 229, 182), awayAccent = RGB(129, 195, 255);
    const int center = (top.left + top.right) / 2;
    const int middle = (top.top + top.bottom) / 2;
    panel(dc, top, RGB(12, 37, 53), borderColor(), s(14));
    const std::wstring contextText = data.matchContext.empty() ? std::wstring(L"PARTIDO OFICIAL") : wide(data.matchContext);
    const int contextWidth = std::min(s(270), std::max(s(170), w(top) / 4));
    panel(dc, {top.left+s(14), top.top+s(6), top.left+s(14)+contextWidth, top.top+s(28)},
          RGB(18, 65, 74), homeAccent, s(9));
    label(dc, {top.left+s(20), top.top+s(6), top.left+s(14)+contextWidth-s(6), top.top+s(28)},
          contextText, small, white(), DT_CENTER);
    if (data.controls && !data.controls->weather.empty()) {
        const int weatherWidth = std::min(s(230), std::max(s(150), w(top) / 5));
        const RECT weather{top.right-s(14)-weatherWidth, top.top+s(6), top.right-s(14), top.top+s(28)};
        panel(dc, weather, RGB(24, 56, 79), awayAccent, s(9));
        label(dc, {weather.left+s(6), weather.top, weather.right-s(6), weather.bottom},
              L"CLIMA  |  " + wide(data.controls->weather), small, white(), DT_CENTER);
    }
    const auto club = [&](bool away) {
        const int edge = center + (away ? s(117) : -s(117));
        const auto& name = away ? data.awayTeam : data.homeTeam;
        const auto kit = matchKit(data, away);
        const int radius = std::min(s(28), headerHeight / 3);
        const int x = edge + (away ? radius : -radius);
        const RECT crest{x-radius, middle-radius, x+radius, middle+radius};
        if (!gui_win32::drawDashboardClubCrest(dc, crest, name)) {
            panel(dc, crest, kit.shirt, kit.trim, radius);
            label(dc, crest, away ? L"V" : L"L", clubFace, kit.number, DT_CENTER);
        }
        const int left = away ? crest.right+s(12) : top.left+s(14);
        const int right = away ? top.right-s(14) : crest.left-s(12);
        const auto align = away ? DT_LEFT : DT_RIGHT;
        const int mark = away ? left : right-s(12);
        panel(dc, {mark, middle-s(22), mark+s(12), middle-s(10)}, kit.shirt, kit.trim, s(4));
        label(dc, {left+(away?s(18):0), middle-s(28), right-(away?0:s(18)), middle-s(5)},
              (away ? L"VISITA · " : L"LOCAL · ") + wide(data.teams[away].scheme.name),
              small, away ? awayAccent : homeAccent, align);
        label(dc, {left, middle-s(6), right, middle+s(28)},
              name.empty() ? (away ? L"Visitante" : L"Local") : wide(name), clubFace, white(), align);
    };
    club(false);
    club(true);
    // Solo emplear la fase ya presentada. Puede haber un gol aún en reproducción.
    const auto score = scoreFromPhase(data.phase);
    label(dc, {center-s(110), top.top+s(1), center+s(110), middle+s(8)}, wide(score),
          scoreFace, white(), DT_CENTER);
    const auto clock = clockLabel(data);
    const auto status = data.controls && data.controls->replaying ? L"Repetición" :
        data.halftime ? L"Descanso" : data.paused ? L"Pausa" :
        data.controls && data.controls->finalWhistle(data.minute) ? L"Final" : L"En vivo";
    const auto clockLine = data.playbackHoldingResult ? clock : clock + L"   ·   " + status;
    label(dc, {center-s(115), middle+s(6), center+s(115), top.bottom-s(5)},
          clockLine, heading, data.paused || data.halftime ? gold() : homeAccent, DT_CENTER);
    RECT progress{top.left+s(10), top.bottom-s(4), top.right-s(10), top.bottom-s(1)};
    fill(dc, progress, RGB(35, 65, 82));
    progress.right = progress.left + w(progress) * std::clamp(data.minute, 0, 90) / 90;
    fill(dc, progress, homeAccent);

    panel(dc, feed, panelColor(), borderColor(), s(12));
    panel(dc, stats, panelColor(), borderColor(), s(12));
    label(dc, {feed.left+s(12), feed.top+s(4), feed.right-s(8), feed.top+s(36)},
          L"Últimas jugadas", heading, white());
    const int timelineTop = feed.top + px(37,dpi);
    if (data.changeRect) *data.changeRect = {};
    if (data.controls) data.controls->clearButtons();
    const int selected = picker.selectedMarker();
    const int timelineBottom = selected < 0 ? drawAdvice(dc,feed,data,dpi,body,small) :
                               drawPlayerCard(dc,feed,data,dpi,selected);
    if (data.events.empty()) {
        label(dc, RECT{feed.left+px(12,dpi),timelineTop,feed.right-px(12,dpi),timelineTop+px(44,dpi)},
              L"Esperando eventos del partido...", small, muted());
    }
    int nextY = timelineTop;
    const int maxLines = 5;
    int displayed = 0;
    // Cada evento usa filas de altura variable; los textos se envuelven.
    for (int i = static_cast<int>(data.events.size()) - 1;
         i >= 0 && displayed < 7; --i) {
        const std::string& event = data.events[static_cast<size_t>(i)];
        std::wstring content = wide(event);
        std::wstring minuteLabel;
        const size_t apostrophe = content.find(L'\'');
        if (apostrophe != std::wstring::npos && apostrophe <= 5 && apostrophe > 0) {
            bool digits = true;
            for (size_t d = 0; d < apostrophe; ++d) {
                if ((content[d] < L'0' || content[d] > L'9') && content[d] != L'+') digits = false;
            }
            if (digits) {
                minuteLabel = content.substr(0, apostrophe + 1);
                content.erase(0, apostrophe + 1);
                while (!content.empty() && content[0] == L' ') content.erase(0, 1);
            }
        }
        RECT card{feed.left + px(7,dpi), nextY, feed.right - px(7,dpi), nextY};
        RECT message{card.left + px(minuteLabel.empty() ? 17 : 56,dpi), nextY + px(6,dpi),
                     card.right - px(7,dpi), nextY + px(7,dpi)};
        if (w(message) < px(70,dpi)) break;
        HGDIOBJ previousFont = SelectObject(dc, body);
        RECT measured = message;
        DrawTextW(dc, content.c_str(), -1, &measured,
                  DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(dc, previousFont);
        const int lineHeight = px(16,dpi);
        const int natural = std::max(lineHeight, static_cast<int>(measured.bottom - measured.top));
        const int bounded = std::min(natural, maxLines * lineHeight);
        const int cardHeight = std::max(px(38,dpi), bounded + px(14,dpi));
        if (nextY + cardHeight > timelineBottom) break;
        card.bottom = nextY + cardHeight;
        if (displayed == 0)
            panel(dc, card, RGB(15,57,82), RGB(34,98,140), px(8,dpi));
        else
            panel(dc, card, RGB(10,32,47), RGB(28,67,88), px(7,dpi));
        fill(dc, RECT{card.left + px(5,dpi),card.top + px(5,dpi),
                      card.left + px(9,dpi),card.bottom - px(5,dpi)},
             displayed == 0 ? blue() : RGB(54,116,146));
        if (!minuteLabel.empty()) {
            label(dc, RECT{card.left + px(13,dpi), card.top + px(4,dpi),
                           card.left + px(54,dpi), card.top + px(25,dpi)},
                  minuteLabel, small, displayed == 0 ? gold() : muted());
        }
        message.bottom = card.bottom - px(5,dpi);
        label(dc, message, content, body,
              displayed == 0 ? white() : RGB(207,229,237), DT_LEFT, true);
        ++displayed;
        nextY += cardHeight + px(4,dpi);
    }

    drawRound(dc,stats,data,dpi,body,small);
    struct RowSpec { const wchar_t* label; const char* token; };
    const RowSpec rows[] = {
        {L"Posesión", "Posesion"}, {L"Tiros", "Tiros"}, {L"Al arco", "Al arco"},
        {L"xG", "xG"}, {L"Córners", "Corners"}, {L"Amarillas", "Amarillas"}
    };
    const int statsTop = stats.top + s(37);
    const int height = stats.bottom - statsTop - s(5);
    for (int i = 0; i < 6 && (!data.controls || data.controls->tab==0); ++i) {
        const int y = statsTop + i * height / 6;
        const int bottom = statsTop + (i + 1) * height / 6;
        const int left = stats.left + s(12), right = stats.right - s(12);
        const int cy = (y + bottom) / 2;
        const int track = std::min(cy + s(11), bottom - s(4));
        std::string value = statSegment(data.detail, rows[i].token);
        if (i == 2 && data.shotsOnTargetAvailable && !data.playbackHoldingResult)
            value = std::to_string(data.homeShotsOnTarget) + "-" + std::to_string(data.awayShotsOnTarget);
        double a = 0, b = 0;
        const auto dash = value.find('-');
        const bool valid = dash != std::string::npos && statValues(value, a, b);
        const auto area = RECT{left, cy-s(16), right, track};
        label(dc, area, rows[i].label, body, white(), DT_CENTER);
        label(dc, area, valid ? wide(trim(value.substr(0, dash))) : L"—", heading, homeAccent);
        label(dc, area, valid ? wide(trim(value.substr(dash+1))) : L"—", heading, awayAccent, DT_RIGHT);
        fill(dc, {left, track, right, track+s(4)}, RGB(40, 68, 83));
        if (valid && a + b > 0) {
            const int split = left + static_cast<int>(std::lround((right-left) * a / (a+b)));
            fill(dc, {left, track, split, track+s(4)}, homeAccent);
            fill(dc, {split, track, right, track+s(4)}, awayAccent);
        }
        // Ficha de estadísticas: etiqueta arriba, cifras separadas y barra
        // abajo. El dibujo anterior reutilizaba el mismo rectángulo para las
        // tres etiquetas y terminaba ocultando los valores.
        const int middle = (left + right) / 2;
        fill(dc, {left, cy-s(17), right, track}, panelColor());
        label(dc, {left, y+s(4), right, cy}, rows[i].label, small, muted(), DT_CENTER);
        label(dc, {left+s(2), cy-s(1), middle-s(6), track-s(2)},
              valid ? wide(trim(value.substr(0, dash))) : L"-", heading, homeAccent, DT_LEFT);
        label(dc, {middle+s(6), cy-s(1), right-s(2), track-s(2)},
              valid ? wide(trim(value.substr(dash+1))) : L"-", heading, awayAccent, DT_RIGHT);
        fill(dc, {left, track, right, track+s(4)}, RGB(40, 68, 83));
        if (valid && a + b > 0) {
            const int split = left + static_cast<int>(std::lround((right-left) * a / (a+b)));
            fill(dc, {left, track, split, track+s(4)}, homeAccent);
            fill(dc, {split, track, right, track+s(4)}, awayAccent);
        }
    }
    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    DeleteObject(heading); DeleteObject(body); DeleteObject(small);
    DeleteObject(scoreFace); DeleteObject(clubFace);
    RestoreDC(dc, save);
    return pitch;
}
}  // namespace footballito_match_modern_1454q5
