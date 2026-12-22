#include "gui/gui_internal.h"
#include "gui/gui_dialogs.h"

#ifdef _WIN32

#include "utils/utils.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>

namespace gui_win32 {

const std::wstring& gameWindowTitle() {
    static const std::wstring title = utf8ToWide(game_settings::gameTitle());
    return title;
}

namespace {

constexpr int kHiddenControlOrigin = -32000;

void clearWindowRegion(HWND hwnd, bool redraw = true) {
    if (!hwnd || !IsWindow(hwnd)) return;
    RECT box{};
    if (GetWindowRgnBox(hwnd, &box) != ERROR) {
        SetWindowRgn(hwnd, nullptr, redraw ? TRUE : FALSE);
    }
}

bool isComboBoxControl(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return false;
    wchar_t className[32]{};
    GetClassNameW(hwnd, className, static_cast<int>(sizeof(className) / sizeof(className[0])));
    return lstrcmpiW(className, L"COMBOBOX") == 0;
}

}  // namespace

int scaleByDpi(const AppState& state, int value) {
    UINT dpi = state.dpi == 0 ? 96 : state.dpi;
    return MulDiv(value, static_cast<int>(dpi), 96);
}

RECT childRectOnParent(HWND child, HWND parent) {
    RECT rect{};
    if (!child || !parent) return rect;
    GetWindowRect(child, &rect);
    MapWindowPoints(nullptr, parent, reinterpret_cast<LPPOINT>(&rect), 2);
    return rect;
}

RECT expandedRect(RECT rect, int dx, int dy) {
    rect.left -= dx;
    rect.top -= dy;
    rect.right += dx;
    rect.bottom += dy;
    return rect;
}

std::wstring utf8ToWide(const std::string& text) {
    if (text.empty()) return std::wstring();
    int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (length <= 0) return std::wstring(text.begin(), text.end());
    std::wstring wide(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], length);
    if (!wide.empty() && wide.back() == L'\0') wide.pop_back();
    return wide;
}

std::string wideToUtf8(const std::wstring& text) {
    if (text.empty()) return std::string();
    int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (length <= 0) return std::string(text.begin(), text.end());
    std::string utf8(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &utf8[0], length, nullptr, nullptr);
    if (!utf8.empty() && utf8.back() == '\0') utf8.pop_back();
    return utf8;
}

std::string toEditText(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 16);
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n' && (i == 0 || text[i - 1] != '\r')) out += '\r';
        out += text[i];
    }
    return out;
}

void setWindowTextUtf8(HWND hwnd, const std::string& text) {
    std::wstring wide = utf8ToWide(toEditText(text));
    SetWindowTextW(hwnd, wide.c_str());
}

std::string getWindowTextUtf8(HWND hwnd) {
    int length = GetWindowTextLengthW(hwnd);
    if (length <= 0) return std::string();
    std::wstring buffer(static_cast<size_t>(length + 1), L'\0');
    GetWindowTextW(hwnd, &buffer[0], length + 1);
    buffer.resize(static_cast<size_t>(length));
    return trim(wideToUtf8(buffer));
}

void updateDynamicStaticText(AppState& state, HWND hwnd, const std::string& text) {
    if (!hwnd || !IsWindow(hwnd)) return;

    RECT oldRect = childRectOnParent(hwnd, state.window);
    setWindowTextUtf8(hwnd, text);
    RECT newRect = childRectOnParent(hwnd, state.window);

    const int padX = scaleByDpi(state, 10);
    const int padY = scaleByDpi(state, 8);
    InflateRect(&oldRect, padX, padY);
    InflateRect(&newRect, padX, padY);
    if (state.window && IsWindow(state.window)) {
        InvalidateRect(state.window, &oldRect, TRUE);
        InvalidateRect(state.window, &newRect, TRUE);
    }
    InvalidateRect(hwnd, nullptr, TRUE);
}

void hideControlAndInvalidate(AppState& state, HWND hwnd, int padX, int padY) {
    if (!hwnd || !IsWindow(hwnd)) return;

    if (isComboBoxControl(hwnd)) {
        SendMessageW(hwnd, CB_SHOWDROPDOWN, FALSE, 0);
    }
    RECT rect = childRectOnParent(hwnd, state.window);
    const bool wasVisible = IsWindowVisible(hwnd);
    if (wasVisible) ShowWindow(hwnd, SW_HIDE);
    RECT hiddenRect = childRectOnParent(hwnd, state.window);
    if (hiddenRect.left != kHiddenControlOrigin || hiddenRect.top != kHiddenControlOrigin) {
        SetWindowPos(hwnd,
                     nullptr,
                     kHiddenControlOrigin,
                     kHiddenControlOrigin,
                     0,
                     0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSENDCHANGING);
    }
    clearWindowRegion(hwnd, false);
    if (state.window && IsWindow(state.window)) {
        InflateRect(&rect, scaleByDpi(state, padX), scaleByDpi(state, padY));
        InvalidateRect(state.window, &rect, TRUE);
    }
}

void showControlAndInvalidate(AppState& state, HWND hwnd, int padX, int padY) {
    if (!hwnd || !IsWindow(hwnd)) return;
    // Las vistas de club ajustan el recorte al colocar cada control. Conservarlo hasta entonces.
    if (!usesClubPageStyle(state.currentPage)) clearWindowRegion(hwnd);
    if (!IsWindowVisible(hwnd)) ShowWindow(hwnd, SW_SHOW);
    RECT rect = childRectOnParent(hwnd, state.window);
    if (state.window && IsWindow(state.window)) {
        InflateRect(&rect, scaleByDpi(state, padX), scaleByDpi(state, padY));
        InvalidateRect(state.window, &rect, TRUE);
    }
    InvalidateRect(hwnd, nullptr, TRUE);
}

void setControlVisibility(AppState& state, HWND hwnd, bool visible, int padX, int padY) {
    if (visible) {
        showControlAndInvalidate(state, hwnd, padX, padY);
    } else {
        hideControlAndInvalidate(state, hwnd, padX, padY);
    }
}

void moveControlAndInvalidate(AppState& state, HWND hwnd, int x, int y, int width, int height, int padX, int padY) {
    if (!hwnd || !IsWindow(hwnd)) return;

    RECT oldRect = childRectOnParent(hwnd, state.window);
    if (oldRect.left == x &&
        oldRect.top == y &&
        oldRect.right - oldRect.left == width &&
        oldRect.bottom - oldRect.top == height) {
        return;
    }
    // Al abrir Nueva carrera se presenta todo el formulario al terminar el layout.
    const bool redrawImmediately =
        !(state.currentPage == GuiPage::NewCareer && state.pageRefreshInProgress) &&
        (state.currentPage != GuiPage::Transfers || hwnd == state.detailEdit);
    MoveWindow(hwnd, x, y, width, height, redrawImmediately ? TRUE : FALSE);
    RECT newRect = childRectOnParent(hwnd, state.window);

    if (state.window && IsWindow(state.window)) {
        InflateRect(&oldRect, scaleByDpi(state, padX), scaleByDpi(state, padY));
        InflateRect(&newRect, scaleByDpi(state, padX), scaleByDpi(state, padY));
        InvalidateRect(state.window, &oldRect, redrawImmediately ? TRUE : FALSE);
        InvalidateRect(state.window, &newRect, redrawImmediately ? TRUE : FALSE);
    }
    InvalidateRect(hwnd, nullptr, redrawImmediately ? TRUE : FALSE);
}

void applyControlViewportClip(AppState& state, HWND hwnd, const RECT* clipRect, bool deferPaint) {
    if (!hwnd || !IsWindow(hwnd)) return;
    if (!clipRect || !state.window || !IsWindow(state.window)) {
        clearWindowRegion(hwnd);
        return;
    }

    const RECT bounds = childRectOnParent(hwnd, state.window);
    RECT visible{};
    IntersectRect(&visible, &bounds, clipRect);
    const bool full = EqualRect(&bounds, &visible) != FALSE;
    if (!IsRectEmpty(&visible)) OffsetRect(&visible, -bounds.left, -bounds.top);

    // Una region sin cambios no debe volver a provocar WM_WINDOWPOSCHANGED.
    RECT current{};
    const int kind = GetWindowRgnBox(hwnd, &current);
    if ((full && kind == ERROR) ||
        (!full && kind == SIMPLEREGION && EqualRect(&current, &visible)) ||
        (!full && kind == NULLREGION && IsRectEmpty(&visible))) {
        return;
    }

    const bool redraw = !deferPaint &&
        (state.currentPage != GuiPage::Transfers || hwnd == state.detailEdit);
    HRGN region = full ? nullptr : CreateRectRgnIndirect(&visible);
    if (!full && !region) return;
    if (!SetWindowRgn(hwnd, region, redraw ? TRUE : FALSE)) {
        if (region) DeleteObject(region);
        return;
    }
    if (!redraw && !deferPaint) InvalidateRect(hwnd, nullptr, FALSE);
}

void applyEditInteriorPadding(AppState& state, HWND hwnd, int horizontalPadding, int verticalPadding) {
    if (!hwnd || !IsWindow(hwnd)) return;

    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    const int hPad = std::max(0, scaleByDpi(state, horizontalPadding));
    const int vPad = std::max(0, scaleByDpi(state, verticalPadding));
    if ((style & ES_MULTILINE) != 0) {
        RECT client{};
        GetClientRect(hwnd, &client);
        RECT textRect{
            client.left + hPad,
            client.top + vPad,
            std::max(client.left + hPad, client.right - hPad),
            std::max(client.top + vPad, client.bottom - vPad)
        };
        SendMessageW(hwnd, EM_SETRECTNP, 0, reinterpret_cast<LPARAM>(&textRect));
    } else {
        SendMessageW(hwnd,
                     EM_SETMARGINS,
                     EC_LEFTMARGIN | EC_RIGHTMARGIN,
                     MAKELPARAM(hPad, hPad));
    }
}

    // FOOTBALLITO_FIXED_BUTTON_ERASE_306K
    // Experimento: evitar el borrado previo de botones owner-draw fijos.
static LRESULT CALLBACK footballitoFixedButtonProc306K(
        HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclassId, DWORD_PTR) {

        if (message == WM_ERASEBKGND) {
            return 1;
        }

        if (message == WM_NCDESTROY) {
            RemoveWindowSubclass(
                hwnd, footballitoFixedButtonProc306K, subclassId);
        }

        return DefSubclassProc(hwnd, message, wParam, lParam);
    }

HWND createControl(AppState& state,
                   DWORD exStyle,
                   const wchar_t* className,
                   const wchar_t* text,
                   DWORD style,
                   int x,
                   int y,
                   int width,
                   int height,
                   HWND parent,
                   int id) {
    HWND hwnd = CreateWindowExW(exStyle,
                                className,
                                text,
                                style,
                                x,
                                y,
                                width,
                                height,
                                parent,
                                reinterpret_cast<HMENU>(static_cast<intptr_t>(id)),
                                state.instance,
                                nullptr);
    if (hwnd && state.font) {
        SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(state.font), TRUE);
    }

    if (hwnd && (lstrcmpiW(className,L"EDIT")==0 || lstrcmpiW(className,L"COMBOBOX")==0)) {
        dialogs::styleInput(hwnd);
    }

    // Q14H.306P: 17 botones anteriores y 8 acciones de fichajes.
    if (hwnd && className &&
        lstrcmpiW(className, L"BUTTON") == 0 &&
        (style & BS_TYPEMASK) == BS_OWNERDRAW &&
        ((id >= 1004 && id <= 1010) ||
         (id >= 1041 && id <= 1050) ||
         id == IDC_SCOUT_BUTTON ||
         id == IDC_SHORTLIST_BUTTON ||
         id == IDC_FOLLOW_SHORTLIST_BUTTON ||
         id == IDC_BUY_BUTTON ||
         id == IDC_PRECONTRACT_BUTTON ||
         id == IDC_LOAN_BUTTON ||
         id == IDC_SELL_BUTTON ||
         id == IDC_SCOUTING_UPGRADE_BUTTON)) {

        SetWindowSubclass(
            hwnd, footballitoFixedButtonProc306K,
            static_cast<UINT_PTR>(0x306B), 0);
    }

    return hwnd;
}

void addComboItem(HWND combo, const std::string& text) {
    std::wstring wide = utf8ToWide(text);
    SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide.c_str()));
}

void resetComboItems(HWND combo, const std::vector<std::string>& items) {
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    for (const auto& item : items) {
        addComboItem(combo, item);
    }
    if (!items.empty()) {
        SendMessageW(combo, CB_SETCURSEL, 0, 0);
    }
}

int comboIndex(HWND combo) {
    return static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0));
}

std::string comboText(HWND combo) {
    int index = comboIndex(combo);
    if (index < 0) return std::string();
    int length = static_cast<int>(SendMessageW(combo, CB_GETLBTEXTLEN, index, 0));
    std::wstring buffer(static_cast<size_t>(length + 1), L'\0');
    SendMessageW(combo, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(buffer.data()));
    buffer.resize(static_cast<size_t>(length));
    return wideToUtf8(buffer);
}

int selectedListViewRow(HWND list) {
    return ListView_GetNextItem(list, -1, LVNI_SELECTED);
}

std::string listViewText(HWND list, int row, int subItem) {
    if (row < 0) return std::string();
    wchar_t buffer[512]{};
    LVITEMW item{};
    item.iSubItem = subItem;
    item.pszText = buffer;
    item.cchTextMax = static_cast<int>(sizeof(buffer) / sizeof(buffer[0]));
    SendMessageW(list, LVM_GETITEMTEXTW, static_cast<WPARAM>(row), reinterpret_cast<LPARAM>(&item));
    return wideToUtf8(buffer);
}

void clearListView(HWND list) {
    ListView_DeleteAllItems(list);
}

void addListViewRow(HWND list, const std::vector<std::string>& values) {
    if (values.empty()) return;
    std::vector<std::wstring> wideValues;
    wideValues.reserve(values.size());
    for (const auto& value : values) {
        wideValues.push_back(utf8ToWide(value));
    }

    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = ListView_GetItemCount(list);
    item.pszText = const_cast<LPWSTR>(wideValues[0].c_str());
    // FOOTBALLITO_NO_FIRST_COLUMN_ICON_1454K19
    item.mask |= LVIF_IMAGE;
    item.iImage = I_IMAGENONE;
    SendMessageW(list, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&item));

    for (size_t i = 1; i < wideValues.size(); ++i) {
        LVITEMW subItem{};
        subItem.iSubItem = static_cast<int>(i);
        subItem.pszText = const_cast<LPWSTR>(wideValues[i].c_str());
        SendMessageW(list, LVM_SETITEMTEXTW, item.iItem, reinterpret_cast<LPARAM>(&subItem));
    }
}

void resetListViewColumns(HWND list, const std::vector<std::pair<std::wstring, int> >& columns) {
    HWND header = ListView_GetHeader(list);
    if (header) {
        int count = Header_GetItemCount(header);
        for (int i = count - 1; i >= 0; --i) {
            ListView_DeleteColumn(list, i);
        }
    }
    for (size_t i = 0; i < columns.size(); ++i) {
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        column.pszText = const_cast<LPWSTR>(columns[i].first.c_str());
        column.cx = columns[i].second;
        column.iSubItem = static_cast<int>(i);
        SendMessageW(list, LVM_INSERTCOLUMNW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(&column));
    }
}

