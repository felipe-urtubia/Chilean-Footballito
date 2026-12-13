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

namespace footballito_match_modern_1454q5 {
struct ViewData {
    std::string homeTeam;
    std::string awayTeam;
    std::string phase;
    std::string detail;
    std::vector<std::string> events;
    std::string tactics;
    std::string instruction;
    int minute = 0;
    bool paused = false;
    bool playbackHoldingResult = false; // FOOTBALLITO_PRESENTATION_1454Q14E
    int simulationClockMinute = -1; // FOOTBALLITO_CLOCK_1454Q14E2
    int animationFrame = 0;
    bool halftime = false;
    int halftimeStartFrame = -1;
    // FOOTBALLITO_EVENT2D_1454Q10B - acciones recibidas del motor.
    int eventType = 0;
    int eventZone = 0;
    bool eventAway = false;
    int eventElapsedFrames = 0;
    std::vector<int> homeShirtNumbers;
    std::vector<int> awayShirtNumbers;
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
        align | (multiline ? (DT_WORDBREAK | DT_TOP) :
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
    return "- : -";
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

inline void statRow(HDC dc, RECT r, const wchar_t* name,
                    const std::string& value, HFONT normal, HFONT small,
                    int dpi) {
    label(dc, RECT{r.left + px(10,dpi), r.top, r.right - px(10,dpi), r.top + px(18,dpi)},
          name, small, muted());
    if (value.empty()) {
        label(dc, RECT{r.left + px(10,dpi), r.top + px(15,dpi), r.right - px(10,dpi), r.bottom},
              L"Sin datos disponibles", small, muted());
        return;
    }
    label(dc, RECT{r.left + px(10,dpi), r.top + px(15,dpi), r.right - px(10,dpi), r.top + px(34,dpi)},
          wide(value), normal, white(), DT_CENTER);
    double left = 0, right = 0;
    if (statValues(value, left, right) && left + right > 0.0) {
        const int start = r.left + px(10, dpi);
        const int length = std::max(1, w(r) - px(20, dpi));
        const int y = std::min(r.bottom - px(3,dpi), r.top + px(35,dpi));
        const int greenLen = std::max(0, std::min(length,
            static_cast<int>(std::lround(length * left / (left + right)))));
        fill(dc, RECT{start, y, start + greenLen, y + px(4,dpi)}, green());
        fill(dc, RECT{start + greenLen, y, start + length, y + px(4,dpi)}, blue());
    }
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
// Vista 2D interpolada: movimientos plausibles entre los eventos reales.
// El motor entrega eventos/minutos, no posiciones GPS de los 22 futbolistas.
// Por tanto, esta representacion visual NO altera ni inventa resultados.
inline void drawLivePitch(HDC dc, const RECT& frame, const ViewData& data, int dpi) {
    const int saved = SaveDC(dc);
    if (!saved) return;
    IntersectClipRect(dc, frame.left, frame.top, frame.right, frame.bottom);
    fill(dc, frame, RGB(11, 52, 40));
    HFONT noteFont = font(10, FW_NORMAL, dpi);
    label(dc, RECT{frame.left + px(8,dpi), frame.top + px(1,dpi),
                   frame.right - px(8,dpi), frame.top + px(21,dpi)},
          L"\u25CF  EN VIVO - MOVIMIENTO ESTIMADO", noteFont,
          RGB(211,244,226));
    const RECT pitch{frame.left + px(7,dpi),frame.top + px(28,dpi),
                     frame.right - px(7,dpi),frame.bottom - px(7,dpi)};
    const int pw = w(pitch), ph = h(pitch);
    if (pw < 125 || ph < 80) {
        if (noteFont) DeleteObject(noteFont);
        RestoreDC(dc,saved);
        return;
    }
    fill(dc, pitch, RGB(27, 107, 61));
    for (int j = 0; j < 8; ++j) {
        if (j % 2 == 0) {
            fill(dc, RECT{pitch.left + pw*j/8,pitch.top,
                          pitch.left + pw*(j+1)/8,pitch.bottom},RGB(32,125,72));
        }
    }
    HPEN line = CreatePen(PS_SOLID, std::max(1,px(1,dpi)),RGB(225,243,228));
    HGDIOBJ oldPen = SelectObject(dc, line);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    Rectangle(dc,pitch.left+1,pitch.top+1,pitch.right-1,pitch.bottom-1);
    MoveToEx(dc,pitch.left+pw/2,pitch.top,nullptr);
    LineTo(dc,pitch.left+pw/2,pitch.bottom);
    const int cr = std::max(9,ph/7);
    Ellipse(dc,pitch.left+pw/2-cr,pitch.top+ph/2-cr,
            pitch.left+pw/2+cr,pitch.top+ph/2+cr);
    Rectangle(dc,pitch.left,pitch.top+ph/4,pitch.left+pw/7,pitch.bottom-ph/4);
    Rectangle(dc,pitch.right-pw/7,pitch.top+ph/4,pitch.right,pitch.bottom-ph/4);
    Rectangle(dc,pitch.left,pitch.top+ph*38/100,pitch.left+pw/23,pitch.bottom-ph*38/100);
    Rectangle(dc,pitch.right-pw/23,pitch.top+ph*38/100,pitch.right,pitch.bottom-ph*38/100);
    SelectObject(dc,oldPen);
    SelectObject(dc,oldBrush);
    DeleteObject(line);

    // El ultimo evento real determina que equipo presiona y en que zona.
    // FOOTBALLITO_SMOOTHPLAY_1454Q8
    // Movimiento continuo: no hay cambios bruscos de foco cuando llega un evento.
    const double time = static_cast<double>(data.animationFrame) * 0.11;
    const double focus = data.eventType > 0
        ? (data.eventAway ? 1.0 - (data.eventZone >= 7 ? 0.78 :
             (data.eventZone >= 4 ? 0.51 : 0.24)) :
             (data.eventZone >= 7 ? 0.78 :
             (data.eventZone >= 4 ? 0.51 : 0.24)))
        : 0.50 + 0.08 * std::sin(time * 0.23);
    // FOOTBALLITO_HALFTIME_1454Q9
    const double exitProgress = data.halftime
        ? std::max(0.0,std::min(1.0,
            static_cast<double>(data.animationFrame - data.halftimeStartFrame) / 16.0))
        : 0.0;
    if (data.halftime && exitProgress >= 1.0) {
        HFONT roomFont = font(20,FW_BOLD,dpi);
        label(dc, RECT{pitch.left+px(14,dpi), pitch.top+ph/2-px(42,dpi),
                       pitch.right-px(14,dpi), pitch.top+ph/2+px(8,dpi)},
              L"DESCANSO - EQUIPOS EN VESTUARIOS", roomFont,
              RGB(245,252,247), DT_CENTER);
        HFONT promptFont = font(11,FW_NORMAL,dpi);
        label(dc, RECT{pitch.left+px(14,dpi), pitch.top+ph/2+px(12,dpi),
                       pitch.right-px(14,dpi), pitch.top+ph/2+px(52,dpi)},
              L"Ajusta la tactica y realiza cambios antes de continuar", promptFont,
              RGB(203,235,216), DT_CENTER);
        if(roomFont) DeleteObject(roomFont);
        if(promptFont) DeleteObject(promptFont);
        if(noteFont) DeleteObject(noteFont);
        RestoreDC(dc,saved);
        return;
    }
    const double formation[11][2] = {
        {0.07,0.50},{0.23,0.14},{0.23,0.38},{0.23,0.62},{0.23,0.86},
        {0.43,0.19},{0.44,0.40},{0.44,0.61},{0.43,0.82},
        {0.61,0.35},{0.61,0.65}
    };
    // Seguir minuto del panel (actualizado por minuto), no el del motor
    // (que en esta version solo se publica a intervalos).
    bool secondHalf = data.minute > 45;
    const std::string prefix = "EN VIVO | ";
    const std::size_t clockPos = data.phase.find(prefix);
    if (clockPos != std::string::npos) {
        const int phaseMinute = std::atoi(data.phase.c_str() + clockPos + prefix.size());
        if (phaseMinute > 45 && !data.playbackHoldingResult) secondHalf = true; // FOOTBALLITO_CLOCK_1454Q14E2
    }
    // Calcular el mismo movimiento para jugadores y balon.
    const auto desiredPlayerPosition = [&](int team, int i, double& x, double& y) {
        const double baseX = team == 0 ? formation[i][0] : 1.0-formation[i][0];
        const double baseY = formation[i][1];
        const double run = std::sin(time*0.95 + i*1.73 + team*2.8);
        const double sway = std::cos(time*1.12 + i*1.18 + team);
        const double shift = (focus - 0.5) * (i == 0 ? 0.015 : 0.13);
        x = std::max(0.035,std::min(0.965,baseX + shift + (i == 0 ? 0.002 : 0.019)*run));
        y = std::max(0.035,std::min(0.965,baseY + (i == 0 ? 0.004 : 0.025)*sway));
        // FOOTBALLITO_SWAP_ENDS_1454Q9 (Regla 8 de IFAB)
        if (secondHalf) x = 1.0 - x;
        if (data.halftime) {
            x += (0.50 - x) * exitProgress;
            y += (1.08 - y) * exitProgress;
        }
        // FOOTBALLITO_MOTION_1454Q14B: reaccion por zona, suave y no persistente.
        if (!data.halftime) {
            footballito_match_motion_1454q14b::reactToVisibleEvent(
                team, i, data.eventType, data.eventZone, data.eventAway,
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
            // FOOTBALLITO_SEQUENCE_1454Q14D - apoyo visual a los tramos.
            if (!data.halftime) {
                footballito_match_sequence_1454q14d::supportPlayers(
                    team, slot, data.eventType, data.eventZone,
                    data.eventAway, secondHalf, data.eventElapsedFrames,
                    position.x, position.y);
            }
        }
    }
    static footballito_match_motion_1454q14c::MotionState persistentPlayerMotion;
    footballito_match_motion_1454q14c::advance(
        persistentPlayerMotion, targetPositions, data.animationFrame, data.minute,
        data.homeTeam, data.awayTeam, data.halftime, secondHalf);
    const auto playerPosition = [&](int team, int i, double& x, double& y) {
        const auto& position = persistentPlayerMotion.current[
            static_cast<std::size_t>(team * 11 + i)];
        x = position.x;
        y = position.y;
    };
    const int r = std::max(4,std::min(9,ph/23));
    KitColors homeKit = kitOf(data.homeTeam, false);
    KitColors awayKit = kitOf(data.awayTeam, true);
    // Si ambos uniformes se confunden, priorizar un color distinguible.
    if (kitDistance(homeKit.shirt, awayKit.shirt) < 13000) {
        awayKit = kitOf(data.awayTeam, false);
        if (kitDistance(homeKit.shirt, awayKit.shirt) < 13000)
            awayKit = KitColors{RGB(18,29,43),RGB(242,248,248),RGB(242,248,248)};
    }
    HFONT numbers = font(std::max(8,std::min(12,ph/22)),FW_BOLD,dpi);
    HGDIOBJ prevFont = SelectObject(dc, numbers ? static_cast<HGDIOBJ>(numbers) : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    for (int team = 0; team < 2; ++team) {
        const KitColors kit = team == 0 ? homeKit : awayKit;
        HBRUSH shirt = CreateSolidBrush(kit.shirt);
        HPEN trim = CreatePen(PS_SOLID, std::max(1,px(1,dpi)),kit.trim);
        HGDIOBJ prevBrush = SelectObject(dc,shirt);
        HGDIOBJ prevPen = SelectObject(dc,trim);
        SetTextColor(dc,kit.number);
        const std::vector<int>& actual = team == 0 ? data.homeShirtNumbers : data.awayShirtNumbers;
        for (int i=0;i<11;++i) {
            double x = 0.0, y = 0.0;
            playerPosition(team, i, x, y);
            const int pxp = pitch.left + static_cast<int>(pw*x);
            const int pyp = pitch.top + static_cast<int>(ph*y);
            Ellipse(dc,pxp-r,pyp-r,pxp+r+1,pyp+r+1);
            const int shirtNumber = i < static_cast<int>(actual.size()) && actual[static_cast<size_t>(i)] > 0
                ? actual[static_cast<size_t>(i)] : i+1;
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

    // El balon se desplaza de forma continua en la zona del ultimo evento.
    // Secuencia cerrada de pases. En cada cambio de tramo, el balon arranca
    // exactamente donde termino el anterior: no hay saltos ni teletransportes.
    // FOOTBALLITO_SEQUENCE_1454Q14D
    // Inicio, pase, desarrollo y desenlace; el resultado sigue siendo el REAL.
    const auto playSequence = footballito_match_sequence_1454q14d::build(
        data.eventType, data.eventZone, data.eventAway,
        secondHalf, data.eventElapsedFrames);
    double ballX = 0.50;
    double ballY = 0.50;
    if (playSequence.active) {
        ballX = playSequence.ball.x;
        ballY = playSequence.ball.y;
    } else if (data.eventType > 0 && data.eventZone >= 1 && data.eventZone <= 9) {
        // Mantener el balon en la zona del evento para faltas, cambios, etc.
        const double zX = data.eventZone >= 7 ? 0.78 :
            (data.eventZone >= 4 ? 0.51 : 0.24);
        ballX = (data.eventAway == secondHalf) ? zX : 1.0-zX;
        ballY = (data.eventZone == 1 || data.eventZone == 4 ||
                 data.eventZone == 7) ? 0.23 :
                ((data.eventZone == 3 || data.eventZone == 6 ||
                  data.eventZone == 9) ? 0.77 : 0.50);
    } else {
        // Sin evento, conservar el movimiento neutro previo.
        double pxNeutral = 0.0, pyNeutral = 0.0;
        playerPosition(0, 5, pxNeutral, pyNeutral);
        ballX = pxNeutral + std::sin(time*0.42)*0.006;
        ballY = pyNeutral + std::cos(time*0.42)*0.006;
    }
    if (!data.halftime) {
    // FOOTBALLITO_SEQUENCE_1454Q14D - fase legible de la jugada.
    if (playSequence.active) {
        const wchar_t* phaseText = footballito_match_sequence_1454q14d::phaseLabel(
            data.eventType, playSequence.phase);
        label(dc, RECT{frame.left + pw / 2 - px(45,dpi), frame.top + px(1,dpi),
                       frame.left + pw / 2 + px(55,dpi), frame.top + px(21,dpi)},
              phaseText, noteFont, RGB(220,245,232), DT_CENTER);
    }
    // FOOTBALLITO_POSSESSION_1454Q14E: pista visual, NO posesion certificada.
    // La incidencia real solo informa equipo y zona, no al pasador/receptor.
    if (playSequence.active && !data.halftime) {
        int nearestTeam = -1;
        int nearestSlot = -1;
        double nearestDistance = 1.0;
        double nearestX = 0.0;
        double nearestY = 0.0;
        for (int team = 0; team < 2; ++team) {
            for (int slot = 0; slot < 11; ++slot) {
                double xp = 0.0, yp = 0.0;
                playerPosition(team, slot, xp, yp);
                const double dx = xp - ballX;
                const double dy = (yp - ballY) * 0.8;
                const double distance = dx*dx + dy*dy;
                if (distance < nearestDistance) {
                    nearestDistance = distance;
                    nearestTeam = team;
                    nearestSlot = slot;
                    nearestX = xp;
                    nearestY = yp;
                }
            }
        }
        // Solo cuando el balon esta cerca; en pases aereos no asignar poseedor.
        if (nearestTeam >= 0 && nearestDistance < 0.0100) {
            const int cx = pitch.left + static_cast<int>(pw*nearestX);
            const int cy = pitch.top + static_cast<int>(ph*nearestY);
            HPEN haloPen = CreatePen(PS_SOLID, 2, RGB(255, 226, 117));
            if (haloPen) {
                HGDIOBJ oldPen = SelectObject(dc, haloPen);
                HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
                Ellipse(dc, cx-r-5,cy-r-5,cx+r+6,cy+r+6);
                SelectObject(dc, oldBrush);
                SelectObject(dc, oldPen);
                DeleteObject(haloPen);
            }
            const auto& shirts = nearestTeam==0
                ? data.homeShirtNumbers : data.awayShirtNumbers;
            const int number = nearestSlot < static_cast<int>(shirts.size()) &&
                shirts[static_cast<std::size_t>(nearestSlot)] > 0
                ? shirts[static_cast<std::size_t>(nearestSlot)] : nearestSlot+1;
            const std::wstring hint = L"BALON CERCA DE #" + std::to_wstring(number);
            label(dc, RECT{frame.left + pw / 2 + px(56,dpi), frame.top + px(1,dpi),
                           frame.right - px(8,dpi), frame.top + px(21,dpi)},
                  hint, noteFont, RGB(255,242,188), DT_RIGHT);
        }
    }
    const int bx = pitch.left + static_cast<int>(pw*ballX);
    const int by = pitch.top + static_cast<int>(ph*ballY);
    HPEN markerPen = CreatePen(PS_SOLID,1,RGB(253,229,143));
    HBRUSH markerBrush = CreateSolidBrush(RGB(255,255,244));
    HGDIOBJ prev = SelectObject(dc,markerPen);
    HGDIOBJ prevBall = SelectObject(dc,markerBrush);
    Ellipse(dc,bx-4,by-4,bx+5,by+5);
    SelectObject(dc,prevBall);
    SelectObject(dc,prev);
    DeleteObject(markerPen);
    DeleteObject(markerBrush);
    }
    // Texto de la accion REAL activa, en la propia cancha.
    const wchar_t* eventName = nullptr;
    switch (data.eventType) {
        case 1: eventName=L"REMATE"; break;
        case 2: eventName=L"OCASION CLARA"; break;
        case 3: eventName=data.eventElapsedFrames < 36 ? L"ATAQUE" : L"GOL"; break;
        case 4: eventName=L"REMATE DESVIADO"; break;
        case 5: eventName=L"ATAJADA"; break;
        case 6: eventName=L"FALTA"; break;
        case 7: eventName=L"CORNER"; break;
        case 8: eventName=L"FUERA DE JUEGO"; break;
        case 9: eventName=L"CONTRAATAQUE"; break;
        case 10: eventName=L"SUSTITUCION"; break;
        case 11: eventName=L"EXPULSION"; break;
        case 12: eventName=L"AMARILLA"; break;
        case 13: eventName=L"LESION"; break;
        default: break;
    }
    if (eventName && !data.halftime) {
        label(dc,RECT{pitch.left+px(9,dpi),pitch.bottom-px(28,dpi),
                      pitch.right-px(9,dpi),pitch.bottom-px(7,dpi)},
              eventName,noteFont,RGB(245,246,225),DT_CENTER);
    }
    if (noteFont) DeleteObject(noteFont);
    RestoreDC(dc,saved);
}

// Pintado en la zona INFORMATIVA del overlay existente: los controles tacticos
// y rectangulos de hit-testing quedan intactos debajo de esta region.
inline void draw(HDC dc, const RECT& area, const ViewData& data, int dpi) {
    if (!dc || w(area) < px(980,dpi) || h(area) < px(315,dpi)) return;
    const int save = SaveDC(dc);
    if (!save) return;
    IntersectClipRect(dc, area.left, area.top, area.right, area.bottom);
    SetBkMode(dc, TRANSPARENT);
    const int gap = px(10,dpi);
    const int inset = px(6,dpi);
    fill(dc, area, background());

    HFONT heading = font(12, FW_BOLD, dpi);
    HFONT body = font(12, FW_NORMAL, dpi);
    HFONT small = font(10, FW_NORMAL, dpi);
    HFONT scoreFace = font(33, FW_BOLD, dpi);
    HFONT clubFace = font(19, FW_BOLD, dpi);
    if (!heading || !body || !small || !scoreFace || !clubFace) {
        if (heading) DeleteObject(heading);
        if (body) DeleteObject(body);
        if (small) DeleteObject(small);
        if (scoreFace) DeleteObject(scoreFace);
        if (clubFace) DeleteObject(clubFace);
        RestoreDC(dc, save);
        return;
    }

    const int headerHeight = std::min(px(105,dpi), std::max(px(80,dpi), h(area)/4));
    RECT top{area.left + inset, area.top + inset,
             area.right - inset, area.top + headerHeight};
    panel(dc, top, RGB(11, 37, 56), borderColor(), px(14,dpi));
    const int center = (top.left + top.right) / 2;
    label(dc, RECT{top.left + px(15,dpi), top.top + px(6,dpi), center - px(98,dpi), top.top + px(25,dpi)},
          L"FOOTBALLITO  /  MATCH CENTER", small, gold());
    // FOOTBALLITO_PRESENTATION_1454Q14E: usar solo marcador presentado.
    const std::string score = data.playbackHoldingResult && data.phase.empty()
        ? std::string("- : -") : scoreFromPhase(data.phase);
    label(dc, RECT{center - px(98,dpi), top.top + px(9,dpi), center + px(98,dpi), top.bottom - px(24,dpi)},
          wide(score), scoreFace, white(), DT_CENTER);
    label(dc, RECT{top.left + px(15,dpi), top.top + px(32,dpi), center - px(112,dpi), top.bottom - px(16,dpi)},
          wide(data.homeTeam.empty() ? "LOCAL" : data.homeTeam), clubFace, white(), DT_RIGHT);
    label(dc, RECT{center + px(112,dpi), top.top + px(32,dpi), top.right - px(15,dpi), top.bottom - px(16,dpi)},
          wide(data.awayTeam.empty() ? "VISITANTE" : data.awayTeam), clubFace, white());
    std::wstring clockText = std::to_wstring(std::max(0,data.minute));
    // Preferir el reloj del evento para mostrar 45+N y 90+N.
    // FOOTBALLITO_CLOCK_1454Q14E2: nunca derivar el minuto del clip de phase.
    const std::size_t clockStart = data.playbackHoldingResult
        ? std::string::npos : data.phase.find("EN VIVO | ");
    if (clockStart != std::string::npos) {
        const std::size_t start = clockStart + std::string("EN VIVO | ").size();
        const std::size_t end = data.phase.find('\'', start);
        if (end != std::string::npos && end > start && end - start < 9) {
            const std::string candidate = data.phase.substr(start, end-start);
            bool numeric = !candidate.empty();
            for (char c : candidate)
                if (!((c >= '0' && c <= '9') || c == '+')) numeric = false;
            if (numeric) clockText = wide(candidate);
        }
    }
    if (data.playbackHoldingResult && data.simulationClockMinute >= 0) {
        clockText = L"JUGADA " + std::to_wstring(std::max(0,data.minute)) +
            L"'  /  RELOJ " + std::to_wstring(std::max(0,data.simulationClockMinute));
    }
    std::wstring minuteText = clockText +
          L"'   \u00B7   " + (data.paused ? L"EN PAUSA" : L"EN VIVO") +
          L"   \u00B7   VISTA 2D";
    label(dc, RECT{center - px(210,dpi), top.bottom - px(26,dpi), center + px(210,dpi), top.bottom - px(4,dpi)},
          minuteText, small, green(), DT_CENTER);

    const int bodyTop = top.bottom + gap;
    const int bottom = area.bottom - inset;
    const int availableWidth = w(top);
    const int feedWidth = availableWidth * 25 / 100;
    const int statsWidth = availableWidth * 24 / 100;
    RECT feed{top.left,bodyTop,top.left + feedWidth,bottom};
    RECT pitch{feed.right + gap,bodyTop,top.right - statsWidth - gap,bottom};
    RECT stats{pitch.right + gap,bodyTop,top.right,bottom};
    panel(dc, feed, panelColor(), borderColor(), px(12,dpi));
    panel(dc, pitch, panelColor(), borderColor(), px(12,dpi));
    panel(dc, stats, panelColor(), borderColor(), px(12,dpi));

    label(dc, RECT{feed.left + px(12,dpi),feed.top + px(10,dpi),feed.right - px(8,dpi),feed.top + px(30,dpi)},
          L"CRONOLOG\u00CDA DEL PARTIDO", heading, gold());
    const int timelineTop = feed.top + px(37,dpi);
    const int timelineBottom = feed.bottom - px(10,dpi);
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
        if (apostrophe != std::wstring::npos && apostrophe < 5 && apostrophe > 0) {
            bool digits = true;
            for (size_t d = 0; d < apostrophe; ++d) {
                if (content[d] < L'0' || content[d] > L'9') digits = false;
            }
            if (digits) {
                minuteLabel = content.substr(0, apostrophe + 1);
                content.erase(0, apostrophe + 1);
                while (!content.empty() && content[0] == L' ') content.erase(0, 1);
            }
        }
        RECT card{feed.left + px(7,dpi), nextY, feed.right - px(7,dpi), nextY};
        RECT message{card.left + px(52,dpi), nextY + px(6,dpi),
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
                           card.left + px(49,dpi), card.top + px(25,dpi)},
                  minuteLabel, body, white());
        } else {
            message.left = card.left + px(17,dpi);
        }
        message.bottom = card.bottom - px(5,dpi);
        label(dc, message, content, body,
              displayed == 0 ? white() : RGB(207,229,237), DT_LEFT, true);
        ++displayed;
        nextY += cardHeight + px(4,dpi);
    }

    label(dc, RECT{pitch.left + px(12,dpi),pitch.top + px(7,dpi),pitch.right - px(10,dpi),pitch.top + px(29,dpi)},
          L"VISTA GENERAL   /   CAMPO 2D", heading, blue());
    RECT pitchArea{pitch.left + px(6,dpi), pitch.top + px(31,dpi),
                   pitch.right - px(6,dpi), pitch.bottom - px(9,dpi)};
    if (w(pitchArea) >= px(170,dpi) && h(pitchArea) >= px(105,dpi)) {
        drawLivePitch(dc, pitchArea, data, dpi);
    }

    label(dc, RECT{stats.left + px(12,dpi),stats.top + px(8,dpi),stats.right - px(8,dpi),stats.top + px(30,dpi)},
          // FOOTBALLITO_STATS_1454Q14E4 - estadisticas RETENIDAS, no inventadas.
          data.playbackHoldingResult ? L"ESTADISTICAS EN ESPERA" :
                                       L"ESTAD\u00CDSTICAS DEL PARTIDO",
          heading, data.playbackHoldingResult ? RGB(255,205,96) : gold());
    struct RowSpec { const wchar_t* label; const char* token; };
    const RowSpec rows[] = {
        {L"Posesi\u00F3n", "Posesion"}, {L"Tiros", "Tiros"},
        {L"Tiros al arco", "Al arco"}, {L"xG", "xG"},
        {L"C\u00F3rners", "Corners"}
    };
    const int statsTop = stats.top + px(38,dpi);
    const int statsH = stats.bottom - statsTop - px(8,dpi);
    const int rowH = std::max(px(30,dpi), statsH/5);
    for (int i=0;i<5;++i) {
        const int y = statsTop + i * rowH;
        RECT r{stats.left + px(7,dpi), y, stats.right - px(7,dpi),
               std::min(static_cast<int>(stats.bottom) - px(3,dpi), y + rowH)};
        if (h(r) < px(32,dpi)) break;
        std::string value = statSegment(data.detail, rows[i].token);
        // Estos valores vienen del estado EN VIVO del simulador, no del texto.
        if (i == 2 && data.shotsOnTargetAvailable) {
            value = std::to_string(std::max(0,data.homeShotsOnTarget)) + " - " +
                    std::to_string(std::max(0,data.awayShotsOnTarget));
        }
        statRow(dc,r,rows[i].label,value,body,small,dpi);
    }

    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    DeleteObject(heading); DeleteObject(body); DeleteObject(small);
    DeleteObject(scoreFace); DeleteObject(clubFace);
    RestoreDC(dc, save);
}
}  // namespace footballito_match_modern_1454q5