namespace {

struct ColumnSizingProfile {
    int expansionWeight = 100;
    int minPercent = 72;
    int floorPercent = 58;
    int shrinkPriority = 1;
    bool compact = false;
};

struct ColumnContentDensity {
    int averageChars = 0;
    int maxChars = 0;
    int populatedRows = 0;
    bool compactValues = false;
    bool sparse = false;
};

bool containsAnyToken(const std::string& value, std::initializer_list<const char*> tokens) {
    for (const char* token : tokens) {
        if (!token) continue;
        if (value.find(token) != std::string::npos) return true;
    }
    return false;
}

std::string panelTitleForList(const AppState& state, HWND list) {
    if (list == state.tableList) return state.currentModel.primary.title;
    if (list == state.squadList) return state.currentModel.secondary.title;
    if (list == state.transferList) return state.currentModel.footer.title;
    return std::string();
}

std::string columnMemoryKey(const AppState& state,
                            HWND list,
                            const std::vector<std::pair<std::wstring, int> >& columns) {
    std::ostringstream key;
    key << static_cast<int>(state.currentPage) << "|" << panelTitleForList(state, list) << "|" << columns.size();
    for (const auto& column : columns) {
        key << "|" << toLower(trim(wideToUtf8(column.first)));
    }
    return key.str();
}

bool looksCompactCellValue(const std::string& raw) {
    const std::string value = trim(toLower(raw));
    if (value.empty()) return true;

    int alpha = 0;
    int digits = 0;
    int spaces = 0;
    for (unsigned char c : value) {
        if (std::isalpha(c)) ++alpha;
        else if (std::isdigit(c)) ++digits;
        else if (std::isspace(c)) ++spaces;
    }

    if (value.size() <= 4) return true;
    if (alpha == 0 && digits > 0) return true;
    if (digits >= alpha * 2 && value.size() <= 18) return true;
    if (containsAnyToken(value, {"$", "%", "sem", "/100", "/10", "pts", "dg"})) return value.size() <= 18;
    return spaces == 0 && value.size() <= 12;
}

std::vector<ColumnContentDensity> sampleColumnDensities(HWND list, size_t columnCount) {
    std::vector<ColumnContentDensity> densities(columnCount);
    if (!list || columnCount == 0) return densities;

    const int rowCount = ListView_GetItemCount(list);
    const int sampleRows = std::min(rowCount, 18);
    if (sampleRows <= 0) return densities;

    std::vector<int> compactVotes(columnCount, 0);
    for (int row = 0; row < sampleRows; ++row) {
        for (size_t col = 0; col < columnCount; ++col) {
            const std::string value = listViewText(list, row, static_cast<int>(col));
            const std::string trimmed = trim(value);
            if (trimmed.empty() || trimmed == "-") continue;

            ColumnContentDensity& density = densities[col];
            const int length = static_cast<int>(trimmed.size());
            density.averageChars += length;
            density.maxChars = std::max(density.maxChars, length);
            density.populatedRows += 1;
            if (looksCompactCellValue(trimmed)) compactVotes[col] += 1;
        }
    }

    for (size_t col = 0; col < columnCount; ++col) {
        ColumnContentDensity& density = densities[col];
        if (density.populatedRows > 0) {
            density.averageChars /= density.populatedRows;
        }
        density.compactValues = compactVotes[col] >= std::max(1, density.populatedRows * 2 / 3);
        density.sparse = density.populatedRows <= std::max(1, sampleRows / 3);
    }
    return densities;
}

void applyCompactProfile(ColumnSizingProfile& profile, int weight = 42, int minPercent = 86, int floorPercent = 74) {
    profile.expansionWeight = std::min(profile.expansionWeight, weight);
    profile.minPercent = std::max(profile.minPercent, minPercent);
    profile.floorPercent = std::max(profile.floorPercent, floorPercent);
    profile.shrinkPriority = 0;
    profile.compact = true;
}

void applyMediumTextProfile(ColumnSizingProfile& profile, int weight = 132, int minPercent = 68, int floorPercent = 56) {
    profile.expansionWeight = std::max(profile.expansionWeight, weight);
    profile.minPercent = std::min(profile.minPercent, minPercent);
    profile.floorPercent = std::min(profile.floorPercent, floorPercent);
    profile.shrinkPriority = std::max(profile.shrinkPriority, 2);
    profile.compact = false;
}

void applyWideTextProfile(ColumnSizingProfile& profile, int weight = 180, int minPercent = 60, int floorPercent = 48) {
    profile.expansionWeight = std::max(profile.expansionWeight, weight);
    profile.minPercent = std::min(profile.minPercent, minPercent);
    profile.floorPercent = std::min(profile.floorPercent, floorPercent);
    profile.shrinkPriority = std::max(profile.shrinkPriority, 3);
    profile.compact = false;
}

void mergeDensityIntoProfile(ColumnSizingProfile& profile, const ColumnContentDensity& density) {
    if (density.compactValues && density.maxChars <= 16) {
        applyCompactProfile(profile, 40, 88, 76);
    } else if (density.maxChars >= 28 || density.averageChars >= 18) {
        applyWideTextProfile(profile, 200, 56, 44);
    } else if (density.maxChars >= 18 || density.averageChars >= 12) {
        applyMediumTextProfile(profile, 146, 64, 52);
    }

    if (density.sparse) {
        profile.expansionWeight = std::max(32, profile.expansionWeight - 18);
    } else if (density.maxChars >= 24) {
        profile.expansionWeight += 12;
    }
}

ColumnSizingProfile buildColumnSizingProfile(const AppState& state,
                                             HWND list,
                                             size_t index,
                                             const std::wstring& headerText) {
    ColumnSizingProfile profile;
    const std::string panel = toLower(trim(panelTitleForList(state, list)));
    const std::string header = toLower(trim(wideToUtf8(headerText)));

    if (header.size() <= 3 ||
        containsAnyToken(header, {"pj", "pg", "pe", "pp", "gf", "gc", "dg", "pts", "pos", "hab", "gls", "ast",
                                  "xg", "xa", "min", "age", "pot", "fis", "med", "fit"})) {
        applyCompactProfile(profile);
    } else if (containsAnyToken(header, {"edad", "media", "potencial", "fisico", "forma", "moral", "valor",
                                         "salario", "costo", "precio", "riesgo", "tiempo", "semanas"})) {
        applyCompactProfile(profile, 48, 84, 70);
    } else if (containsAnyToken(header, {"jugador", "club", "equipo", "rival", "detalle", "lectura", "perfil",
                                         "competicion", "objetivo", "contexto", "mercado", "nota", "titular"})) {
        applyWideTextProfile(profile);
    } else if (containsAnyToken(header, {"estado", "tipo", "linea", "area", "rol", "encaje", "plan", "accion"})) {
        applyMediumTextProfile(profile);
    }

    if (panel == "leaguetableview" || panel == "leaguepositionwidget" || panel == "competitionsummary" || panel == "racecontext") {
        if (index == 1 || containsAnyToken(header, {"club", "equipo"})) {
            applyWideTextProfile(profile, 220, 56, 44);
        } else {
            applyCompactProfile(profile, 36, 88, 76);
        }
    } else if (panel == "fixturelistview" || panel == "competitionreport" || panel == "seasonhistory") {
        if (containsAnyToken(header, {"rival", "competicion", "detalle", "contexto"})) {
            applyWideTextProfile(profile, 188, 58, 46);
        } else if (containsAnyToken(header, {"estado", "tipo"})) {
            applyMediumTextProfile(profile, 140, 66, 54);
        } else {
            applyCompactProfile(profile, 48, 84, 70);
        }
    } else if (panel == "playertableview" || panel == "youthplayertableview") {
        if (index == 0 || containsAnyToken(header, {"jugador"})) {
            applyWideTextProfile(profile, 212, 56, 44);
        } else if (containsAnyToken(header, {"club", "estado", "rol", "contrato", "situacion"})) {
            applyMediumTextProfile(profile, 148, 64, 52);
        } else {
            applyCompactProfile(profile, 44, 86, 72);
        }
    } else if (panel == "transfermarketview" || panel == "transferpipeline" || panel == "transfertargetcard" ||
               state.currentPage == GuiPage::Transfers) {
        if (containsAnyToken(header, {"jugador", "club", "detalle", "lectura", "mercado", "perfil", "recomendacion"})) {
            applyWideTextProfile(profile, 196, 56, 42);
        } else if (containsAnyToken(header, {"estado", "tipo", "riesgo", "encaje", "rol"})) {
            applyMediumTextProfile(profile, 150, 64, 52);
        } else {
            applyCompactProfile(profile, 40, 86, 74);
        }
    } else if (panel == "newscardlist" || panel == "alertpanel" || panel == "alertpanel / newsfeedpanel" ||
               state.currentPage == GuiPage::News) {
        if (containsAnyToken(header, {"titular", "detalle", "lectura", "contexto", "competicion", "mercado", "club"})) {
            applyWideTextProfile(profile, 204, 54, 42);
        } else if (containsAnyToken(header, {"tipo", "estado"})) {
            applyMediumTextProfile(profile, 144, 64, 52);
        } else {
            applyCompactProfile(profile, 46, 84, 70);
        }
    } else if (panel == "injurylistwidget") {
        if (containsAnyToken(header, {"jugador", "detalle", "nota"})) {
            applyWideTextProfile(profile, 182, 58, 46);
        } else if (containsAnyToken(header, {"tipo", "estado"})) {
            applyMediumTextProfile(profile, 136, 66, 54);
        } else {
            applyCompactProfile(profile, 48, 84, 70);
        }
    } else if (panel == "salarytable" || panel == "boardobjectivetable") {
        if (containsAnyToken(header, {"jugador", "objetivo", "detalle", "concepto"})) {
            applyWideTextProfile(profile, 190, 56, 44);
        } else if (containsAnyToken(header, {"estado", "avance"})) {
            applyMediumTextProfile(profile, 138, 64, 52);
        } else {
            applyCompactProfile(profile, 44, 86, 72);
        }
    }

    return profile;
}

}  // namespace

void autosizeListViewColumns(AppState& state, HWND list, const std::vector<std::pair<std::wstring, int> >& columns) {
    if (!list || columns.empty() || !IsWindow(list)) return;
    RECT client{};
    GetClientRect(list, &client);
    int availableWidth = std::max(0, static_cast<int>(client.right - client.left - 4));
    if (availableWidth <= 0) return;

    if (list == state.squadList && state.currentPage == GuiPage::Youth) {
        // Mantener las cifras juntas y dedicar el resto del ancho a los nombres.
        int nameWidth = availableWidth;
        if (ListView_GetItemCount(list) > ListView_GetCountPerPage(list) &&
            !(GetWindowLongPtrW(list, GWL_STYLE) & WS_VSCROLL)) {
            nameWidth -= GetSystemMetrics(SM_CXVSCROLL);
        }
        for (size_t i = 1; i < columns.size(); ++i) {
            const int width = scaleByDpi(state, columns[i].second);
            ListView_SetColumnWidth(list, static_cast<int>(i), width);
            nameWidth -= width;
        }
        ListView_SetColumnWidth(list, 0, std::max(scaleByDpi(state, columns.front().second), nameWidth));
        return;
    }

    std::vector<int> widths(columns.size(), 0);
    std::vector<int> minWidths(columns.size(), 0);
    std::vector<int> floorWidths(columns.size(), 0);
    std::vector<int> hardFloorWidths(columns.size(), 0);
    std::vector<ColumnSizingProfile> profiles(columns.size());
    const std::vector<ColumnContentDensity> densities = sampleColumnDensities(list, columns.size());
    const std::string memoryKey = columnMemoryKey(state, list, columns);
    const auto remembered = state.columnWidthMemory.find(memoryKey);
    const bool hasRememberedWidths = remembered != state.columnWidthMemory.end() &&
                                     remembered->second.size() == columns.size();
    int totalWidth = 0;

    for (size_t i = 0; i < columns.size(); ++i) {
        profiles[i] = buildColumnSizingProfile(state, list, i, columns[i].first);
        if (i < densities.size()) mergeDensityIntoProfile(profiles[i], densities[i]);

        // Conservar la fecha completa en el calendario.
        const bool fixtureList =
            panelTitleForList(state, list) == "FixtureListView";
        const bool protectFixtureDate =
            fixtureList && i == 0;
        // Evitar recortar nombres y estados del calendario.
        // Cuando falte espacio, conservar el ancho para desplazamiento horizontal.
        const bool protectFixtureDetail =
            fixtureList &&
            ((i == 1 && (columns[i].first == L"Resultado" || columns[i].first == L"Comp")) ||
             (i == 2 && (columns[i].first == L"Partido" ||
                          columns[i].first == L"Rival")) ||
             (i == 3 && columns[i].first == L"Estadio") ||
             (i == 4 && (columns[i].first == L"Estado" || columns[i].first == L"Comp")));
        const bool protectFixtureColumn =
            protectFixtureDate || protectFixtureDetail;

        // FOOTBALLITO_PROTECT_TEAM_WIDTH_1454K31
        // Evitar nombres truncados en la clasificacion.
        // Permitir desplazamiento horizontal si falta espacio.
        const bool protectLeagueTeam =
            panelTitleForList(state, list) == "LeagueTableView" &&
            i == 1 && columns[i].first == L"Equipo";
        SendMessageW(list, LVM_SETCOLUMNWIDTH, static_cast<WPARAM>(i), LVSCW_AUTOSIZE);
        int contentWidth = ListView_GetColumnWidth(list, static_cast<int>(i));
        SendMessageW(list, LVM_SETCOLUMNWIDTH, static_cast<WPARAM>(i), LVSCW_AUTOSIZE_USEHEADER);
        int headerWidth = ListView_GetColumnWidth(list, static_cast<int>(i));
        int autoWidth = std::max(contentWidth, headerWidth);
        int preferredWidth = scaleByDpi(state, columns[i].second);
        int densityWidth = preferredWidth;
        if (i < densities.size() && densities[i].maxChars > 0) {
            const int perChar = scaleByDpi(state, profiles[i].compact ? 5 : 7);
            densityWidth = scaleByDpi(state, 28) + std::min(40, densities[i].maxChars) * perChar;
        }
        int width = std::max(std::max(autoWidth, preferredWidth), std::min(availableWidth, densityWidth));
        if (hasRememberedWidths) {
            width = std::max(scaleByDpi(state, profiles[i].compact ? 44 : 76),
                             (width * 7 + remembered->second[i] * 5) / 12);
        }
        if (protectFixtureColumn) {
            const int textPadding =
                protectFixtureDetail && i == 2 ? 28 : 12;
            width = std::max(
                width,
                std::max(
                    preferredWidth,
                    contentWidth + scaleByDpi(state, textPadding)
                )
            );
        }
        if (protectLeagueTeam) {
            width = std::max(
                width,
                std::max(
                    preferredWidth,
                    contentWidth + scaleByDpi(state, 36)
                )
            );
        }

        int minWidth = clampValue(preferredWidth * profiles[i].minPercent / 100,
                                  scaleByDpi(state, profiles[i].compact ? 54 : 92),
                                  width);
        int floorWidth = clampValue(preferredWidth * profiles[i].floorPercent / 100,
                                    scaleByDpi(state, profiles[i].compact ? 42 : 76),
                                    minWidth);
        int hardFloor = scaleByDpi(state, profiles[i].compact ? 36 : 68);
        widths[i] = width;
        minWidths[i] = (protectFixtureColumn || protectLeagueTeam) ? width : minWidth;
        floorWidths[i] = (protectFixtureColumn || protectLeagueTeam) ? width : floorWidth;
        hardFloorWidths[i] = (protectFixtureColumn || protectLeagueTeam)
            ? width
            : std::min(floorWidth, hardFloor);
        totalWidth += width;
    }

    auto orderedIndices = [&](int minShrinkPriority) {
        std::vector<size_t> order;
        for (size_t i = 0; i < widths.size(); ++i) {
            if (profiles[i].shrinkPriority >= minShrinkPriority) order.push_back(i);
        }
        std::stable_sort(order.begin(), order.end(), [&](size_t lhs, size_t rhs) {
            if (profiles[lhs].shrinkPriority != profiles[rhs].shrinkPriority) {
                return profiles[lhs].shrinkPriority > profiles[rhs].shrinkPriority;
            }
            return profiles[lhs].expansionWeight > profiles[rhs].expansionWeight;
        });
        return order;
    };

    auto shrinkTowards = [&](const std::vector<int>& targets, int minShrinkPriority, int& overflow) {
        std::vector<size_t> order = orderedIndices(minShrinkPriority);
        while (overflow > 0 && !order.empty()) {
            bool changed = false;
            for (size_t index : order) {
                if (overflow <= 0) break;
                int reducible = widths[index] - targets[index];
                if (reducible <= 0) continue;
                int step = std::min(overflow,
                                    std::max(1, std::min(reducible,
                                                         profiles[index].shrinkPriority >= 2 ? 3 : 2)));
                widths[index] -= step;
                overflow -= step;
                changed = true;
            }
            if (!changed) break;
        }
    };

    if (totalWidth < availableWidth && !widths.empty()) {
        int extra = availableWidth - totalWidth;
        std::vector<size_t> order;
        for (size_t i = 0; i < widths.size(); ++i) order.push_back(i);
        std::stable_sort(order.begin(), order.end(), [&](size_t lhs, size_t rhs) {
            return profiles[lhs].expansionWeight > profiles[rhs].expansionWeight;
        });
        while (extra > 0 && !order.empty()) {
            bool changed = false;
            for (size_t index : order) {
                if (extra <= 0) break;
                int grant = std::min(extra, std::max(1, profiles[index].expansionWeight / 60));
                widths[index] += grant;
                extra -= grant;
                changed = true;
            }
            if (!changed) break;
        }
    } else if (totalWidth > availableWidth) {
        int overflow = totalWidth - availableWidth;
        shrinkTowards(minWidths, 2, overflow);
        shrinkTowards(minWidths, 1, overflow);
        shrinkTowards(minWidths, 0, overflow);
        shrinkTowards(floorWidths, 0, overflow);
        shrinkTowards(hardFloorWidths, 0, overflow);

        if (overflow > 0) {
            int currentWidth = 0;
            for (int width : widths) currentWidth += width;
            if (currentWidth > 0) {
                int adjustedTotal = 0;
                for (size_t i = 0; i < widths.size(); ++i) {
                    int scaledWidth = std::max(hardFloorWidths[i], widths[i] * availableWidth / currentWidth);
                    widths[i] = scaledWidth;
                    adjustedTotal += scaledWidth;
                }
                if (!widths.empty() && adjustedTotal != availableWidth) {
                    widths.back() = std::max(hardFloorWidths.back(), widths.back() + (availableWidth - adjustedTotal));
                }
            }
        }
    }

    // FOOTBALLITO_COLUMN_READABILITY_1454Q14H162
    // Conservar nombres y acciones legibles incluso al reducir la ventana.
    // Si no caben todas las columnas, ListView puede desplazarse horizontalmente.
    const std::string readabilityPanel = panelTitleForList(state, list);

    if ((readabilityPanel == "PlayerTableView" ||
         readabilityPanel == "YouthPlayerTableView") &&
        !widths.empty()) {
        SendMessageW(list, LVM_SETCOLUMNWIDTH, 0, LVSCW_AUTOSIZE);
        const int measuredNameWidth = ListView_GetColumnWidth(list, 0);
        widths[0] = std::max(
            widths[0],
            std::max(
                scaleByDpi(state, 208),
                measuredNameWidth + scaleByDpi(state, 28)
            )
        );
    }

    if (readabilityPanel == "ActionCuePanel" &&
        widths.size() == 4) {
        const int readabilityMinimums[] = {80, 105, 220, 360};

        for (size_t i = 0; i < widths.size(); ++i) {
            widths[i] = std::max(
                widths[i],
                scaleByDpi(state, readabilityMinimums[i])
            );
        }

        // FOOTBALLITO_DASHBOARD_ACTION_WIDTHS_227B
        // Distribuir columnas segun el espacio visible en Inicio.
        if (state.currentPage == GuiPage::Dashboard) {
            RECT viewport{};

            if (GetClientRect(list, &viewport)) {
                const int usableWidth = std::max(
                    0,
                    static_cast<int>(
                        viewport.right - viewport.left
                    ) -
                    GetSystemMetrics(SM_CXVSCROLL) -
                    scaleByDpi(state, 4)
                );

                const int priorityWidth = scaleByDpi(state, 82);
                const int destinationWidth = scaleByDpi(state, 100);
                const int actionWidth = scaleByDpi(state, 174);

                const int fixedWidth =
                    priorityWidth +
                    destinationWidth +
                    actionWidth;

                if (usableWidth >=
                    fixedWidth + scaleByDpi(state, 270)) {

                    widths[0] = priorityWidth;
                    widths[1] = destinationWidth;
                    widths[2] = actionWidth;
                    widths[3] = usableWidth - fixedWidth;
                }
            }
        }
    }


    // FOOTBALLITO_DASHBOARD_STATUS_WIDTHS_232
    // Aprovechar mejor el ancho del panel Estado del plantel.
    if (state.currentPage == GuiPage::Dashboard &&
        readabilityPanel == "TeamStatusPanel" &&
        widths.size() == 3) {

        RECT viewport{};

        if (GetClientRect(list, &viewport)) {

            const int available = std::max(
                0,
                static_cast<int>(viewport.right - viewport.left) -
                    GetSystemMetrics(SM_CXVSCROLL) -
                    scaleByDpi(state, 4)
            );

            const int indicatorWidth = scaleByDpi(state, 128);
            const int statusWidth = scaleByDpi(state, 94);

            if (available >=
                indicatorWidth +
                statusWidth +
                scaleByDpi(state, 150)) {

                widths[0] = indicatorWidth;
                widths[1] = statusWidth;
                widths[2] = available - indicatorWidth - statusWidth;
            }
        }
    }

    // FOOTBALLITO_DASHBOARD_POSITION_WIDTH_227B
    if (state.currentPage == GuiPage::Dashboard &&
        readabilityPanel == "LeagueTableView" &&
        !widths.empty()) {

        widths[0] = std::max(
            widths[0],
            scaleByDpi(state, 48)
        );
    }

    // FOOTBALLITO_REMAINING_COLUMN_READABILITY_1454Q14H169
    // Mostrar "Gestionar rol" completo en Plantilla y Cantera.
    if ((readabilityPanel == "PlayerTableView" ||
         readabilityPanel == "YouthPlayerTableView") &&
        widths.size() > 10 &&
        columns[10].first == L"Decision") {
        widths[10] = std::max(
            widths[10],
            scaleByDpi(state, 150)
        );
    }

    // FOOTBALLITO_TACTICS_ROLE_WIDTH_273
    // Mostrar mejor el texto de Rol en Convocatoria.
    // No alterar las columnas de Plantilla ni otras pantallas.
    if (state.currentPage == GuiPage::Tactics &&
        readabilityPanel == "LineupSelectionPanel" &&
        list == state.squadList &&
        columns.size() > 5 &&
        widths.size() > 5 &&
        columns[5].first == L"Rol") {
        const int minimum[] = {170, 120, 110, 55, 48, 175, 106, 68, 98};
        for (size_t i = 0; i < widths.size() && i < std::size(minimum); ++i) {
            widths[i] = std::max(widths[i], scaleByDpi(state, minimum[i]));
        }
    }

    // Conservar nombres de clubes completos en Contexto de la tabla.
    if (readabilityPanel == "RaceContext" &&
        widths.size() > 1 &&
        columns[1].first == L"Club") {
        SendMessageW(list, LVM_SETCOLUMNWIDTH, 1, LVSCW_AUTOSIZE);
        const int measuredClubWidth = ListView_GetColumnWidth(list, 1);
        widths[1] = std::max(
            widths[1],
            std::max(
                scaleByDpi(state, 180),
                measuredClubWidth + scaleByDpi(state, 36)
            )
        );
    }

    // FOOTBALLITO_TRANSFERS_MARKET_COLUMNS_303Z
    // Anchuras minimas exclusivas del mercado de Fichajes.
    // Conservar el desplazamiento horizontal de la tabla.
    if (panelTitleForList(state, list) == "TransferMarketView" &&
        columns.size() == 11 &&
        widths.size() == columns.size() &&
        columns[0].first == L"Jugador" &&
        columns[10].first == L"Club") {
        const int minimumWidths[11] = {
            210, 68, 80, 88, 74, 210, 170, 130, 145, 155, 210
        };
        // Q14H.306EW: respetar anchos legibles en el mercado.
        // Mantener desplazamiento horizontal cuando no caben.
        std::vector<int> readableWidths(widths.size());
        for (size_t i = 0; i < widths.size(); ++i) {
            readableWidths[i] = std::max(
                widths[i],
                scaleByDpi(state, minimumWidths[i]));
        }
        widths.swap(readableWidths);
    }
    for (size_t i = 0; i < widths.size(); ++i) {
        ListView_SetColumnWidth(list, static_cast<int>(i), widths[i]);
    }
    state.columnWidthMemory[memoryKey] = widths;
}

void drawRoundedPanel(HDC hdc, const RECT& rect, COLORREF fill, COLORREF border, int radius) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldBrush = SelectObject(hdc, brush);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    RoundRect(hdc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

void drawPitchOverlay(HDC hdc, const RECT& rect) {
    if (rect.right <= rect.left || rect.bottom <= rect.top) return;

    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    const int stripeWidth = std::max(1, width / 10);
    for (int x = rect.left, stripe = 0; x < rect.right; x += stripeWidth, ++stripe) {
        RECT band{x, rect.top, std::min<LONG>(rect.right, static_cast<LONG>(x + stripeWidth)), rect.bottom};
        HBRUSH brush = CreateSolidBrush(stripe % 2 == 0 ? RGB(12, 91, 62) : RGB(15, 101, 69));
        FillRect(hdc, &band, brush);
        DeleteObject(brush);
    }

    HPEN pen = CreatePen(PS_SOLID, 1, RGB(188, 231, 204));
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(HOLLOW_BRUSH));
    Rectangle(hdc, rect.left, rect.top, rect.right, rect.bottom);
    int midX = (rect.left + rect.right) / 2;
    int midY = (rect.top + rect.bottom) / 2;
    MoveToEx(hdc, midX, rect.top, nullptr);
    LineTo(hdc, midX, rect.bottom);
    int radius = std::min(width / 8, height / 4);
    Ellipse(hdc, midX - radius, midY - radius, midX + radius, midY + radius);

    const int boxWidth = width / 6;
    const int boxHeight = height * 11 / 20;
    const int sixWidth = width / 15;
    const int sixHeight = height * 23 / 100;
    Rectangle(hdc, rect.left, midY - boxHeight / 2, rect.left + boxWidth, midY + boxHeight / 2);
    Rectangle(hdc, rect.right - boxWidth, midY - boxHeight / 2, rect.right, midY + boxHeight / 2);
    Rectangle(hdc, rect.left, midY - sixHeight / 2, rect.left + sixWidth, midY + sixHeight / 2);
    Rectangle(hdc, rect.right - sixWidth, midY - sixHeight / 2, rect.right, midY + sixHeight / 2);

    const int spotRadius = std::max(2, width / 180);
    const int leftSpot = rect.left + boxWidth * 3 / 4;
    const int rightSpot = rect.right - boxWidth * 3 / 4;
    Ellipse(hdc, midX - spotRadius, midY - spotRadius, midX + spotRadius, midY + spotRadius);
    Ellipse(hdc, leftSpot - spotRadius, midY - spotRadius, leftSpot + spotRadius, midY + spotRadius);
    Ellipse(hdc, rightSpot - spotRadius, midY - spotRadius, rightSpot + spotRadius, midY + spotRadius);

    // Arcos de las areas y pequenos semicirculos de esquina para dar profundidad al campo.
    const int arcRadius = boxWidth * 2 / 3;
    Arc(hdc, leftSpot - arcRadius, midY - arcRadius, leftSpot + arcRadius, midY + arcRadius,
        leftSpot, midY - arcRadius / 2, leftSpot, midY + arcRadius / 2);
    Arc(hdc, rightSpot - arcRadius, midY - arcRadius, rightSpot + arcRadius, midY + arcRadius,
        rightSpot, midY + arcRadius / 2, rightSpot, midY - arcRadius / 2);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

void drawSectionHeader(HDC hdc, const RECT& rect, const std::wstring& title) {
    RECT lineRect = rect;
    lineRect.top += 14;
    lineRect.left += 110;
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(52, 78, 98));
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    MoveToEx(hdc, lineRect.left, lineRect.top, nullptr);
    LineTo(hdc, lineRect.right, lineRect.top);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, kThemeAccent);
    DrawTextW(hdc, title.c_str(), -1, const_cast<RECT*>(&rect), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

void drawStatBar(HDC hdc, const RECT& rect, const std::wstring& label, int value, int maxValue, COLORREF accent) {
    int safeMax = std::max(1, maxValue);
    int pct = clampValue(value * 100 / safeMax, 0, 100);

    RECT track = rect;
    track.top += 18;
    drawRoundedPanel(hdc, track, RGB(20, 33, 44), RGB(42, 63, 79), 10);

    RECT fill = track;
    fill.right = fill.left + (track.right - track.left) * pct / 100;
    fill.left += 1;
    fill.top += 1;
    fill.bottom -= 1;
    fill.right = std::max(fill.left + 4, fill.right - 1);
    drawRoundedPanel(hdc, fill, accent, accent, 8);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, kThemeText);
    DrawTextW(hdc, label.c_str(), -1, const_cast<RECT*>(&rect), DT_LEFT | DT_TOP | DT_SINGLELINE);
    std::wostringstream valueStream;
    valueStream << value;
    std::wstring valueText = valueStream.str();
    DrawTextW(hdc, valueText.c_str(), -1, const_cast<RECT*>(&rect), DT_RIGHT | DT_TOP | DT_SINGLELINE);
}

GuiPage pageForControlId(int id) {
    switch (id) {
        case IDC_PAGE_DASHBOARD_BUTTON: return GuiPage::Dashboard;
        case IDC_PAGE_SQUAD_BUTTON: return GuiPage::Squad;
        case IDC_PAGE_TACTICS_BUTTON: return GuiPage::Tactics;
        case IDC_PAGE_CALENDAR_BUTTON: return GuiPage::Calendar;
        case IDC_PAGE_LEAGUE_BUTTON: return GuiPage::League;
        case IDC_PAGE_TRANSFERS_BUTTON: return GuiPage::Transfers;
        case IDC_PAGE_FINANCES_BUTTON: return GuiPage::Finances;
        case IDC_PAGE_YOUTH_BUTTON: return GuiPage::Youth;
        case IDC_PAGE_BOARD_BUTTON: return GuiPage::Board;
        case IDC_PAGE_NEWS_BUTTON: return GuiPage::News;
        default: return GuiPage::Dashboard;
    }
}

bool isPageButtonId(int id) {
    return id >= IDC_PAGE_DASHBOARD_BUTTON && id <= IDC_PAGE_NEWS_BUTTON;
}

bool isPrimaryButtonId(int id) {
    return id == IDC_NEW_CAREER_BUTTON || id == IDC_SIMULATE_BUTTON || id == IDC_BUY_BUTTON ||
           id == IDC_RENEW_BUTTON || id == IDC_SCOUT_BUTTON || id == IDC_PAGE_DASHBOARD_BUTTON ||
           id == IDC_EMPTY_NEW_BUTTON || id == IDC_EMPTY_LOAD_BUTTON || id == IDC_EMPTY_VALIDATE_BUTTON ||
           id == IDC_MENU_CONTINUE_BUTTON || id == IDC_MENU_PLAY_BUTTON;
}

bool isUpgradeButtonId(int id) {
    return id == IDC_YOUTH_UPGRADE_BUTTON || id == IDC_TRAINING_UPGRADE_BUTTON ||
           id == IDC_SCOUTING_UPGRADE_BUTTON || id == IDC_STADIUM_UPGRADE_BUTTON;
}

bool isActionButtonId(int id) {
    return id == IDC_SCOUT_BUTTON || id == IDC_SHORTLIST_BUTTON || id == IDC_FOLLOW_SHORTLIST_BUTTON ||
           id == IDC_BUY_BUTTON || id == IDC_PRECONTRACT_BUTTON || id == IDC_LOAN_BUTTON || id == IDC_RENEW_BUTTON ||
           id == IDC_SELL_BUTTON || id == IDC_PLAN_BUTTON || id == IDC_INSTRUCTION_BUTTON ||
           id == IDC_YOUTH_UPGRADE_BUTTON || id == IDC_TRAINING_UPGRADE_BUTTON ||
           id == IDC_SCOUTING_UPGRADE_BUTTON || id == IDC_STADIUM_UPGRADE_BUTTON;
}

static bool isActivePageButton(const AppState& state, int id) {
    return isPageButtonId(id) && pageForControlId(id) == state.currentPage;
}

static bool usesButtonBadge(int id) {
    return isPageButtonId(id) || id == IDC_DISPLAY_MODE_BUTTON || id == IDC_FRONT_MENU_BUTTON || id == IDC_MENU_CONTINUE_BUTTON ||
           id == IDC_MENU_PLAY_BUTTON || id == IDC_MENU_LOAD_BUTTON || id == IDC_MENU_DELETE_SAVE_BUTTON || id == IDC_MENU_SETTINGS_BUTTON ||
           id == IDC_MENU_CREDITS_BUTTON || id == IDC_MENU_EXIT_BUTTON || id == IDC_MENU_BACK_BUTTON ||
           id == IDC_MENU_APPLY_SETTINGS_BUTTON || id == IDC_MENU_RESET_SETTINGS_BUTTON;
}

static DisplayMode displayModeForButton(const AppState& state) {
    if (state.isBorderlessFullscreen) return DisplayMode::BorderlessFullscreen;
    if (state.window && IsZoomed(state.window)) return DisplayMode::MaximizedWindow;
    return DisplayMode::RestoredWindow;
}

static bool titleMatches(const std::string& value, const char* expected) {
    return value == expected;
}

static bool isTeamLogoSubItem(const AppState& state, HWND list, int subItem) {
    const std::string title = panelTitleForList(state, list);
    if (title == "LeagueTableView") return subItem == 1;
    if (title == "FixtureListView") return subItem == 2;
    if (title == "RaceContext") return subItem == 1;
    if (title == "SeasonHistory" || title == "SeasonRecords") return subItem == 1;
    if (title == "TransferMarketView") return subItem == 10;
    return false;
}

static LRESULT drawTeamLogoSubItem(AppState& state, NMLVCUSTOMDRAW* draw, HWND list) {
    if (!draw || !list || !isTeamLogoSubItem(state, list, draw->iSubItem)) return CDRF_DODEFAULT;

    LVITEMW item{};
    item.mask = LVIF_IMAGE;
    item.iItem = static_cast<int>(draw->nmcd.dwItemSpec);
    item.iSubItem = draw->iSubItem;
    item.iImage = I_IMAGENONE;
    ListView_GetItem(list, &item);
    if (item.iImage < 0) return CDRF_DODEFAULT;

    RECT rect{};
    if (!ListView_GetSubItemRect(list, item.iItem, item.iSubItem, LVIR_BOUNDS, &rect)) return CDRF_DODEFAULT;
    // FOOTBALLITO_1454Q14H16_CLIP_CUSTOMDRAW_LOGOS
    const int savedLogoDcQ14H16 = SaveDC(draw->nmcd.hdc);
    if (savedLogoDcQ14H16 > 0) {
        RECT viewportQ14H16{};
        GetClientRect(list, &viewportQ14H16);
        IntersectClipRect(
            draw->nmcd.hdc,
            std::max(rect.left, viewportQ14H16.left),
            std::max(rect.top, viewportQ14H16.top),
            std::min(rect.right, viewportQ14H16.right),
            std::min(rect.bottom, viewportQ14H16.bottom));
    }
    RECT backgroundQ14H16 = rect;
    backgroundQ14H16.right = std::max(backgroundQ14H16.left, backgroundQ14H16.right - 1);
    backgroundQ14H16.bottom = std::max(backgroundQ14H16.top, backgroundQ14H16.bottom - 1);
    HBRUSH backgroundBrushQ14H16 = CreateSolidBrush(draw->clrTextBk);
    if (backgroundBrushQ14H16) {
        FillRect(draw->nmcd.hdc, &backgroundQ14H16, backgroundBrushQ14H16);
        DeleteObject(backgroundBrushQ14H16);
    }

    // FOOTBALLITO_1454Q14H63_REAL_LOGO_SOURCE
    // La lista estrecha controla solo el espacio nativo de Fecha.
    // La columna Rival se sigue dibujando desde los escudos reales.
    // FOOTBALLITO_TRANSFERS_REAL_LOGO_304ZR7
    // Los escudos de Club se dibujan desde la lista real.
    HIMAGELIST images = (list == state.tableList &&
                            ((state.currentPage == GuiPage::Calendar &&
                              state.currentModel.primary.title == "FixtureListView") ||
                             (state.currentPage == GuiPage::Transfers &&
                              state.currentModel.primary.title == "TransferMarketView")))
        ? state.teamLogoImageList
        : ListView_GetImageList(list, LVSIL_SMALL);
    int iconWidth = 0;
    int iconHeight = 0;
    if (images) {
        ImageList_GetIconSize(images, &iconWidth, &iconHeight);
        const int iconX = rect.left + 5;
        const int iconY = static_cast<int>(rect.top) +
                          std::max(0, (static_cast<int>(rect.bottom - rect.top) - iconHeight) / 2);
        ImageList_Draw(images, item.iImage, draw->nmcd.hdc, iconX, iconY, ILD_TRANSPARENT);
    }

    RECT textRect = rect;
    textRect.left += std::max(24, iconWidth + 10);
    textRect.right -= 6;
    const std::wstring text = utf8ToWide(listViewText(list, item.iItem, item.iSubItem));
    SetBkMode(draw->nmcd.hdc, TRANSPARENT);
    SetTextColor(draw->nmcd.hdc, (draw->nmcd.uItemState & CDIS_SELECTED) ? RGB(255, 255, 255) : kThemeText);
    HGDIOBJ oldFont = SelectObject(draw->nmcd.hdc,
                                   state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
    DrawTextW(draw->nmcd.hdc, text.c_str(), -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(draw->nmcd.hdc, oldFont);
    if (savedLogoDcQ14H16 > 0) RestoreDC(draw->nmcd.hdc, savedLogoDcQ14H16);
    return CDRF_SKIPDEFAULT;
}

static wchar_t pageButtonGlyph(int id) {
    switch (id) {
        case IDC_PAGE_DASHBOARD_BUTTON: return L'H';
        case IDC_PAGE_SQUAD_BUTTON: return L'P';
        case IDC_PAGE_TACTICS_BUTTON: return L'T';
        case IDC_PAGE_CALENDAR_BUTTON: return L'C';
        case IDC_PAGE_LEAGUE_BUTTON: return L'L';
        case IDC_PAGE_TRANSFERS_BUTTON: return L'$';
        case IDC_PAGE_FINANCES_BUTTON: return L'F';
        case IDC_PAGE_YOUTH_BUTTON: return L'Y';
        case IDC_PAGE_BOARD_BUTTON: return L'D';
        case IDC_PAGE_NEWS_BUTTON: return L'N';
        default: return L' ';
    }
}

static bool isFrontMenuButtonId(int id) {
    return id == IDC_MENU_CONTINUE_BUTTON || id == IDC_MENU_PLAY_BUTTON || id == IDC_MENU_LOAD_BUTTON || 
           id == IDC_MENU_DELETE_SAVE_BUTTON ||  id == IDC_MENU_SETTINGS_BUTTON || id == IDC_MENU_CREDITS_BUTTON || id == IDC_MENU_EXIT_BUTTON ||
           id == IDC_MENU_BACK_BUTTON || id == IDC_MENU_VOLUME_BUTTON || id == IDC_MENU_DIFFICULTY_BUTTON ||
           id == IDC_MENU_SPEED_BUTTON || id == IDC_MENU_SIMULATION_BUTTON || id == IDC_MENU_LANGUAGE_BUTTON ||
           id == IDC_MENU_TEXT_SPEED_BUTTON || id == IDC_MENU_VISUAL_BUTTON ||
           id == IDC_MENU_MUSICMODE_BUTTON || id == IDC_MENU_AUDIOFADE_BUTTON ||
           id == IDC_MENU_APPLY_SETTINGS_BUTTON || id == IDC_MENU_RESET_SETTINGS_BUTTON;
}

static bool isFrontMenuSettingButtonId(int id) {
    return id == IDC_MENU_VOLUME_BUTTON || id == IDC_MENU_DIFFICULTY_BUTTON ||
           id == IDC_MENU_SPEED_BUTTON || id == IDC_MENU_SIMULATION_BUTTON || id == IDC_MENU_LANGUAGE_BUTTON ||
           id == IDC_MENU_TEXT_SPEED_BUTTON || id == IDC_MENU_VISUAL_BUTTON ||
           id == IDC_MENU_MUSICMODE_BUTTON || id == IDC_MENU_AUDIOFADE_BUTTON;
}

static bool isFrontMenuMainActionButtonId(int id) {
    return id == IDC_MENU_CONTINUE_BUTTON || id == IDC_MENU_PLAY_BUTTON || id == IDC_MENU_LOAD_BUTTON ||
           id == IDC_MENU_DELETE_SAVE_BUTTON || id == IDC_MENU_SETTINGS_BUTTON || id == IDC_MENU_CREDITS_BUTTON || id == IDC_MENU_EXIT_BUTTON ||
           id == IDC_MENU_BACK_BUTTON || id == IDC_MENU_APPLY_SETTINGS_BUTTON || id == IDC_MENU_RESET_SETTINGS_BUTTON;
}

static bool shouldRenderButtonOnCurrentPage(const AppState& state, int id) {
    if (id == IDC_MENU_CONTINUE_BUTTON || id == IDC_MENU_PLAY_BUTTON || id == IDC_MENU_LOAD_BUTTON ||
        id == IDC_MENU_DELETE_SAVE_BUTTON || id == IDC_MENU_SETTINGS_BUTTON || id == IDC_MENU_CREDITS_BUTTON || id == IDC_MENU_EXIT_BUTTON) {
        if (id == IDC_MENU_LOAD_BUTTON || id == IDC_MENU_DELETE_SAVE_BUTTON) {
            return state.currentPage == GuiPage::MainMenu || state.currentPage == GuiPage::Saves;
        }
        return state.currentPage == GuiPage::MainMenu;
    }
    if (isFrontMenuSettingButtonId(id)) {
        return state.currentPage == GuiPage::Settings;
    }
    if (id == IDC_MENU_APPLY_SETTINGS_BUTTON || id == IDC_MENU_RESET_SETTINGS_BUTTON) {
        return state.currentPage == GuiPage::Settings;
    }
    if (id == IDC_MENU_BACK_BUTTON) {
        return state.currentPage == GuiPage::Settings || state.currentPage == GuiPage::Credits || state.currentPage == GuiPage::Saves;
    }
    if (id == IDC_NEW_CAREER_BUTTON || id == IDC_LOAD_BUTTON || id == IDC_SAVE_BUTTON ||
        id == IDC_SIMULATE_BUTTON || id == IDC_VALIDATE_BUTTON || id == IDC_DISPLAY_MODE_BUTTON ||
        id == IDC_FRONT_MENU_BUTTON || id == IDC_EMPTY_NEW_BUTTON || id == IDC_EMPTY_LOAD_BUTTON ||
        id == IDC_EMPTY_VALIDATE_BUTTON || isPageButtonId(id) || isActionButtonId(id)) {
        return !isFrontMenuPage(state.currentPage);
    }
    return true;
}

static wchar_t buttonBadgeGlyph(int id, DisplayMode displayMode) {
    if (id == IDC_DISPLAY_MODE_BUTTON) {
        return displayMode == DisplayMode::BorderlessFullscreen ? L'W'
             : (displayMode == DisplayMode::MaximizedWindow ? L'F' : L'M');
    }
    if (id == IDC_MENU_CONTINUE_BUTTON) return L'C';
    if (id == IDC_MENU_PLAY_BUTTON) return L'N';
    if (id == IDC_MENU_LOAD_BUTTON) return L'L';
    if (id == IDC_MENU_DELETE_SAVE_BUTTON) return L'B';
    if (id == IDC_FRONT_MENU_BUTTON) return L'M';
    if (id == IDC_MENU_SETTINGS_BUTTON) return L'A';
    if (id == IDC_MENU_CREDITS_BUTTON) return L'R';
    if (id == IDC_MENU_EXIT_BUTTON) return L'S';
    if (id == IDC_MENU_BACK_BUTTON) return L'V';
    if (id == IDC_MENU_APPLY_SETTINGS_BUTTON) return L'A';
    if (id == IDC_MENU_RESET_SETTINGS_BUTTON) return L'O';
    return pageButtonGlyph(id);
}


static bool isMainMenuHeroButton(const AppState& state, int id) {
    if (state.currentPage != GuiPage::MainMenu) return false;
    return id == IDC_MENU_PLAY_BUTTON ||
           id == IDC_MENU_CONTINUE_BUTTON ||
           id == IDC_MENU_LOAD_BUTTON ||
           id == IDC_MENU_SETTINGS_BUTTON ||
           id == IDC_MENU_CREDITS_BUTTON ||
           id == IDC_MENU_EXIT_BUTTON;
}

static const wchar_t* mainMenuButtonSubtitle(int id) {
    switch (id) {
        case IDC_MENU_PLAY_BUTTON: return L"Comienza una nueva historia";
        case IDC_MENU_CONTINUE_BUTTON: return L"Sigue tu carrera actual";
        case IDC_MENU_LOAD_BUTTON: return L"Abre una partida guardada";
        case IDC_MENU_SETTINGS_BUTTON: return L"Ajusta el juego a tu medida";
        case IDC_MENU_CREDITS_BUTTON: return L"Equipo, proyecto y agradecimientos";
        case IDC_MENU_EXIT_BUTTON: return L"Salir de Chilean Footballito";
        default: return L"";
    }
}

static wchar_t mainMenuButtonSymbol(int id) {
    switch (id) {
        case IDC_MENU_PLAY_BUTTON: return L'+';
        case IDC_MENU_CONTINUE_BUTTON: return L'>';
        case IDC_MENU_LOAD_BUTTON: return L'L';
        case IDC_MENU_SETTINGS_BUTTON: return L'*';
        case IDC_MENU_CREDITS_BUTTON: return L'i';
        case IDC_MENU_EXIT_BUTTON: return L'X';
        default: return L' ';
    }
}

void drawThemedButton(AppState& state, const DRAWITEMSTRUCT* drawItem) {
    if (!drawItem) return;
    int id = static_cast<int>(drawItem->CtlID);
    if (!IsWindow(drawItem->hwndItem) || !IsWindowVisible(drawItem->hwndItem) ||
        !shouldRenderButtonOnCurrentPage(state, id)) {
        return;
    }
    HDC hdc = drawItem->hDC;
    RECT rect = drawItem->rcItem;
    bool pressed = (drawItem->itemState & ODS_SELECTED) != 0;
    bool disabled = (drawItem->itemState & ODS_DISABLED) != 0;
    bool activePage = isActivePageButton(state, id);
    bool focused = GetFocus() == drawItem->hwndItem || (drawItem->itemState & ODS_FOCUS) != 0;

    COLORREF fill = kThemePanelAlt;
    COLORREF border = RGB(40, 62, 77);
    COLORREF text = kThemeText;
    const DisplayMode displayMode = displayModeForButton(state);
    if (isPageButtonId(id)) {
        fill = RGB(14, 24, 32);
        border = RGB(35, 56, 69);
    } else if (id == IDC_MENU_CONTINUE_BUTTON) {
        fill = RGB(16, 67, 74);
        border = RGB(74, 184, 196);
    } else if (id == IDC_MENU_PLAY_BUTTON) {
        fill = RGB(15, 88, 60);
        border = RGB(67, 199, 132);
    } else if (id == IDC_MENU_LOAD_BUTTON) {
        fill = RGB(25, 41, 60);
        border = RGB(93, 139, 198);
    } else if (id == IDC_MENU_SETTINGS_BUTTON) {
        fill = RGB(20, 46, 78);
        border = RGB(90, 149, 224);
    } else if (id == IDC_MENU_CREDITS_BUTTON) {
        fill = RGB(57, 45, 20);
        border = kThemeAccent;
    } else if (id == IDC_MENU_APPLY_SETTINGS_BUTTON) {
        fill = RGB(18, 75, 56);
        border = RGB(71, 180, 128);
    } else if (id == IDC_MENU_RESET_SETTINGS_BUTTON) {
        fill = RGB(57, 45, 20);
        border = kThemeWarning;
    } else if (id == IDC_MENU_EXIT_BUTTON) {
        fill = RGB(55, 27, 32);
        border = RGB(186, 92, 104);
    } else if (id == IDC_MENU_BACK_BUTTON) {
        fill = RGB(29, 39, 48);
        border = RGB(88, 112, 128);
    } else if (isFrontMenuSettingButtonId(id)) {
        fill = RGB(15, 31, 42);
        if (id == IDC_MENU_DIFFICULTY_BUTTON) border = kThemeAccent;
        else if (id == IDC_MENU_SPEED_BUTTON || id == IDC_MENU_TEXT_SPEED_BUTTON) border = kThemeWarning;
        else if (id == IDC_MENU_SIMULATION_BUTTON || id == IDC_MENU_VISUAL_BUTTON) border = kThemeAccentBlue;
        else if (id == IDC_MENU_VOLUME_BUTTON || id == IDC_MENU_MUSICMODE_BUTTON) border = kThemeAccentGreen;
        else if (id == IDC_MENU_LANGUAGE_BUTTON) border = RGB(109, 175, 221);
        else if (id == IDC_MENU_AUDIOFADE_BUTTON) border = RGB(128, 150, 163);
    } else if (id == IDC_DISPLAY_MODE_BUTTON) {
        fill = displayMode == DisplayMode::BorderlessFullscreen
            ? RGB(24, 58, 80)
            : (displayMode == DisplayMode::MaximizedWindow ? RGB(32, 48, 66) : RGB(42, 53, 30));
        border = kThemeAccentBlue;
    } else if (id == IDC_FRONT_MENU_BUTTON) {
        fill = RGB(26, 44, 64);
        border = RGB(105, 156, 219);
    } else if (isPrimaryButtonId(id)) {
        fill = RGB(19, 63, 49);
        border = kThemeAccentGreen;
    } else if (isUpgradeButtonId(id)) {
        fill = RGB(50, 39, 19);
        border = kThemeAccent;
    } else if (id == IDC_VALIDATE_BUTTON) {
        fill = RGB(30, 43, 70);
        border = kThemeAccentBlue;
    } else if (id == IDC_SAVE_BUTTON || id == IDC_LOAD_BUTTON) {
        fill = RGB(28, 40, 53);
    }
    if (state.currentPage == GuiPage::Dashboard) {
        if (id == IDC_SIMULATE_BUTTON) {
            fill = RGB(7, 117, 75);
            border = RGB(47, 222, 148);
        } else if (id == IDC_SAVE_BUTTON) {
            fill = RGB(22, 47, 76);
            border = RGB(72, 136, 213);
        } else if (isPageButtonId(id)) {
            fill = RGB(11, 35, 53);
            border = RGB(42, 78, 108);
        }
    }

    if (activePage) {
        if (state.currentPage == GuiPage::Dashboard &&
            id == IDC_PAGE_DASHBOARD_BUTTON) {
            fill = RGB(8, 107, 73);
            border = RGB(45, 224, 149);
        } else {
            fill = RGB(68, 54, 20);
            border = kThemeAccent;
        }
    }
    if (pressed) {
        fill = RGB(std::max(0, static_cast<int>(GetRValue(fill)) - 12),
                   std::max(0, static_cast<int>(GetGValue(fill)) - 12),
                   std::max(0, static_cast<int>(GetBValue(fill)) - 12));
    }
    if (disabled) {
        fill = RGB(23, 28, 32);
        border = RGB(48, 55, 62);
        text = RGB(100, 108, 114);
    }
    if (focused && !disabled) {
        border = RGB(242, 225, 164);
    }

    const bool playerButton = id == IDC_PLAYER_SHEET || id == IDC_TRANSFER_PREV_PLAYER || id == IDC_TRANSFER_NEXT_PLAYER ||
                              id == IDC_TRANSFER_PIN || id == IDC_TRANSFER_COMPARE;
    const bool transferAction = state.currentPage == GuiPage::Transfers && isActionButtonId(id);
    if (transferAction || playerButton || id == IDC_TRANSFER_FILTERS || id == IDC_TRANSFER_SEARCH_TOGGLE || id == IDC_TRANSFER_SEARCH_CLEAR ||
        id == IDC_TRANSFER_PREV_PAGE || id == IDC_TRANSFER_NEXT_PAGE) {
        const COLORREF previous = SetDCBrushColor(hdc, playerButton ? kThemePanel : kThemeShell);
        FillRect(hdc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SetDCBrushColor(hdc, previous);
    }
    drawRoundedPanel(hdc, rect, fill, border, isFrontMenuButtonId(id) ? 16 : 12);

    RECT accentRect = rect;
    accentRect.right = accentRect.left + (isFrontMenuButtonId(id) ? 6 : 4);
    COLORREF accentColor = activePage ? kThemeAccent : (isPrimaryButtonId(id) ? kThemeAccentGreen : border);

    if (state.currentPage == GuiPage::Dashboard &&
        id == IDC_PAGE_DASHBOARD_BUTTON) {
        accentColor = RGB(45, 224, 149);
    }
    if (id == IDC_MENU_CONTINUE_BUTTON) accentColor = RGB(87, 196, 204);
    if (id == IDC_FRONT_MENU_BUTTON) accentColor = RGB(105, 156, 219);
    if (id == IDC_MENU_SETTINGS_BUTTON) accentColor = kThemeAccentBlue;
    if (id == IDC_MENU_LOAD_BUTTON) accentColor = RGB(110, 157, 215);
    if (id == IDC_MENU_CREDITS_BUTTON) accentColor = kThemeAccent;
    if (id == IDC_MENU_APPLY_SETTINGS_BUTTON) accentColor = kThemeAccentGreen;
    if (id == IDC_MENU_RESET_SETTINGS_BUTTON) accentColor = kThemeWarning;
    if (id == IDC_MENU_EXIT_BUTTON) accentColor = RGB(207, 101, 114);
    if (id == IDC_MENU_BACK_BUTTON) accentColor = RGB(108, 131, 145);
    if (id == IDC_MENU_DIFFICULTY_BUTTON) accentColor = kThemeAccent;
    if (id == IDC_MENU_SPEED_BUTTON) accentColor = kThemeWarning;
    if (id == IDC_MENU_SIMULATION_BUTTON) accentColor = kThemeAccentBlue;
    if (id == IDC_MENU_LANGUAGE_BUTTON) accentColor = RGB(109, 175, 221);
    if (id == IDC_MENU_TEXT_SPEED_BUTTON) accentColor = kThemeWarning;
    if (id == IDC_MENU_VISUAL_BUTTON) accentColor = kThemeAccentBlue;
    if (id == IDC_MENU_MUSICMODE_BUTTON) accentColor = kThemeAccentGreen;
    if (id == IDC_MENU_AUDIOFADE_BUTTON) accentColor = RGB(128, 150, 163);
    HBRUSH accentBrush = CreateSolidBrush(accentColor);
    FillRect(hdc, &accentRect, accentBrush);
    DeleteObject(accentBrush);

    if (focused && !disabled) {
        RECT focusRect = rect;
        InflateRect(&focusRect, -4, -4);
        HPEN focusPen = CreatePen(PS_SOLID, 2, RGB(244, 226, 158));
        HGDIOBJ oldPen = SelectObject(hdc, focusPen);
        HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(HOLLOW_BRUSH));
        RoundRect(hdc, focusRect.left, focusRect.top, focusRect.right, focusRect.bottom, 12, 12);
        SelectObject(hdc, oldPen);
        SelectObject(hdc, oldBrush);
        DeleteObject(focusPen);
    }

    wchar_t textBuffer[128]{};
    GetWindowTextW(drawItem->hwndItem, textBuffer, static_cast<int>(sizeof(textBuffer) / sizeof(textBuffer[0])));

    // FOOTBALLITO_DASHBOARD_VECTOR_ICONS_203
    if (state.currentPage == GuiPage::Dashboard &&
        (isPageButtonId(id) || id == IDC_FRONT_MENU_BUTTON ||
         id == IDC_SIMULATE_BUTTON || id == IDC_SAVE_BUTTON)) {

        const bool navigation = isPageButtonId(id) ||
                                id == IDC_FRONT_MENU_BUTTON;
        const bool advance = id == IDC_SIMULATE_BUTTON;
        const bool save = id == IDC_SAVE_BUTTON;

        const int buttonWidth = rect.right - rect.left;
        const int buttonHeight = rect.bottom - rect.top;

        const bool customNavigation = navigation && buttonHeight >= 28;
        const bool customAction = !navigation && buttonHeight >= 44 &&
            (advance ? buttonWidth >= 220 : buttonWidth >= 140);

        if (customNavigation || customAction) {
            const std::wstring caption(textBuffer);
            const bool home = id == IDC_PAGE_DASHBOARD_BUTTON;

            const COLORREF iconColor = disabled ? RGB(112, 125, 132) :
                home ? RGB(242, 255, 248) :
                advance ? RGB(247, 255, 250) :
                RGB(177, 212, 240);

            const int cx = advance
                ? rect.left + buttonWidth / 2 - 105
                : rect.left + 23;

            const int cy = rect.top + buttonHeight / 2;

            HPEN iconPen = CreatePen(PS_SOLID, 2, iconColor);
            HGDIOBJ previousPen = SelectObject(hdc, iconPen);
            HGDIOBJ previousBrush = SelectObject(
                hdc, GetStockObject(HOLLOW_BRUSH));

            auto line = [&](int x1, int y1, int x2, int y2) {
                MoveToEx(hdc, cx + x1, cy + y1, nullptr);
                LineTo(hdc, cx + x2, cy + y2);
            };

            if (advance) {
                HBRUSH playBrush = CreateSolidBrush(iconColor);
                HGDIOBJ oldPlayBrush = SelectObject(hdc, playBrush);

                POINT triangle[3] = {
                    {cx - 5, cy - 9},
                    {cx + 8, cy},
                    {cx - 5, cy + 9}
                };

                Polygon(hdc, triangle, 3);
                SelectObject(hdc, oldPlayBrush);
                DeleteObject(playBrush);

                const int arrowX = rect.right - 28;
                MoveToEx(hdc, arrowX - 5, cy - 6, nullptr);
                LineTo(hdc, arrowX + 1, cy);
                LineTo(hdc, arrowX - 5, cy + 6);
            }
            else if (save) {
                Rectangle(hdc, cx - 9, cy - 9, cx + 9, cy + 9);
                Rectangle(hdc, cx - 5, cy - 9, cx + 5, cy - 2);
                Rectangle(hdc, cx - 5, cy + 2, cx + 5, cy + 9);
            }
            else if (home) {
                line(-9, -1, 0, -9);
                line(0, -9, 9, -1);
                line(-7, -2, -7, 9);
                line(-7, 9, 7, 9);
                line(7, 9, 7, -2);
                Rectangle(hdc, cx - 2, cy + 2, cx + 3, cy + 9);
            }
            else if (caption == L"Plantilla") {
                Ellipse(hdc, cx - 9, cy - 8, cx - 2, cy - 1);
                Ellipse(hdc, cx + 2, cy - 8, cx + 9, cy - 1);
                line(-10, 8, -10, 3);
                line(-10, 3, -2, 1);
                line(-2, 1, 0, 8);
                line(0, 8, 2, 1);
                line(2, 1, 10, 3);
                line(10, 3, 10, 8);
            }
            else if (caption == L"Tacticas" ||
                     caption == L"Tácticas") {
                Ellipse(hdc, cx - 9, cy - 9, cx - 3, cy - 3);
                Ellipse(hdc, cx + 4, cy + 3, cx + 10, cy + 9);
                line(-5, 7, 6, -6);
                line(1, -6, 6, -6);
                line(6, -6, 6, -1);
                line(-9, 3, -3, 9);
                line(-3, 3, -9, 9);
            }
            else if (caption == L"Calendario") {
                Rectangle(hdc, cx - 9, cy - 8, cx + 9, cy + 9);
                line(-9, -3, 9, -3);
                line(-5, -10, -5, -5);
                line(5, -10, 5, -5);
                line(-5, 2, -2, 2);
                line(2, 2, 5, 2);
                line(-5, 6, -2, 6);
                line(2, 6, 5, 6);
            }
            else if (caption == L"Liga") {
                Rectangle(hdc, cx - 6, cy - 9, cx + 6, cy + 1);
                line(-6, -6, -10, -6);
                line(-10, -6, -9, -1);
                line(-9, -1, -5, 2);
                line(6, -6, 10, -6);
                line(10, -6, 9, -1);
                line(9, -1, 5, 2);
                line(0, 1, 0, 7);
                line(-6, 8, 6, 8);
            }
            else if (caption == L"Fichajes") {
                line(-10, -5, 9, -5);
                line(9, -5, 4, -9);
                line(9, -5, 4, -1);
                line(10, 5, -9, 5);
                line(-9, 5, -4, 1);
                line(-9, 5, -4, 9);
            }
            else if (caption == L"Finanzas") {
                Ellipse(hdc, cx - 9, cy - 9, cx + 9, cy - 3);
                Ellipse(hdc, cx - 9, cy - 3, cx + 9, cy + 3);
                Ellipse(hdc, cx - 9, cy + 3, cx + 9, cy + 9);
                line(-9, -6, -9, 6);
                line(9, -6, 9, 6);
            }
            else if (caption == L"Cantera") {
                POINT cap[4] = {
                    {cx - 10, cy - 3},
                    {cx, cy - 9},
                    {cx + 10, cy - 3},
                    {cx, cy + 3}
                };
                Polygon(hdc, cap, 4);
                line(-6, 1, -6, 7);
                line(-6, 7, 0, 10);
                line(0, 10, 6, 7);
                line(6, 7, 6, 1);
                line(10, -3, 10, 8);
            }
            else if (caption == L"Directiva") {
                Ellipse(hdc, cx - 4, cy - 9, cx + 4, cy - 1);
                line(-8, 9, -7, 3);
                line(-7, 3, -3, 1);
                line(-3, 1, 3, 1);
                line(3, 1, 7, 3);
                line(7, 3, 8, 9);
                line(-8, 9, 8, 9);
            }
            else if (caption == L"Noticias") {
                Rectangle(hdc, cx - 8, cy - 9, cx + 8, cy + 9);
                line(-4, -4, 4, -4);
                line(-4, 0, 4, 0);
                line(-4, 4, 4, 4);
            }
            else {
                Rectangle(hdc, cx - 9, cy - 9, cx + 9, cy + 9);
                line(-5, -4, 5, -4);
                line(-5, 0, 5, 0);
                line(-5, 4, 5, 4);
            }

            SelectObject(hdc, previousPen);
            SelectObject(hdc, previousBrush);
            DeleteObject(iconPen);

            RECT textRect = rect;

            if (navigation) {
                textRect.left += 46;
                textRect.right -= 7;
            } else if (save) {
                textRect.left += 35;
                textRect.right -= 8;
            } else {
                textRect.left += 15;
                textRect.right -= 15;
            }

            const int oldBkMode = SetBkMode(hdc, TRANSPARENT);
            COLORREF oldTextColor = SetTextColor(
                hdc,
                disabled ? RGB(125, 136, 143) :
                RGB(244, 249, 252)
            );

            HFONT buttonFont = (navigation ? state.font : state.sectionFont);
            if (!buttonFont) buttonFont = state.font;
            if (!buttonFont) {
                buttonFont = static_cast<HFONT>(
                    GetStockObject(DEFAULT_GUI_FONT));
            }

            HGDIOBJ previousFont = SelectObject(hdc, buttonFont);

            DrawTextW(
                hdc,
                textBuffer,
                -1,
                &textRect,
                DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS |
                    (navigation ? DT_LEFT : DT_CENTER)
            );

            SelectObject(hdc, previousFont);
            SetTextColor(hdc, oldTextColor);
            SetBkMode(hdc, oldBkMode);
            return;
        }
    }

    if (isMainMenuHeroButton(state, id)) {
        const int height = std::max(1L, rect.bottom - rect.top);
        const int iconSize = std::max(30, std::min(44, height - 18));
        RECT iconRect{
            rect.left + 18,
            rect.top + (height - iconSize) / 2,
            rect.left + 18 + iconSize,
            rect.top + (height - iconSize) / 2 + iconSize
        };

        COLORREF iconFill = RGB(31, 54, 68);
        if (id == IDC_MENU_PLAY_BUTTON) iconFill = RGB(50, 164, 105);
        else if (id == IDC_MENU_CONTINUE_BUTTON) iconFill = RGB(55, 145, 153);
        else if (id == IDC_MENU_LOAD_BUTTON) iconFill = RGB(75, 126, 190);
        else if (id == IDC_MENU_SETTINGS_BUTTON) iconFill = RGB(68, 117, 190);
        else if (id == IDC_MENU_CREDITS_BUTTON) iconFill = RGB(176, 139, 57);
        else if (id == IDC_MENU_EXIT_BUTTON) iconFill = RGB(175, 72, 84);

        if (disabled) iconFill = RGB(59, 65, 70);

        drawRoundedPanel(hdc,
                         iconRect,
                         iconFill,
                         disabled ? RGB(73, 78, 83) : RGB(
                             std::min(255, static_cast<int>(GetRValue(iconFill)) + 30),
                             std::min(255, static_cast<int>(GetGValue(iconFill)) + 30),
                             std::min(255, static_cast<int>(GetBValue(iconFill)) + 30)),
                         12);

        RECT iconText = iconRect;
        HGDIOBJ oldIconFont = SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, disabled ? RGB(125, 130, 134) : RGB(245, 248, 250));
        wchar_t symbolText[2]{mainMenuButtonSymbol(id), L'\0'};
        DrawTextW(hdc, symbolText, -1, &iconText, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldIconFont);

        RECT titleRect{
            iconRect.right + 18,
            rect.top + 8,
            rect.right - 50,
            rect.top + height / 2 + 4
        };
        RECT subtitleRect{
            iconRect.right + 18,
            rect.top + height / 2 - 2,
            rect.right - 50,
            rect.bottom - 7
        };

        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, text);
        HGDIOBJ oldTitleFont = SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
        DrawTextW(hdc, textBuffer, -1, &titleRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, oldTitleFont);

        SetTextColor(hdc, disabled ? RGB(82, 89, 95) : RGB(166, 192, 203));
        HGDIOBJ oldSubFont = SelectObject(hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
        DrawTextW(hdc,
                  mainMenuButtonSubtitle(id),
                  -1,
                  &subtitleRect,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, oldSubFont);

        RECT arrowRect{rect.right - 42, rect.top, rect.right - 12, rect.bottom};
        SetTextColor(hdc, disabled ? RGB(76, 82, 87) : border);
        HGDIOBJ oldArrowFont = SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
        DrawTextW(hdc, L">", -1, &arrowRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldArrowFont);
        return;
    }

    const bool centeredSettingsAction =
        (state.currentPage == GuiPage::Settings &&
         (id == IDC_MENU_APPLY_SETTINGS_BUTTON ||
          id == IDC_MENU_RESET_SETTINGS_BUTTON ||
          id == IDC_MENU_BACK_BUTTON)) ||
        (state.currentPage == GuiPage::Credits &&
         id == IDC_MENU_BACK_BUTTON) ||
        (state.currentPage == GuiPage::NewCareer &&
         id == IDC_FRONT_MENU_BUTTON);

    RECT textRect = rect;
    const bool showBadge = usesButtonBadge(id) && !centeredSettingsAction && !usesClubPageStyle(state.currentPage);
    if (showBadge) {
        RECT badgeRect{rect.left + 14, rect.top + 8, rect.left + 38, rect.bottom - 8};
        COLORREF badgeFill = RGB(28, 46, 58);
        if (id == IDC_DISPLAY_MODE_BUTTON) badgeFill = kThemeAccentBlue;
        else if (id == IDC_FRONT_MENU_BUTTON) badgeFill = RGB(105, 156, 219);
        else if (activePage) badgeFill = kThemeAccent;
        else if (id == IDC_MENU_CONTINUE_BUTTON) badgeFill = RGB(87, 196, 204);
        else if (id == IDC_MENU_PLAY_BUTTON) badgeFill = RGB(67, 199, 132);
        else if (id == IDC_MENU_LOAD_BUTTON) badgeFill = RGB(110, 157, 215);
        else if (id == IDC_MENU_SETTINGS_BUTTON) badgeFill = kThemeAccentBlue;
        else if (id == IDC_MENU_CREDITS_BUTTON) badgeFill = kThemeAccent;
        else if (id == IDC_MENU_APPLY_SETTINGS_BUTTON) badgeFill = kThemeAccentGreen;
        else if (id == IDC_MENU_RESET_SETTINGS_BUTTON) badgeFill = kThemeWarning;
        else if (id == IDC_MENU_EXIT_BUTTON) badgeFill = RGB(207, 101, 114);
        else if (id == IDC_MENU_BACK_BUTTON) badgeFill = RGB(108, 131, 145);
        HBRUSH badgeBrush = CreateSolidBrush(badgeFill);
        HGDIOBJ oldBrush = SelectObject(hdc, badgeBrush);
        HGDIOBJ oldPen = SelectObject(hdc, GetStockObject(NULL_PEN));
        Ellipse(hdc, badgeRect.left, badgeRect.top, badgeRect.right, badgeRect.bottom);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(badgeBrush);

        RECT badgeText = badgeRect;
        SetTextColor(hdc,
                     id == IDC_DISPLAY_MODE_BUTTON ? RGB(10, 24, 35)
                                                   : (activePage ? RGB(34, 27, 8) : RGB(225, 234, 239)));
        HGDIOBJ oldBadgeFont = SelectObject(hdc, state.sectionFont ? state.sectionFont : state.font);
        const wchar_t glyph = buttonBadgeGlyph(id, displayMode);
        wchar_t iconText[2]{glyph, L'\0'};
        DrawTextW(hdc, iconText, -1, &badgeText, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldBadgeFont);

        textRect.left += 46;
    } else if (!centeredSettingsAction && !usesClubPageStyle(state.currentPage)) {
        textRect.left += 6;
    }
    if (pressed) OffsetRect(&textRect, 0, 1);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, text);
    HGDIOBJ oldFont = SelectObject(hdc,
                                   isFrontMenuMainActionButtonId(id)
                                       ? (state.sectionFont ? state.sectionFont : state.font)
                                       : (state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT))));
    DrawTextW(hdc,
              textBuffer,
              -1,
              &textRect,
              (showBadge ? DT_LEFT : DT_CENTER) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(hdc, oldFont);
}

// FOOTBALLITO_DASHBOARD_DARK_HEADERS_221
LRESULT handleListCustomDraw(AppState& state, LPNMHDR header);

namespace {

// El sistema conserva los rangos, la captura del raton, el teclado y la rueda.
// Solo se pinta la parte no cliente de las barras nativas.
RECT drawScrollTrack(HWND window, HDC dc, bool vertical, const RECT& bounds) {
    SCROLLBARINFO info{};
    info.cbSize = sizeof(info);
    if (!GetScrollBarInfo(window, vertical ? OBJID_VSCROLL : OBJID_HSCROLL, &info) ||
        (info.rgstate[0] & (STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN))) return {};

    RECT bar = info.rcScrollBar;
    POINT pointer{};
    GetCursorPos(&pointer);
    const bool hover = PtInRect(&bar, pointer) != FALSE;
    OffsetRect(&bar, -bounds.left, -bounds.top);
    const int length = vertical ? bar.bottom - bar.top : bar.right - bar.left;
    const int width = vertical ? bar.right - bar.left : bar.bottom - bar.top;
    if (length <= 0 || width <= 0) return {};
    const int arrow = std::clamp(static_cast<int>(info.dxyLineButton), 0, length / 2);
    const int inset = std::max(1, width / (hover ? 5 : 4));
    auto point = [&](int along, int across) -> POINT {
        return vertical ? POINT{bar.left + across, bar.top + along}
                        : POINT{bar.left + along, bar.top + across};
    };

    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(NULL_PEN));
    SetDCBrushColor(dc, RGB(12, 26, 37));
    FillRect(dc, &bar, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    if (info.xyThumbBottom > info.xyThumbTop) {
        const POINT start = point(std::max<int>(arrow, info.xyThumbTop), inset);
        const POINT end = point(std::min<int>(length - arrow, info.xyThumbBottom), width - inset);
        const int radius = std::max(2, width - 2 * inset);
        SetDCBrushColor(dc, hover ? RGB(82, 201, 160) : RGB(81, 117, 137));
        RoundRect(dc, start.x, start.y, end.x, end.y, radius, radius);
    }

    if (arrow >= 6) {
        const int r = std::max(2, std::min(arrow, width) / 5);
        const int mid = width / 2;
        for (int sign : {-1, 1}) {
            const int center = sign < 0 ? arrow / 2 : length - arrow / 2;
            const bool disabled = (info.rgstate[sign < 0 ? 1 : 5] & STATE_SYSTEM_UNAVAILABLE) != 0;
            SetDCBrushColor(dc, disabled ? RGB(55, 80, 94) : RGB(161, 191, 203));
            POINT points[] = {point(center + sign * r, mid),
                              point(center - sign * r, mid - r),
                              point(center - sign * r, mid + r)};
            Polygon(dc, points, 3);
        }
    }
    return bar;
}

void paintScrollbars(HWND window, HDC supplied) {
    const auto styles = GetWindowLongPtrW(window, GWL_STYLE);
    if (!(styles & (WS_VSCROLL | WS_HSCROLL)) || !IsWindowVisible(window)) return;
    RECT bounds{};
    if (!GetWindowRect(window, &bounds)) return;
    HDC dc = supplied ? supplied : GetWindowDC(window);
    if (!dc) return;
    const int saved = SaveDC(dc);
    if (saved) {
        const RECT vertical = styles & WS_VSCROLL ? drawScrollTrack(window, dc, true, bounds) : RECT{};
        const RECT horizontal = styles & WS_HSCROLL ? drawScrollTrack(window, dc, false, bounds) : RECT{};
        if (!IsRectEmpty(&vertical) && !IsRectEmpty(&horizontal)) {
            RECT corner{vertical.left, horizontal.top, vertical.right, horizontal.bottom};
            SetDCBrushColor(dc, RGB(12, 26, 37));
            FillRect(dc, &corner, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }
        RestoreDC(dc, saved);
    }
    if (!supplied) ReleaseDC(window, dc);
}

LRESULT CALLBACK scrollControlProc(HWND window, UINT message, WPARAM wp, LPARAM lp,
                                   UINT_PTR id, DWORD_PTR data) {
    auto* state = reinterpret_cast<AppState*>(data);
    const bool table = state && (window == state->tableList || window == state->squadList ||
                                 window == state->transferList);
    if (table && message == WM_NOTIFY && lp && isCareerPage(state->currentPage)) {
        auto* note = reinterpret_cast<LPNMHDR>(lp);
        if (note->code == NM_CUSTOMDRAW && note->hwndFrom == ListView_GetHeader(window)) {
            return handleListCustomDraw(*state, note);
        }
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, scrollControlProc, id);
        return DefSubclassProc(window, message, wp, lp);
    }

    const LRESULT result = DefSubclassProc(window, message, wp, lp);
    if (table && (message == WM_HSCROLL || message == WM_VSCROLL || message == WM_MOUSEWHEEL) &&
        usesClubPageStyle(state->currentPage)) {
        pinTableHeader(window, state->layout.scrollViewport.top, state->window);
    }
    switch (message) {
        case WM_NCMOUSEMOVE:
            if (wp == HTVSCROLL || wp == HTHSCROLL) {
                TRACKMOUSEEVENT track{sizeof(track), TME_NONCLIENT | TME_LEAVE, window, 0};
                TrackMouseEvent(&track);
                paintScrollbars(window, nullptr);
            }
            break;
        case WM_PAINT:
        case WM_NCPAINT:
        case WM_NCMOUSELEAVE:
        case WM_NCLBUTTONDOWN:
        case WM_VSCROLL:
        case WM_HSCROLL:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
        case WM_KEYUP:
            paintScrollbars(window, nullptr);
            break;
        case WM_PRINT:
            if (lp & PRF_NONCLIENT) paintScrollbars(window, reinterpret_cast<HDC>(wp));
            break;
    }
    return result;
}

}  // namespace

void dialogs::styleScrollbar(HWND control) {
    SetWindowSubclass(control, scrollControlProc, 1, 0);
}

void installScrollStyles(AppState& state) {
    for (HWND window : {state.window, state.tableList, state.squadList, state.transferList,
                        state.summaryEdit, state.detailEdit, state.newsList}) {
        if (window) SetWindowSubclass(window, scrollControlProc, 1, reinterpret_cast<DWORD_PTR>(&state));
    }
}

void pinTableHeader(HWND list, int viewportTop, HWND parent) {
    if (!list || !parent) return;
    HWND heading = ListView_GetHeader(list);
    if (!heading) return;
    RECT client{};
    GetClientRect(list, &client);
    const RECT current = childRectOnParent(heading, list);
    const int height = current.bottom - current.top;
    if (height <= 0) return;

    // Mover el encabezado real mantiene el orden y los anchos de las columnas.
    // Su posicion horizontal sigue bajo el control de la lista.
    POINT top{0, viewportTop};
    MapWindowPoints(parent, list, &top, 1);
    const LONG y = viewportTop <= 0 || top.y >= client.bottom ? 0 :
        std::clamp(top.y, 0L, std::max(0L, client.bottom - height));
    if (y != current.top) {
        SetWindowPos(heading, nullptr, current.left, y, 0, 0,
                     SWP_NOZORDER | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOREDRAW);
        InvalidateRect(heading, nullptr, FALSE);
    }
}

static LRESULT drawYouthRow(const AppState& state, const NMLVCUSTOMDRAW& draw) {
    const int row = static_cast<int>(draw.nmcd.dwItemSpec);
    const auto& rows = state.currentModel.secondary.rows;
    const HWND list = state.squadList;
    const HWND heading = ListView_GetHeader(list);
    RECT bounds{};
    if (!heading || row < 0 || static_cast<size_t>(row) >= rows.size() ||
        !ListView_GetItemRect(list, row, &bounds, LVIR_BOUNDS)) return CDRF_DODEFAULT;
    const bool selected = (ListView_GetItemState(list, row, LVIS_SELECTED) & LVIS_SELECTED) != 0;
    const HDC dc = draw.nmcd.hdc;
    const int saved = SaveDC(dc);
    if (!saved) return CDRF_DODEFAULT;
    SetDCBrushColor(dc, selected ? RGB(17, 83, 74) : row % 2 ? RGB(17, 35, 47) : kThemeInput);
    FillRect(dc, &bounds, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    if (selected) {
        RECT marker = bounds;
        marker.right = marker.left + scaleByDpi(state, 3);
        SetDCBrushColor(dc, RGB(89, 224, 177));
        FillRect(dc, &marker, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, state.font);
    const auto& cells = rows[row];
    for (size_t col = 0; col < cells.size(); ++col) {
        RECT r{};
        if (!Header_GetItemRect(heading, static_cast<int>(col), &r)) continue;
        MapWindowPoints(heading, list, reinterpret_cast<POINT*>(&r), 2);
        r.top = bounds.top;
        r.bottom = bounds.bottom;
        if (!col) r.left += scaleByDpi(state, 8);
        const auto& value = cells[col];
        COLORREF color = kThemeText;
        if (col == 4) color = RGB(255, 211, 110);
        if (col == 5 || col == 6) {
            if (value == "—") color = kThemeMuted;
            else if (!value.empty() && value.front() == '+') color = RGB(89, 224, 177);
            else if (!value.empty() && value.front() == '-') color = RGB(255, 153, 143);
        }
        SetTextColor(dc, color);
        DrawTextW(dc, utf8ToWide(value).c_str(), -1, &r, (col ? DT_CENTER : DT_LEFT) |
                  DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    RestoreDC(dc, saved);
    return CDRF_SKIPDEFAULT;
}

LRESULT handleListCustomDraw(AppState& state, LPNMHDR header) {
    if (header->code != NM_CUSTOMDRAW)
{
    return CDRF_DODEFAULT;
}
    HWND tableHeader = state.tableList ? ListView_GetHeader(state.tableList) : nullptr;
    HWND squadHeader = state.squadList ? ListView_GetHeader(state.squadList) : nullptr;
    HWND transferHeader = state.transferList ? ListView_GetHeader(state.transferList) : nullptr;

    if (header->hwndFrom == tableHeader || header->hwndFrom == squadHeader || header->hwndFrom == transferHeader) {
        NMCUSTOMDRAW* draw = reinterpret_cast<NMCUSTOMDRAW*>(header);
        if (draw->dwDrawStage == CDDS_PREPAINT) {
            RECT client{};
            if (!GetClientRect(header->hwndFrom, &client)) {
                return CDRF_DODEFAULT;
            }
            HBRUSH backgroundBrush = CreateSolidBrush(RGB(21, 35, 46));
            if (!backgroundBrush) {
                return CDRF_DODEFAULT;
            }
            FillRect(draw->hdc, &client, backgroundBrush);
            DeleteObject(backgroundBrush);
            return CDRF_NOTIFYITEMDRAW;
        }
        if (draw->dwDrawStage == CDDS_ITEMPREPAINT) {
            int item = static_cast<int>(draw->dwItemSpec);
            RECT rect{};
            if (!Header_GetItemRect(header->hwndFrom, item, &rect)) {
                return CDRF_DODEFAULT;
            }
            const int saved = SaveDC(draw->hdc);
            if (saved == 0) {
                return CDRF_DODEFAULT;
            }
            HBRUSH fillBrush = CreateSolidBrush(RGB(21, 35, 46));
            if (!fillBrush) {
                RestoreDC(draw->hdc, saved);
                return CDRF_DODEFAULT;
            }
            FillRect(draw->hdc, &rect, fillBrush);
            DeleteObject(fillBrush);

            RECT separatorRect{rect.left, rect.bottom - 1, rect.right, rect.bottom};
            HBRUSH separatorBrush = CreateSolidBrush(RGB(56, 79, 96));
            if (separatorBrush) {
                FillRect(draw->hdc, &separatorRect, separatorBrush);
                DeleteObject(separatorBrush);
            }

            wchar_t buffer[160]{};
            HDITEMW itemData{};
            itemData.mask = HDI_TEXT;
            itemData.pszText = buffer;
            itemData.cchTextMax = static_cast<int>(sizeof(buffer) / sizeof(buffer[0]));
            if (!SendMessageW(header->hwndFrom,
                              HDM_GETITEMW,
                              static_cast<WPARAM>(item),
                              reinterpret_cast<LPARAM>(&itemData))) {
                RestoreDC(draw->hdc, saved);
                return CDRF_SKIPDEFAULT;
            }

            RECT textRect = rect;

            // FOOTBALLITO_DASHBOARD_TEXT_SPACING_223
            const bool compactPositionHeader =
                (state.currentPage == GuiPage::Dashboard || state.currentPage == GuiPage::League) &&
                header->hwndFrom == ListView_GetHeader(state.tableList) &&
                item == 0;

            // FOOTBALLITO_TACTICS_COMPACT_HEADERS_275
            // Reducir margenes solo en Hab y Fisico de Convocatoria.
            // Mantener intactos los anchos y los datos de la tabla.
            const bool compactTacticsHeader =
                state.currentPage == GuiPage::Tactics &&
                state.squadList &&
                header->hwndFrom == ListView_GetHeader(state.squadList) &&
                (item == 4 || item == 7);

            const bool narrow = compactPositionHeader || compactTacticsHeader ||
                                rect.right - rect.left < scaleByDpi(state, 55);
            const bool youthStat = state.currentPage == GuiPage::Youth && header->hwndFrom == squadHeader && item > 0;
            textRect.left += youthStat ? 0 : narrow ? 2 : 10;
            textRect.right -= youthStat ? 0 : narrow ? 2 : 8;

            SetBkMode(draw->hdc, TRANSPARENT);
            SetTextColor(draw->hdc, RGB(232, 238, 242));
            HGDIOBJ oldFont = SelectObject(draw->hdc, state.font ? state.font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
            DrawTextW(draw->hdc, buffer, -1, &textRect, (youthStat ? DT_CENTER : DT_LEFT) |
                      DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            SelectObject(draw->hdc, oldFont);
            RestoreDC(draw->hdc, saved);
            return CDRF_SKIPDEFAULT;
        }
        return CDRF_DODEFAULT;
    }

    if (header->idFrom != IDC_TABLE_LIST && header->idFrom != IDC_SQUAD_LIST && header->idFrom != IDC_TRANSFER_LIST) {
        return CDRF_DODEFAULT;
    }

    auto* draw = reinterpret_cast<NMLVCUSTOMDRAW*>(header);
    if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) {
        return CDRF_NOTIFYITEMDRAW;
    }
    // FOOTBALLITO_DASHBOARD_POSITION_FINAL_PAINT_229
    // Cubrir la franja nativa de iconos y centrar la posicion.
    // Solo se aplica a la clasificacion de Inicio.
    if (draw->nmcd.dwDrawStage == CDDS_ITEMPOSTPAINT &&
        state.currentPage == GuiPage::Dashboard &&
        header->hwndFrom == state.tableList &&
        titleMatches(state.currentModel.primary.title, "LeagueTableView")) {

        const int row = static_cast<int>(draw->nmcd.dwItemSpec);

        RECT rowRect{};
        RECT columnRect{};
        RECT viewport{};

        HWND heading = ListView_GetHeader(state.tableList);

        if (heading &&
            ListView_GetItemRect(
                state.tableList, row, &rowRect, LVIR_BOUNDS) &&
            Header_GetItemRect(heading, 0, &columnRect) &&
            GetClientRect(state.tableList, &viewport)) {

            RECT cell{
                columnRect.left,
                rowRect.top,
                columnRect.right,
                rowRect.bottom
            };

            RECT clipped{};

            if (IntersectRect(&clipped, &cell, &viewport)) {

                HDC hdc = draw->nmcd.hdc;
                const int saved = SaveDC(hdc);

                if (saved > 0) {
                    IntersectClipRect(
                        hdc,
                        clipped.left,
                        clipped.top,
                        clipped.right,
                        clipped.bottom
                    );

                    RECT paint = cell;
                    paint.right -= 1;
                    paint.bottom -= 1;

                    const bool selected =
                        (ListView_GetItemState(
                            state.tableList, row, LVIS_SELECTED) &
                         LVIS_SELECTED) != 0;

                    const COLORREF background = selected
                        ? kThemeSelection
                        : draw->clrTextBk;

                    HBRUSH brush = CreateSolidBrush(background);

                    if (brush) {
                        FillRect(hdc, &paint, brush);
                        DeleteObject(brush);
                    }

                    const std::wstring position = utf8ToWide(
                        listViewText(state.tableList, row, 0)
                    );

                    RECT textRect = paint;
                    textRect.left += scaleByDpi(state, 2);
                    textRect.right -= scaleByDpi(state, 2);

                    const int oldBk = SetBkMode(hdc, TRANSPARENT);

                    const COLORREF oldText = SetTextColor(
                        hdc,
                        selected
                            ? RGB(255, 255, 255)
                            : draw->clrText
                    );

                    HGDIOBJ oldFont = SelectObject(
                        hdc,
                        state.font
                            ? state.font
                            : static_cast<HFONT>(
                                GetStockObject(DEFAULT_GUI_FONT))
                    );

                    DrawTextW(
                        hdc,
                        position.c_str(),
                        -1,
                        &textRect,
                        DT_CENTER |
                        DT_VCENTER |
                        DT_SINGLELINE |
                        DT_NOPREFIX
                    );

                    SelectObject(hdc, oldFont);
                    SetTextColor(hdc, oldText);
                    SetBkMode(hdc, oldBk);

                    RestoreDC(hdc, saved);
                }
            }
        }

        return CDRF_DODEFAULT;
    }

    // FOOTBALLITO_1454Q14H24_FILL_CALENDAR_GUTTER
    // La columna Fecha sigue con dibujo nativo. Se colorea solo la franja reservada.
    if (draw->nmcd.dwDrawStage == CDDS_ITEMPOSTPAINT &&
        header->hwndFrom == state.tableList &&
        state.currentPage == GuiPage::Calendar &&
        state.currentModel.primary.title == "FixtureListView") {
        const int rowIndexQ14H24 = static_cast<int>(draw->nmcd.dwItemSpec);
        RECT rowRectQ14H24{};
        RECT headingQ14H24{};
        RECT viewportQ14H24{};
        HWND headingControlQ14H24 = ListView_GetHeader(header->hwndFrom);
        if (headingControlQ14H24 &&
            ListView_GetItemRect(header->hwndFrom, rowIndexQ14H24, &rowRectQ14H24, LVIR_BOUNDS) &&
            Header_GetItemRect(headingControlQ14H24, 0, &headingQ14H24) &&
            GetClientRect(header->hwndFrom, &viewportQ14H24)) {
            int iconWidthQ14H24 = 0;
            int iconHeightQ14H24 = 0;
            HIMAGELIST imagesQ14H24 = ListView_GetImageList(header->hwndFrom, LVSIL_SMALL);
            if (imagesQ14H24) {
                ImageList_GetIconSize(imagesQ14H24, &iconWidthQ14H24, &iconHeightQ14H24);
            }
            const int gutterWidthQ14H24 = std::max(
                scaleByDpi(state, 24), iconWidthQ14H24 + scaleByDpi(state, 8));
            // FOOTBALLITO_1454Q14H29B_LIMIT_GUTTER_TO_NATIVE_LABEL
            // No pintar despues del texto nativo: LVIR_LABEL marca el inicio de su zona.
            RECT labelRectQ14H29{};
            const bool hasLabelQ14H29 = ListView_GetItemRect(
                header->hwndFrom, rowIndexQ14H24, &labelRectQ14H29, LVIR_LABEL) != FALSE;
            const int gutterRightQ14H29 = hasLabelQ14H29
                ? std::min(headingQ14H24.right,
                    std::min(headingQ14H24.left + gutterWidthQ14H24,
                             labelRectQ14H29.left - scaleByDpi(state, 2)))
                : headingQ14H24.left;
            RECT gutterQ14H24{
                headingQ14H24.left + 1, rowRectQ14H24.top + 1,
                std::max(headingQ14H24.left, static_cast<LONG>(gutterRightQ14H29)),
                rowRectQ14H24.bottom - 1};
            RECT clippedQ14H24{};
            if (IntersectRect(&clippedQ14H24, &gutterQ14H24, &viewportQ14H24)) {
                // FOOTBALLITO_1454Q14H41_SELECTED_NATIVE_GUTTER_COLOR
                // Windows pinta la fila seleccionada con COLOR_HIGHLIGHT,
                // pero clrTextBk en POSTPAINT puede conservar el fondo normal.
                const bool selectedGutterQ14H41 =
                    (ListView_GetItemState(header->hwndFrom, rowIndexQ14H24, LVIS_SELECTED)
                     & LVIS_SELECTED) != 0;
                const COLORREF rowColorQ14H24 = selectedGutterQ14H41
                    ? GetSysColor(COLOR_HIGHLIGHT)
                    : draw->clrTextBk;
                HBRUSH gutterBrushQ14H24 = CreateSolidBrush(rowColorQ14H24);
                if (gutterBrushQ14H24) {
                    const int savedDcQ14H24 = SaveDC(draw->nmcd.hdc);
                    if (savedDcQ14H24 > 0) {
                        IntersectClipRect(draw->nmcd.hdc,
                            viewportQ14H24.left, viewportQ14H24.top,
                            viewportQ14H24.right, viewportQ14H24.bottom);
                        FillRect(draw->nmcd.hdc, &clippedQ14H24, gutterBrushQ14H24);
                        RestoreDC(draw->nmcd.hdc, savedDcQ14H24);
                    }
                    DeleteObject(gutterBrushQ14H24);
                }
            }
        }
        return CDRF_DODEFAULT;
    }
    if (draw->nmcd.dwDrawStage == (CDDS_ITEMPREPAINT | CDDS_SUBITEM)) {
        // FOOTBALLITO_COMPACT_FIRST_COLUMN_1454K23
        // Quitar el hueco del icono solo en columnas sin escudos.
        const bool compactPosition =
            header->hwndFrom == state.tableList &&
            state.currentModel.primary.title == "LeagueTableView" &&
            draw->iSubItem == 0;

        // FOOTBALLITO_COMPACT_ALL_FIRST_COLUMNS_1454K25
        // FOOTBALLITO_1454Q14H20_AB_DEFAULT_CALENDAR
        // PRUEBA A/B: Win32 dibuja Fecha solo en FixtureListView.
        // Reversible; no cambiar la logica de otras tablas.
        const bool calendarNativeDateQ14H20 =
            draw->iSubItem == 0 &&
            header->hwndFrom == state.tableList &&
            state.currentPage == GuiPage::Calendar &&
            state.currentModel.primary.title == "FixtureListView";
        // FOOTBALLITO_DASHBOARD_POSITION_NATIVE_227B
        // En Inicio, la posicion la dibuja Windows una sola vez.
        // Se mantiene el dibujo personalizado en las demas vistas.
        const bool nativeDashboardPosition =
            state.currentPage == GuiPage::Dashboard &&
            header->hwndFrom == state.tableList &&
            state.currentModel.primary.title == "LeagueTableView" &&
            draw->iSubItem == 0;

        const bool compactFirstColumn =
            draw->iSubItem == 0 &&
            !calendarNativeDateQ14H20 &&
            !nativeDashboardPosition;

        if (compactFirstColumn) {
            const int rowIndex =
                static_cast<int>(draw->nmcd.dwItemSpec);

            RECT rowRect{};
            RECT headerRect{};
            HWND columnHeader =
                ListView_GetHeader(header->hwndFrom);

            if (ListView_GetItemRect(
                    header->hwndFrom,
                    rowIndex,
                    &rowRect,
                    LVIR_BOUNDS) &&
                columnHeader &&
                Header_GetItemRect(columnHeader, 0, &headerRect)) {

                RECT cellRect{
                    headerRect.left,
                    rowRect.top,
                    headerRect.right,
                    rowRect.bottom
                };

                if (cellRect.right > cellRect.left + 3 &&
                    cellRect.bottom > cellRect.top + 3) {

                    // Conservar los bordes de la cuadricula.
                    RECT paintRect = cellRect;
                    paintRect.right -= 1;
                    paintRect.bottom -= 1;

                    HDC hdc = draw->nmcd.hdc;
                    // FOOTBALLITO_1454Q14H16_CLIP_CUSTOMDRAW_FIRST
                    const int savedDcQ14H16 = SaveDC(hdc);
                    if (savedDcQ14H16 > 0) {
                        RECT viewportQ14H16{};
                        GetClientRect(header->hwndFrom, &viewportQ14H16);
                        IntersectClipRect(
                            hdc,
                            std::max(paintRect.left, viewportQ14H16.left),
                            std::max(paintRect.top, viewportQ14H16.top),
                            std::min(paintRect.right, viewportQ14H16.right),
                            std::min(paintRect.bottom, viewportQ14H16.bottom));
                    }
                    HBRUSH brush =
                        CreateSolidBrush(draw->clrTextBk);

                    FillRect(hdc, &paintRect, brush);
                    DeleteObject(brush);

                    RECT textRect = paintRect;
                    textRect.left += scaleByDpi(
                        state, compactPosition ? 2 : 6);
                    textRect.right -= scaleByDpi(state, 2);

                    const std::wstring value = utf8ToWide(
                        listViewText(
                            header->hwndFrom, rowIndex, 0));

                    const int oldBkMode =
                        SetBkMode(hdc, TRANSPARENT);

                    const COLORREF oldTextColor =
                        SetTextColor(hdc, draw->clrText);

                    HGDIOBJ oldFont = SelectObject(
                        hdc,
                        state.font
                            ? state.font
                            : static_cast<HFONT>(
                                  GetStockObject(DEFAULT_GUI_FONT)));

                    const UINT format =
                        DT_VCENTER |
                        DT_SINGLELINE |
                        DT_END_ELLIPSIS |
                        DT_NOPREFIX |
                        (compactPosition ? DT_CENTER : DT_LEFT);

                    DrawTextW(
                        hdc,
                        value.c_str(),
                        -1,
                        &textRect,
                        format);

                    SelectObject(hdc, oldFont);
                    SetTextColor(hdc, oldTextColor);
                    SetBkMode(hdc, oldBkMode);
                    if (savedDcQ14H16 > 0) RestoreDC(hdc, savedDcQ14H16);

                    return CDRF_SKIPDEFAULT;
                }
            }
        }

        if (header->hwndFrom == state.transferList &&
            state.currentPage == GuiPage::Dashboard &&
            state.currentModel.footer.title == "ActionCuePanel" &&
            draw->iSubItem == 3) {

            const int row = static_cast<int>(draw->nmcd.dwItemSpec);
            RECT cellRect{};

            if (ListView_GetSubItemRect(
                    state.transferList, row, 3, LVIR_BOUNDS, &cellRect)) {

                HDC hdc = draw->nmcd.hdc;

                const bool selected =
                    (ListView_GetItemState(
                        state.transferList, row, LVIS_SELECTED) &
                     LVIS_SELECTED) != 0;

                const COLORREF bg = selected
                    ? kThemeSelection
                    : RGB(64, 91, 109);

                HBRUSH brush = CreateSolidBrush(bg);
                FillRect(hdc, &cellRect, brush);
                DeleteObject(brush);

                RECT textRect = cellRect;
                textRect.left += scaleByDpi(state, 6);
                textRect.right -= scaleByDpi(state, 5);
                textRect.top += scaleByDpi(state, 1);
                textRect.bottom -= scaleByDpi(state, 1);

                const std::wstring reason = utf8ToWide(
                    listViewText(state.transferList, row, 3));

                HGDIOBJ oldFont = SelectObject(
                    hdc,
                    state.font
                        ? state.font
                        : static_cast<HFONT>(
                              GetStockObject(DEFAULT_GUI_FONT)));

                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(
                    hdc,
                    selected ? RGB(255, 255, 255) : kThemeText);

                DrawTextW(
                    hdc,
                    reason.c_str(),
                    -1,
                    &textRect,
                    DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX
                );

                SelectObject(hdc, oldFont);
                return CDRF_SKIPDEFAULT;
            }
        }

        return drawTeamLogoSubItem(state, draw, header->hwndFrom);
    }
    if (draw->nmcd.dwDrawStage != CDDS_ITEMPREPAINT) {
        return CDRF_DODEFAULT;
    }

    int row = static_cast<int>(draw->nmcd.dwItemSpec);
    COLORREF bg = (row % 2 == 0) ? kThemeInput : RGB(14, 24, 33);
    COLORREF text = kThemeText;

    if (header->idFrom == IDC_TABLE_LIST) {
        std::string first = listViewText(state.tableList, row, 0);
        std::string second = listViewText(state.tableList, row, 1);
        if (titleMatches(state.currentModel.primary.title, "LeagueTableView")) {
            int totalRows = ListView_GetItemCount(state.tableList);
            int position = std::atoi(first.c_str());
            int relegationSlots = state.career.activeDivision == "primera b" ? 1 : 2;
            int relegationStart = std::max(1, totalRows - relegationSlots + 1);
            int continentalSpots = std::max(1, totalRows / 4);
            if (second.find('*') != std::string::npos) {
                bg = RGB(24, 71, 54);
                text = RGB(242, 252, 247);
            } else if (position > 0 && position <= continentalSpots) {
                bg = RGB(20, 67, 49);
            } else if (position >= relegationStart) {
                bg = RGB(88, 34, 38);
                text = RGB(255, 237, 237);
            } else if (position > totalRows / 2) {
                bg = RGB(79, 64, 20);
            }
        } else if (second.find('*') != std::string::npos) {
            bg = RGB(22, 66, 51);
        } else if (first == "1" || row == 0) {
            bg = RGB(58, 48, 17);
            text = RGB(255, 244, 208);
        }
    } else if (header->idFrom == IDC_SQUAD_LIST) {
        if (state.currentPage == GuiPage::Youth) return drawYouthRow(state, *draw);
        if (titleMatches(
                state.currentModel.secondary.title,
                "LineupSelectionPanel")) {

            const std::string callStatus =
                listViewText(state.squadList, row, 1);

            const std::string playerState =
                listViewText(
                    state.squadList,
                    row,
                    std::max(
                        0,
                        Header_GetItemCount(
                            ListView_GetHeader(
                                state.squadList)) - 1));

            if (callStatus.find("NO DISP.") != std::string::npos ||
                playerState.find("Les") != std::string::npos ||
                playerState.find("Susp") != std::string::npos) {

                bg = RGB(82, 34, 36);
                text = RGB(255, 237, 237);

            } else if (callStatus.find("TITULAR") != std::string::npos) {

                bg = RGB(19, 62, 47);
                text = RGB(235, 248, 241);

            } else if (callStatus.find("SUPLENTE") != std::string::npos) {

                bg = RGB(73, 61, 24);
                text = RGB(255, 244, 208);

            } else {

                bg = row % 2 == 0
                    ? kThemeInput
                    : RGB(14, 24, 33);
                text = kThemeMuted;
            }

        } else if (titleMatches(state.currentModel.secondary.title, "TeamStatusPanel")) {
            std::string indicator = listViewText(state.squadList, row, 0);
            std::string level = listViewText(state.squadList, row, 1);
            if (indicator == "Siguiente accion" && level == "Recuperar") {
                bg = RGB(88, 34, 38);
                text = RGB(255, 237, 237);
            } else if (indicator == "Siguiente accion" && level == "Rotar") {
                bg = RGB(84, 68, 24);
                text = RGB(255, 244, 208);
            } else if (indicator == "Siguiente accion" && level == "Mantener") {
                bg = RGB(21, 69, 52);
                text = RGB(235, 248, 241);
            } else if (level == "Alta" && row >= 2) {
                bg = RGB(88, 34, 38);
                text = RGB(255, 237, 237);
            } else if (level == "Alta") {
                bg = RGB(21, 69, 52);
            } else if (level == "Media") {
                bg = RGB(84, 68, 24);
            } else if (level == "Baja" && row <= 1) {
                bg = RGB(88, 34, 38);
                text = RGB(255, 237, 237);
            } else if (level == "Baja") {
                bg = RGB(21, 69, 52);
            } else if (level == "Sin datos") {
                bg = RGB(33, 45, 56);
            }
        } else {
            std::string fitness = listViewText(state.squadList, row, 7);
            std::string morale = listViewText(state.squadList, row, 5);
            std::string status = listViewText(state.squadList, row, std::max(0, Header_GetItemCount(ListView_GetHeader(state.squadList)) - 1));
            int fitnessValue = fitness.empty() ? 80 : std::atoi(fitness.c_str());
            int moraleValue = morale.empty() ? 60 : std::atoi(morale.c_str());
            if (status.find("Les") != std::string::npos) {
                bg = RGB(82, 34, 36);
            } else if (fitnessValue < 62 || moraleValue < 45) {
                bg = RGB(82, 62, 20);
            } else if (fitnessValue >= 85 && moraleValue >= 65) {
                bg = RGB(19, 62, 47);
            }
        }
    } else if (header->idFrom == IDC_TRANSFER_LIST) {
        if (titleMatches(state.currentModel.footer.title, "InjuryListWidget")) {
            std::string issueType = listViewText(state.transferList, row, 1);
            std::string note = listViewText(state.transferList, row, 4);
            if (issueType == "-" && note.find("Plantilla completa") != std::string::npos) {
                bg = RGB(21, 69, 52);
            } else if (issueType.find("Fatiga") != std::string::npos) {
                bg = RGB(84, 68, 24);
            } else {
                bg = RGB(88, 34, 38);
                text = RGB(255, 237, 237);
            }
        } else {
            std::string type = listViewText(state.transferList, row, 0);
            if (type.find("Mercado") != std::string::npos || type.find("Objetivo") != std::string::npos) {
                bg = RGB(19, 61, 47);
            } else if (type.find("Contrato") != std::string::npos || type.find("Precontrato") != std::string::npos) {
                bg = RGB(66, 50, 19);
            } else if (type.find("Salida") != std::string::npos) {
                bg = RGB(78, 33, 35);
            } else if (type.find("Prestamo") != std::string::npos) {
                bg = RGB(24, 42, 64);
            }
        }
    }

    if ((draw->nmcd.uItemState & CDIS_SELECTED) != 0) {
        bg = kThemeSelection;
        text = RGB(255, 255, 255);
    }

    draw->clrText = text;
    draw->clrTextBk = bg;
    const bool calendarGutterPostpaintQ14H24 =
        header->hwndFrom == state.tableList &&
        state.currentPage == GuiPage::Calendar &&
        state.currentModel.primary.title == "FixtureListView";
    return CDRF_NEWFONT | CDRF_NOTIFYSUBITEMDRAW |
        ((calendarGutterPostpaintQ14H24 ||
          (state.currentPage == GuiPage::Dashboard &&
           header->hwndFrom == state.tableList &&
           titleMatches(state.currentModel.primary.title, "LeagueTableView")))
             ? CDRF_NOTIFYPOSTPAINT : 0);
}

}  // namespace gui_win32

#endif
