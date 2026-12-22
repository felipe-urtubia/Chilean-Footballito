#include "gui/gui.h"
#include "footballito_match_playback_1454q14d4.h"
#include "gui/gui_audio.h"
#include "gui/gui_internal.h"
#include "gui/gui_dialogs.h"
#include "ui/global_search.h"
#include <algorithm>
#include <cstring>
#include <commctrl.h>

#ifdef _WIN32

namespace gui_win32 {

constexpr UINT_PTR kWheelTimer = 0x4D33;

void stopWheelScroll(AppState& state) {
    if (state.wheelScroll.active) {
        KillTimer(state.window, kWheelTimer);
        state.wheelScroll.active = false;
    }
}

namespace {

void releasePaintBuffer(AppState& state) {
    if (state.paintDC) DeleteDC(state.paintDC);
    if (state.paintBitmap) DeleteObject(state.paintBitmap);
    state.paintDC = nullptr;
    state.paintBitmap = nullptr;
    state.paintSize = {};
}

HDC windowPaintBuffer(AppState& state, HDC target) {
    RECT client{};
    GetClientRect(state.window, &client);
    if (client.right <= 0 || client.bottom <= 0) return nullptr;
    if (state.paintDC && state.paintSize.cx == client.right &&
        state.paintSize.cy == client.bottom) return state.paintDC;

    releasePaintBuffer(state);
    state.paintDC = CreateCompatibleDC(target);
    state.paintBitmap = CreateCompatibleBitmap(target, client.right, client.bottom);
    if (!state.paintDC || !state.paintBitmap || !SelectObject(state.paintDC, state.paintBitmap)) {
        releasePaintBuffer(state);
        return nullptr;
    }
    state.paintSize = {client.right, client.bottom};
    return state.paintDC;
}


using SetProcessDpiAwarenessContextFn = BOOL(WINAPI*)(HANDLE);
using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
using SetProcessDpiAwareFn = BOOL(WINAPI*)();

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

void enableHighDpiSupport() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");

    if (!user32) {
        return;
    }

    FARPROC proc = GetProcAddress(user32, "SetProcessDpiAwarenessContext");

    SetProcessDpiAwarenessContextFn setDpiContext = nullptr;

    if (proc) {
        setDpiContext = reinterpret_cast<SetProcessDpiAwarenessContextFn>(reinterpret_cast<void*>(proc));
    }

    if (setDpiContext) {
        if (setDpiContext(reinterpret_cast<HANDLE>(-4))) {
            return;
        }
    }


    proc = GetProcAddress(user32, "SetProcessDPIAware");

    SetProcessDpiAwareFn setDpiAware = nullptr;

    if (proc) {
        setDpiAware = reinterpret_cast<SetProcessDpiAwareFn>(reinterpret_cast<void*>(proc));
    }

    if (setDpiAware) {
        setDpiAware();
    }
}


UINT queryWindowDpi(HWND hwnd) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");

    if (user32) {

        FARPROC proc = GetProcAddress(user32, "GetDpiForWindow");

        GetDpiForWindowFn getDpiForWindow = nullptr;

        if (proc) {
            getDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(reinterpret_cast<void*>(proc));
        }

        if (getDpiForWindow) {

            UINT dpi = getDpiForWindow(hwnd);

            if (dpi != 0) {
                return dpi;
            }
        }
    }


    HDC hdc = GetDC(hwnd ? hwnd : nullptr);

    UINT dpi = 96;

    if (hdc) {
        dpi = static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX));
        ReleaseDC(hwnd ? hwnd : nullptr, hdc);
    }

    return dpi == 0 ? 96 : dpi;
}

RECT primaryMonitorWorkArea() {
    RECT rect{0, 0, 1600, 900};
    POINT origin{0, 0};
    HMONITOR monitor = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (monitor && GetMonitorInfoW(monitor, &info)) {
        rect = info.rcWork;
    }
    return rect;
}

DisplayMode currentDisplayMode(const AppState& state) {
    if (state.isBorderlessFullscreen) return DisplayMode::BorderlessFullscreen;
    if (state.window && IsZoomed(state.window)) return DisplayMode::MaximizedWindow;
    return DisplayMode::RestoredWindow;
}

std::string displayModeButtonText(const AppState& state) {
    switch (currentDisplayMode(state)) {
        case DisplayMode::RestoredWindow:
            return "Maximizar F11";
        case DisplayMode::MaximizedWindow:
            return "Pantalla F11";
        case DisplayMode::BorderlessFullscreen:
            return "Ventana F11";
    }
    return "Pantalla F11";
}

void syncDisplayModeButton(AppState& state) {
    if (!state.displayModeButton) return;
    setWindowTextUtf8(state.displayModeButton, displayModeButtonText(state));
    InvalidateRect(state.displayModeButton, nullptr, TRUE);
}

bool applyScrollPosition(AppState& state, int target) {
    const int clamped = std::clamp(target, 0, std::max(0, state.maxPageScrollY));
    if (clamped == state.pageScrollY) return false;
    if (state.tacticsPointer.pressed >= 0) cancelTacticsSelection(state);
    state.tacticsPointer.target = -1;
    state.pageScrollY = clamped;
    const bool viewportOnly = isCareerPage(state.currentPage) &&
        !state.simulationProgressActive && !IsRectEmpty(&state.layout.scrollViewport);
    layoutWindow(state, viewportOnly);
    if (viewportOnly) {
        // Los controles se movieron con SWP_NOREDRAW. Completar el paso con sus
        // recortes definitivos antes de procesar la siguiente entrada de la rueda.
        RedrawWindow(state.window, &state.layout.scrollViewport, nullptr,
                     RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE | RDW_UPDATENOW);
    } else {
        RedrawWindow(state.window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_FRAME);
    }
    return true;
}

bool scrollViewportTo(AppState& state, int target) {
    stopWheelScroll(state);
    return applyScrollPosition(state, target);
}

bool scrollViewportBy(AppState& state, int delta) {
    return scrollViewportTo(state, state.pageScrollY + delta);
}

bool scrollWheelBy(AppState& state, int delta) {
    if (!isCareerPage(state.currentPage) || state.simulationProgressActive) {
        return scrollViewportBy(state, delta);
    }
    auto& wheel = state.wheelScroll;
    // Acumular pasos consecutivos y responder al invertir la direccion.
    const bool continuing = wheel.active && ((wheel.target > state.pageScrollY) == (delta > 0));
    const int base = continuing ? wheel.target : state.pageScrollY;
    const int target = std::clamp(base + delta, 0, state.maxPageScrollY);
    // Varias entradas del panel tactil pueden llegar antes del mismo fotograma.
    if (continuing && (target == wheel.target || wheel.from == state.pageScrollY)) {
        wheel.target = target;
        return true;
    }
    if (target == state.pageScrollY) {
        stopWheelScroll(state);
        return false;
    }
    if (!wheel.active) {
        BOOL animate = TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0);
        if (!animate || !SetTimer(state.window, kWheelTimer, 15, nullptr)) {
            return applyScrollPosition(state, target);
        }
    }
    wheel = {state.pageScrollY, target, GetTickCount(), true};
    return true;
}

void advanceWheelScroll(AppState& state) {
    const auto& wheel = state.wheelScroll;
    if (!wheel.active) return;
    constexpr int durationMs = 120;
    const DWORD elapsed = GetTickCount() - wheel.start;
    const int remaining = elapsed >= durationMs ? 0 : durationMs - static_cast<int>(elapsed);
    const int next = wheel.target - MulDiv(wheel.target - wheel.from,
                                           remaining * remaining, durationMs * durationMs);
    if (next == wheel.target) stopWheelScroll(state);
    applyScrollPosition(state, next);
}

int pageScrollStep(const AppState& state) {
    return scaleByDpi(state, 72);
}

int pageScrollJump(const AppState& state) {
    RECT client{};
    GetClientRect(state.window, &client);
    return std::max(scaleByDpi(state, 240), static_cast<int>((client.bottom * 3) / 4));
}

bool restoreWindowedPlacement(AppState& state) {
    if (!state.window) return false;

    if (state.restoreStyle != 0) {
        SetWindowLongPtrW(state.window, GWL_STYLE, static_cast<LONG_PTR>(state.restoreStyle));
        SetWindowLongPtrW(state.window, GWL_EXSTYLE, static_cast<LONG_PTR>(state.restoreExStyle));
    }

    WINDOWPLACEMENT placement = state.restorePlacement;
    placement.length = sizeof(WINDOWPLACEMENT);
    if (placement.rcNormalPosition.left == 0 && placement.rcNormalPosition.right == 0) {
        GetWindowPlacement(state.window, &placement);
    }
    placement.flags = 0;
    placement.showCmd = SW_SHOWNORMAL;
    SetWindowPlacement(state.window, &placement);
    SetWindowPos(state.window,
                 nullptr,
                 0,
                 0,
                 0,
                 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    ShowWindow(state.window, SW_RESTORE);
    state.isBorderlessFullscreen = false;
    syncDisplayModeButton(state);
    return true;
}

bool enterBorderlessFullscreen(AppState& state) {
    if (!state.window) return false;

    state.restoreStyle = static_cast<DWORD>(GetWindowLongPtrW(state.window, GWL_STYLE));
    state.restoreExStyle = static_cast<DWORD>(GetWindowLongPtrW(state.window, GWL_EXSTYLE));
    state.restorePlacement.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(state.window, &state.restorePlacement);

    HMONITOR monitor = MonitorFromWindow(state.window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    RECT target = primaryMonitorWorkArea();
    if (monitor && GetMonitorInfoW(monitor, &info)) {
        target = info.rcMonitor;
    }

    SetWindowLongPtrW(state.window,
                      GWL_STYLE,
                      static_cast<LONG_PTR>((state.restoreStyle & ~WS_OVERLAPPEDWINDOW) | WS_POPUP | WS_VISIBLE));
    SetWindowLongPtrW(state.window, GWL_EXSTYLE, static_cast<LONG_PTR>(state.restoreExStyle));
    SetWindowPos(state.window,
                 HWND_TOP,
                 target.left,
                 target.top,
                 target.right - target.left,
                 target.bottom - target.top,
                 SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    state.isBorderlessFullscreen = true;
    syncDisplayModeButton(state);
    return true;
}

void maximizeWindow(AppState& state) {
    if (!state.window) return;
    ShowWindow(state.window, SW_MAXIMIZE);
    state.isBorderlessFullscreen = false;
    syncDisplayModeButton(state);
    setStatus(state, "Ventana maximizada. Usa Pantalla o F11 para pasar al fullscreen sin borde.");
}

const InsightHotspot* hitInsightHotspot(const AppState& state, POINT point) {
    for (const auto& hotspot : state.insightHotspots) {
        if (hotspot.action != InsightAction::None && PtInRect(&hotspot.rect, point)) {
            return &hotspot;
        }
    }
    return nullptr;
}

bool insightActionAllowedDuringAction(InsightAction action) {
    switch (action) {
        case InsightAction::OpenLeague:
        case InsightAction::OpenSquad:
        case InsightAction::OpenBoard:
        case InsightAction::OpenFinanceSummary:
        case InsightAction::OpenFinanceSalaries:
        case InsightAction::OpenFinanceInfrastructure:
        case InsightAction::OpenBoardSummary:
        case InsightAction::OpenBoardObjectives:
        case InsightAction::OpenBoardHistory:
        case InsightAction::None:
            return true;
        case InsightAction::FocusDivision:
        case InsightAction::FocusClub:
        case InsightAction::FocusManager:
        case InsightAction::StartCareer:
        case InsightAction::RefreshMarketPulse:
        case InsightAction::RunScouting:
            return false;
    }
    return false;
}

void executeInsightAction(AppState& state, InsightAction action) {
    if (state.actionInProgress && !insightActionAllowedDuringAction(action)) {
        setStatus(state, "Simulacion en progreso: espera el cierre de la semana para ejecutar esa accion.");
        return;
    }

    switch (action) {
        case InsightAction::FocusDivision:
            SetFocus(state.divisionCombo);
            setStatus(state, "Insight: elige la division para definir el universo de la partida.");
            return;
        case InsightAction::FocusClub:
            SetFocus(state.teamCombo);
            setStatus(state, "Insight: elige el club para fijar proyecto, presupuesto y plantilla inicial.");
            return;
        case InsightAction::FocusManager:
            SetFocus(state.managerEdit);
            setStatus(state, "Insight: escribe el nombre del manager para completar la partida.");
            return;
        case InsightAction::StartCareer:
            startNewCareer(state);
            return;
        case InsightAction::OpenLeague:
            setCurrentPage(state, GuiPage::League, "Grupo actual");
            setStatus(state, "Insight: se abrio la vista de liga para revisar la carrera competitiva.");
            return;
        case InsightAction::OpenSquad:
            setCurrentPage(state, GuiPage::Squad, "Todos");
            setStatus(state, "Insight: se abrio la plantilla para revisar forma, moral y salud.");
            return;
        case InsightAction::OpenBoard:
            setCurrentPage(state, GuiPage::Board, "Resumen");
            setStatus(state, "Insight: se abrio la directiva para revisar confianza y objetivos.");
            return;
        case InsightAction::RefreshMarketPulse:
            runFollowShortlistAction(state);
            return;
        case InsightAction::RunScouting:
            runScoutingAction(state);
            return;
        case InsightAction::OpenFinanceSummary:
            setCurrentPage(state, GuiPage::Finances, "Resumen");
            setStatus(state, "Insight: se abrio el resumen financiero del club.");
            return;
        case InsightAction::OpenFinanceSalaries:
            setCurrentPage(state, GuiPage::Finances, "Salarios");
            setStatus(state, "Insight: se abrio la vista salarial para revisar contratos y masa salarial.");
            return;
        case InsightAction::OpenFinanceInfrastructure:
            setCurrentPage(state, GuiPage::Finances, "Infraestructura");
            setStatus(state, "Insight: se abrio infraestructura para revisar capacidad de crecimiento.");
            return;
        case InsightAction::OpenBoardSummary:
            setCurrentPage(state, GuiPage::Board, "Resumen");
            setStatus(state, "Insight: se abrio el resumen de la directiva.");
            return;
        case InsightAction::OpenBoardObjectives:
            setCurrentPage(state, GuiPage::Board, "Objetivos");
            setStatus(state, "Insight: se abrio el seguimiento de objetivos mensuales.");
            return;
        case InsightAction::OpenBoardHistory:
            setCurrentPage(state, GuiPage::Board, "Historial");
            setStatus(state, "Insight: se abrio el historial para evaluar la presion del cargo.");
            return;
        case InsightAction::None:
            return;
    }
}

std::vector<HWND> activeFrontMenuButtons(const AppState& state) {
    if (state.currentPage == GuiPage::MainMenu) {
        return {
            state.menuPlayButton,
            state.menuContinueButton,
            state.menuLoadButton,
            state.menuSettingsButton,
            state.menuCreditsButton,
            state.menuExitButton
        };
    }
    if (state.currentPage == GuiPage::Settings) {
        return {
            state.menuVolumeButton,
            state.menuDifficultyButton,
            state.menuSpeedButton,
            state.menuSimulationButton,
            state.menuLanguageButton,
            state.menuTextSpeedButton,
            state.menuVisualButton,
            state.menuMusicModeButton,
            state.menuAudioFadeButton,
            state.menuApplySettingsButton,
            state.menuResetSettingsButton,
            state.menuBackButton
        };
    }
    if (state.currentPage == GuiPage::Credits) {
        return {state.menuBackButton};
    }
    if (state.currentPage == GuiPage::Saves) {
        return {
            state.menuLoadButton,
            state.menuDeleteSaveButton,
            state.menuBackButton
        };
    }
    return {};
}

void focusFrontMenuButton(const std::vector<HWND>& buttons, int index) {
    if (buttons.empty()) return;
    const int count = static_cast<int>(buttons.size());
    index = (index % count + count) % count;
    for (int attempts = 0; attempts < count; ++attempts) {
        HWND candidate = buttons[static_cast<size_t>((index + attempts) % count)];
        if (candidate && IsWindowVisible(candidate) && IsWindowEnabled(candidate)) {
            SetFocus(candidate);
            return;
        }
    }
}

bool moveFrontMenuFocus(const AppState& state, int delta) {
    const std::vector<HWND> buttons = activeFrontMenuButtons(state);
    if (buttons.empty()) return false;

    HWND focused = GetFocus();
    int current = 0;
    for (size_t i = 0; i < buttons.size(); ++i) {
        if (buttons[i] == focused) {
            current = static_cast<int>(i);
            break;
        }
    }
    focusFrontMenuButton(buttons, current + delta);
    return true;
}

bool clickFrontMenuButton(HWND button) {
    if (!button || !IsWindowVisible(button) || !IsWindowEnabled(button)) return false;
    SendMessageW(button, BM_CLICK, 0, 0);
    return true;
}

bool commandAllowedDuringAction(int id, int notifyCode) {
    if (isPageButtonId(id)) return true;
    if (id == IDC_FILTER_COMBO && notifyCode == CBN_SELCHANGE) return true;
    if (id == IDC_NEWS_LIST && notifyCode == LBN_SELCHANGE) return true;
    return false;
}

bool handleFrontMenuKey(AppState& state, WPARAM key) {
    if (!isFrontMenuPage(state.currentPage)) return false;

    switch (key) {
        case VK_LEFT:
        case VK_UP:
            return moveFrontMenuFocus(state, -1);
        case VK_RIGHT:
        case VK_DOWN:
        case VK_TAB:
            return moveFrontMenuFocus(state, 1);
        case VK_HOME:
            focusFrontMenuButton(activeFrontMenuButtons(state), 0);
            return true;
        case VK_END: {
            const std::vector<HWND> buttons = activeFrontMenuButtons(state);
            focusFrontMenuButton(buttons, static_cast<int>(buttons.size()) - 1);
            return true;
        }
        case VK_RETURN:
        case VK_SPACE:
            return clickFrontMenuButton(GetFocus());
        case 'T':
            return state.currentPage == GuiPage::MainMenu && clickFrontMenuButton(state.menuContinueButton);
        case 'J':
            return state.currentPage == GuiPage::MainMenu && clickFrontMenuButton(state.menuPlayButton);
        case 'C':
            return state.currentPage == GuiPage::MainMenu && clickFrontMenuButton(state.menuSettingsButton);
        case 'L':
            if (state.currentPage == GuiPage::MainMenu || state.currentPage == GuiPage::Saves) {
                return clickFrontMenuButton(state.menuLoadButton);
            }
            return false;
        case 'R':
            return state.currentPage == GuiPage::MainMenu && clickFrontMenuButton(state.menuCreditsButton);
        case 'X':
            return state.currentPage == GuiPage::MainMenu && clickFrontMenuButton(state.menuExitButton);
        case 'D':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuDifficultyButton);
        case 'S':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuSpeedButton);
        case 'M':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuSimulationButton);
        case 'V':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuVolumeButton);
        case 'I':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuLanguageButton);
        case 'P':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuVisualButton);
        case 'U':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuMusicModeButton);
        case 'F':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuAudioFadeButton);
        case 'A':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuApplySettingsButton);
        case 'O':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuResetSettingsButton);
        case 'B':
            if (state.currentPage == GuiPage::MainMenu || state.currentPage == GuiPage::Saves) {
                return clickFrontMenuButton(state.menuDeleteSaveButton);
            }
            return false;
        case VK_ESCAPE:
            if (state.currentPage == GuiPage::Settings || state.currentPage == GuiPage::Credits || state.currentPage == GuiPage::Saves) {
                return clickFrontMenuButton(state.menuBackButton);
            }
            return false;
        case '1':
            if (state.currentPage == GuiPage::MainMenu) return clickFrontMenuButton(state.menuPlayButton);
            return clickFrontMenuButton(state.menuVolumeButton);
        case '2':
            if (state.currentPage == GuiPage::MainMenu) return clickFrontMenuButton(state.menuContinueButton);
            return clickFrontMenuButton(state.menuDifficultyButton);
        case '3':
            if (state.currentPage == GuiPage::MainMenu) return clickFrontMenuButton(state.menuLoadButton);
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuSpeedButton);
        case '4':
            if (state.currentPage == GuiPage::MainMenu) return clickFrontMenuButton(state.menuSettingsButton);
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuSimulationButton);
        case '5':
            if (state.currentPage == GuiPage::MainMenu) return clickFrontMenuButton(state.menuCreditsButton);
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuLanguageButton);
        case '6':
            if (state.currentPage == GuiPage::MainMenu) return clickFrontMenuButton(state.menuExitButton);
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuTextSpeedButton);
        case '7':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuVisualButton);
        case '8':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuMusicModeButton);
        case '9':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuAudioFadeButton);
        case '0':
            return state.currentPage == GuiPage::Settings && clickFrontMenuButton(state.menuBackButton);
        default:
            return false;
    }
}

}  // namespace

bool isEditControlFocused() {
    HWND focused = GetFocus();
    if (!focused) return false;
    wchar_t className[32]{};
    if (GetClassNameW(focused, className, static_cast<int>(sizeof(className) / sizeof(className[0]))) <= 0) return false;
    return lstrcmpiW(className, L"Edit") == 0;
}

bool isCtrlKeyDown() {
    return (GetKeyState(VK_CONTROL) & 0x8000) != 0;
}

bool handleCareerShortcut(AppState& state, const MSG& msg) {
    if (msg.message != WM_KEYDOWN ||
        state.actionInProgress ||
        isFrontMenuPage(state.currentPage) ||
        state.currentPage == GuiPage::NewCareer) {
        return false;
    }
    const WPARAM key = msg.wParam;
    const bool repeated = (msg.lParam & (1u << 30)) != 0;
    const bool hasCareer = state.career.myTeam != nullptr;
    if (key == VK_ESCAPE && (state.tacticsPointer.selected >= 0 || state.tacticsPointer.pressed >= 0)) {
        cancelTacticsSelection(state);
        return true;
    }

    if (key == VK_F5) {
        if (repeated) return true;
        if (hasCareer) {
            simulateWeek(state);
        } else {
            setStatus(state, "Inicia o carga una carrera para simular.");
        }
        return true;
    }

    if (key == VK_ESCAPE && state.currentPage == GuiPage::Transfers && state.globalSearchActive) {
        if (repeated) return true;
        setTransferSearchActive(state, false);
        return true;
    }

    if (!isCtrlKeyDown()) {
        if (isEditControlFocused()) return false;
        if (key == 'S') {
            if (repeated) return true;
            if (hasCareer) runScoutingAction(state);
            else setStatus(state, "Inicia o carga una carrera para usar scouting.");
            return true;
        }
        if (key == 'V') {
            if (repeated) return true;
            if (hasCareer) runSellAction(state);
            else setStatus(state, "Inicia o carga una carrera para vender jugadores.");
            return true;
        }
        return false;
    }

    if (key == 'S') {
        if (repeated) return true;
        if (hasCareer) {
            saveCareer(state);
        } else {
            setStatus(state, "Inicia o carga una carrera para guardar.");
        }
        return true;
    }

    if (state.currentPage == GuiPage::Transfers && (key == VK_PRIOR || key == VK_NEXT)) {
        if (!repeated) changeTransferPage(state, state.activeTransferPage() + (key == VK_NEXT ? 1 : -1));
        return true;
    }

    if (key == 'F') {
        if (repeated) return true;
        if (hasCareer) {
            setTransferSearchActive(state, true);
        } else {
            setCurrentPage(state, GuiPage::Dashboard);
            setStatus(state, "Inicia o carga una carrera para usar la busqueda global.");
        }
        return true;
    }

    if (key == VK_RETURN) {
        if (repeated) return true;
        if (hasCareer) {
            simulateWeek(state);
        } else {
            setStatus(state, "Inicia o carga una carrera para simular.");
        }
        return true;
    }

    const std::vector<GuiPage> shortcutPages = {
        GuiPage::Dashboard,
        GuiPage::Squad,
        GuiPage::Tactics,
        GuiPage::Calendar,
        GuiPage::League,
        GuiPage::Transfers,
        GuiPage::Finances,
        GuiPage::Youth,
        GuiPage::Board,
        GuiPage::News
    };
    if (key >= '1' && key <= '9') {
        setCurrentPage(state, shortcutPages[static_cast<size_t>(key - '1')]);
        return true;
    }
    if (key == '0') {
        setCurrentPage(state, GuiPage::News);
        return true;
    }

    return false;
}

void cycleDisplayMode(AppState& state) {
    switch (currentDisplayMode(state)) {
        case DisplayMode::RestoredWindow:
            maximizeWindow(state);
            return;
        case DisplayMode::MaximizedWindow:
            enterBorderlessFullscreen(state);
            return;
        case DisplayMode::BorderlessFullscreen:
            restoreWindowedPlacement(state);
            return;
    }
}

LRESULT CALLBACK saveBrowserListSubclass(
    HWND list, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclassId, DWORD_PTR reference) {

    auto* state = reinterpret_cast<AppState*>(reference);

    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(list, saveBrowserListSubclass, subclassId);
        return DefSubclassProc(list, message, wParam, lParam);
    }

    if (message == WM_LBUTTONUP &&
        state &&
        state->currentPage == GuiPage::Saves &&
        !state->pageRefreshInProgress &&
        !state->actionInProgress) {

        const POINT point{
            static_cast<LONG>(static_cast<short>(LOWORD(lParam))),
            static_cast<LONG>(static_cast<short>(HIWORD(lParam)))
        };

        const LRESULT hit = SendMessageW(
            list, LB_ITEMFROMPOINT, 0, lParam);

        if (HIWORD(static_cast<DWORD_PTR>(hit)) == 0) {
            const size_t row = static_cast<size_t>(
                LOWORD(static_cast<DWORD_PTR>(hit)));

            if (row < state->saveSlotPaths.size()) {
                RECT itemRect{};

                if (SendMessageW(
                    list, LB_GETITEMRECT,
                    static_cast<WPARAM>(row),
                    reinterpret_cast<LPARAM>(&itemRect)) != LB_ERR) {

                    const auto s = [&](int value) {
                        return scaleByDpi(*state, value);
                    };

                    RECT card = itemRect;
                    InflateRect(&card, -s(7), -s(5));

                    const int buttonWidth = s(82);
                    RECT action{
                        card.right - buttonWidth - s(12),
                        card.top + (card.bottom - card.top - s(38)) / 2,
                        card.right - s(12),
                        card.top + (card.bottom - card.top + s(38)) / 2
                    };

                    if (PtInRect(&action, point)) {
                        state->selectedSavePath = state->saveSlotPaths[row];
                        loadCareer(*state);
                        return 0;
                    }
                }
            }
        }
    }

    return DefSubclassProc(list, message, wParam, lParam);
}
POINT clientMousePoint(LPARAM value) {
    return {static_cast<short>(LOWORD(value)), static_cast<short>(HIWORD(value))};
}

void finishTacticsMove(AppState& state, POINT point) {
    const auto pointer = state.tacticsPointer;
    const int target = tacticsSlotAt(state, point);
    cancelTacticsSelection(state);
    if (target < 0) return;
    const bool drag = pointer.dragging || target != pointer.pressed;
    const int source = drag ? pointer.pressed : pointer.selected;
    if (source == target) return;
    if (source >= 0) {
        const auto name = tacticsPlayerAt(state, source);
        if (name.empty()) return;
        state.selectedPlayerName = name;
        assignTacticLineupSlot(state, target);
        return;
    }
    state.selectedPlayerName = tacticsPlayerAt(state, target);
    refreshCurrentPage(state);
    state.tacticsPointer.selected = target;
    InvalidateRect(state.window, &state.layout.primaryPanel.body, FALSE);
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    AppState* state = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (message) {
        case WM_NCCREATE: {
            auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
            auto* incomingState = reinterpret_cast<AppState*>(create->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(incomingState));
            incomingState->window = hwnd;
            return TRUE;
        }
        case WM_CREATE:
            if (state) {
                state->dpi = queryWindowDpi(hwnd);
                initializeInterface(*state);
                // Boton Abrir interactivo dentro de cada tarjeta de guardado.
                if (state->newsList) {
                    SetWindowSubclass(
                        state->newsList,
                        saveBrowserListSubclass,
                        1,
                        reinterpret_cast<DWORD_PTR>(state));
                }
            }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
            if (state) {
                cancelTacticsSelection(*state);
                layoutWindow(*state);
                autosizeCurrentLists(*state);
                syncDisplayModeButton(*state);
            }
            return 0;
        case WM_DPICHANGED:
            if (state) {
                state->dpi = HIWORD(wParam) ? HIWORD(wParam) : queryWindowDpi(hwnd);
                rebuildFonts(*state);
                applyInterfaceFonts(*state);
                rebuildTeamLogoImageList(*state);
                auto* suggested = reinterpret_cast<const RECT*>(lParam);
                if (suggested) {
                    SetWindowPos(hwnd,
                                 nullptr,
                                 suggested->left,
                                 suggested->top,
                                 suggested->right - suggested->left,
                                 suggested->bottom - suggested->top,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
                }
                syncDisplayModeButton(*state);
                refreshCurrentPage(*state);
            }
            return 0;
        case WM_SETCURSOR:
            if (state && LOWORD(lParam) == HTCLIENT) {
                POINT cursor{};
                GetCursorPos(&cursor);
                ScreenToClient(hwnd, &cursor);
                if (state->simulationProgressActive && state->matchCenter.live) {
                    const auto& match = state->matchCenter;
                    const bool player = match.controls.hit(cursor) || PtInRect(&match.playerChangeRect,cursor) ||
                        (PtInRect(&match.visualPitchRect,cursor) && match.pitchPicker.at(cursor.x,cursor.y) >= 0);
                    SetCursor(LoadCursor(nullptr, player ? IDC_HAND : IDC_ARROW));
                    return TRUE;
                }
                if (tacticsSlotAt(*state, cursor) >= 0) {
                    SetCursor(LoadCursor(nullptr, IDC_HAND));
                    return TRUE;
                }
                const InsightHotspot* hotspot = hitInsightHotspot(*state, cursor);
                if (hotspot && (!state->actionInProgress || insightActionAllowedDuringAction(hotspot->action))) {
                    SetCursor(LoadCursor(nullptr, IDC_HAND));
                    return TRUE;
                }
            }
            break;
        case WM_LBUTTONDOWN:
            if (state && state->simulationProgressActive && state->matchCenter.live) {
                const POINT point = clientMousePoint(lParam);
                // Registrar el dorsal al pulsar, antes de que el jugador se desplace.
                if (PtInRect(&state->matchCenter.visualPitchRect, point) &&
                    handleMatchCenterClick(*state, point)) {
                    SetCapture(hwnd);
                    state->matchCenter.pitchPressed = true;
                }
                return 0;
            }
            if (state && state->currentPage == GuiPage::Tactics) {
                const POINT point = clientMousePoint(lParam);
                const int slot = tacticsSlotAt(*state, point);
                if (slot < 0) {
                    cancelTacticsSelection(*state);
                    break;
                }
                stopWheelScroll(*state);
                SetFocus(hwnd);
                SetCapture(hwnd);
                state->tacticsPointer.pressed = slot;
                state->tacticsPointer.target = state->tacticsPointer.selected >= 0 ? slot : -1;
                state->tacticsPointer.origin = point;
                InvalidateRect(hwnd, &state->layout.primaryPanel.body, FALSE);
                return 0;
            }
            break;
        case WM_MOUSEMOVE:
            if (state && state->tacticsPointer.pressed >= 0) {
                auto& pointer = state->tacticsPointer;
                const POINT point = clientMousePoint(lParam);
                if (!pointer.dragging && std::abs(point.x - pointer.origin.x) < GetSystemMetrics(SM_CXDRAG) &&
                    std::abs(point.y - pointer.origin.y) < GetSystemMetrics(SM_CYDRAG)) return 0;
                const int target = tacticsSlotAt(*state, point);
                if (!pointer.dragging || pointer.target != target) {
                    pointer.dragging = true;
                    pointer.target = target;
                    InvalidateRect(hwnd, &state->layout.primaryPanel.body, FALSE);
                }
                SetCursor(LoadCursor(nullptr, target >= 0 ? IDC_HAND : IDC_SIZEALL));
                return 0;
            }
            if (state && state->tacticsPointer.selected >= 0) {
                auto& pointer = state->tacticsPointer;
                const int slot = tacticsSlotAt(*state, clientMousePoint(lParam));
                const int target = slot == pointer.selected ? -1 : slot;
                if (pointer.target != target) {
                    pointer.target = target;
                    if (target >= 0) {
                        TRACKMOUSEEVENT track{sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd, 0};
                        TrackMouseEvent(&track);
                    }
                    InvalidateRect(hwnd, &state->layout.primaryPanel.body, FALSE);
                }
            }
            break;
        case WM_MOUSELEAVE:
            if (state && state->tacticsPointer.pressed < 0 && state->tacticsPointer.target >= 0) {
                state->tacticsPointer.target = -1;
                InvalidateRect(hwnd, &state->layout.primaryPanel.body, FALSE);
            }
            break;
        case WM_CAPTURECHANGED:
        case WM_CANCELMODE:
            if (state) state->matchCenter.pitchPressed = false;
            if (state && state->tacticsPointer.pressed >= 0) cancelTacticsSelection(*state);
            break;
        case WM_LBUTTONUP:
            if (state) {
                if (state->matchCenter.pitchPressed) {
                    state->matchCenter.pitchPressed = false;
                    if (GetCapture() == hwnd) ReleaseCapture();
                    return 0;
                }
                const POINT point = clientMousePoint(lParam);
                if (state->tacticsPointer.pressed >= 0) {
                    finishTacticsMove(*state, point);
                    return 0;
                }
                if (handleMatchCenterClick(*state, point)) {
                    return 0;
                }
                if (const InsightHotspot* hotspot = hitInsightHotspot(*state, point)) {
                    executeInsightAction(*state, hotspot->action);
                    return 0;
                }
            }
            break;
        case WM_NOTIFY:
            if (!state) break;
            if (reinterpret_cast<LPNMHDR>(lParam)->code == NM_CUSTOMDRAW) {
                return handleListCustomDraw(*state, reinterpret_cast<LPNMHDR>(lParam));
            }
            if (reinterpret_cast<LPNMHDR>(lParam)->code == LVN_COLUMNCLICK) {
                handleListColumnClick(*state, *reinterpret_cast<NMLISTVIEW*>(lParam));
                return 0;
            }
            if (reinterpret_cast<LPNMHDR>(lParam)->idFrom == IDC_SQUAD_LIST ||
                reinterpret_cast<LPNMHDR>(lParam)->idFrom == IDC_TABLE_LIST ||
                reinterpret_cast<LPNMHDR>(lParam)->idFrom == IDC_TRANSFER_LIST) {
                if (reinterpret_cast<LPNMHDR>(lParam)->code == LVN_GETINFOTIPW) {
                    auto* info = reinterpret_cast<NMLVGETINFOTIPW*>(lParam);

                    if (info->iItem >= 0 && info->pszText && info->cchTextMax > 0) {
                        int subItem = info->iSubItem;

                        LVHITTESTINFO hit{};
                        if (GetCursorPos(&hit.pt) &&
                            ScreenToClient(info->hdr.hwndFrom, &hit.pt) &&
                            ListView_SubItemHitTest(info->hdr.hwndFrom, &hit) >= 0 &&
                            hit.iItem == info->iItem) {
                            subItem = hit.iSubItem;
                        }

                        wchar_t cellText[2048]{};
                        LVITEMW cell{};
                        cell.iSubItem = subItem;
                        cell.pszText = cellText;
                        cell.cchTextMax =
                            static_cast<int>(sizeof(cellText) / sizeof(cellText[0]));

                        SendMessageW(
                            info->hdr.hwndFrom,
                            LVM_GETITEMTEXTW,
                            static_cast<WPARAM>(info->iItem),
                            reinterpret_cast<LPARAM>(&cell)
                        );

                        lstrcpynW(info->pszText, cellText, info->cchTextMax);
                    }

                    return 0;
                }
                if (reinterpret_cast<LPNMHDR>(lParam)->code == LVN_ITEMCHANGED ||
                    reinterpret_cast<LPNMHDR>(lParam)->code == NM_CLICK) {
                    handleListSelectionChange(*state, static_cast<int>(reinterpret_cast<LPNMHDR>(lParam)->idFrom));
                    return 0;
                }
                if (reinterpret_cast<LPNMHDR>(lParam)->code == NM_RCLICK) {
                    handlePlayerContextMenu(*state,
                                            static_cast<int>(reinterpret_cast<LPNMHDR>(lParam)->idFrom),
                                            *reinterpret_cast<NMITEMACTIVATE*>(lParam));
                    return 0;
                }
                if (reinterpret_cast<LPNMHDR>(lParam)->code == NM_DBLCLK ||
                    reinterpret_cast<LPNMHDR>(lParam)->code == NM_RETURN) {
                    activateListAction(*state, static_cast<int>(reinterpret_cast<LPNMHDR>(lParam)->idFrom));
                    return 0;
                }
            }
            break;
        case WM_DRAWITEM:
            // FOOTBALLITO_TACTICS_CALLUP_STYLE_269
            // Estilo visual de las cinco acciones de convocatoria.
            // No modifica comandos, identificadores ni seleccion.

            if (state && lParam != 0 &&
                state->currentPage == GuiPage::Tactics) {

                const auto* action =
                    reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);

                if (action->CtlType == ODT_BUTTON &&
                    action->hwndItem &&
                    IsWindow(action->hwndItem)) {

                    wchar_t caption[128]{};

                    GetWindowTextW(
                        action->hwndItem,
                        caption,
                        128);

                    const std::wstring name(caption);

                    int kind = -1;

                    if (name == L"Titular") {
                        kind = 0;
                    } else if (name == L"Suplente") {
                        kind = 1;
                    } else if (name == L"Fuera") {
                        kind = 2;
                    } else if (name == L"Auto convocatoria") {
                        kind = 3;
                    } else if (name == L"Aplicar convocatoria") {
                        kind = 4;
                    }

                    if (kind >= 0) {

                        const COLORREF backgrounds[5] = {
                            RGB(12, 43, 66),
                            RGB(12, 91, 66),
                            RGB(53, 35, 43),
                            RGB(13, 43, 58),
                            RGB(8, 109, 77)
                        };

                        const COLORREF outlines[5] = {
                            RGB(60, 142, 204),
                            RGB(52, 174, 126),
                            RGB(171, 83, 91),
                            RGB(59, 164, 176),
                            RGB(83, 212, 152)
                        };

                        const COLORREF accents[5] = {
                            RGB(94, 195, 239),
                            RGB(95, 224, 166),
                            RGB(229, 115, 115),
                            RGB(85, 206, 208),
                            RGB(140, 247, 178)
                        };

                        HDC hdc = action->hDC;
                        RECT rect = action->rcItem;

                        const bool pressed =
                            (action->itemState & ODS_SELECTED) != 0;

                        const bool disabled =
                            (action->itemState & ODS_DISABLED) != 0 ||
                            !IsWindowEnabled(action->hwndItem);

                        const int saved = SaveDC(hdc);

                        if (saved > 0) {

                            COLORREF background = disabled
                                ? RGB(26, 39, 48)
                                : backgrounds[kind];

                            COLORREF outline = disabled
                                ? RGB(54, 69, 80)
                                : outlines[kind];

                            COLORREF accent = disabled
                                ? RGB(87, 101, 113)
                                : accents[kind];

                            if (pressed && !disabled) {
                                background = RGB(
                                    GetRValue(background) / 2,
                                    GetGValue(background) / 2,
                                    GetBValue(background) / 2);
                            }

                            HBRUSH fill = CreateSolidBrush(background);

                            if (fill) {
                                FillRect(hdc, &rect, fill);
                                DeleteObject(fill);
                            }

                            HBRUSH border = CreateSolidBrush(outline);

                            if (border) {
                                FrameRect(hdc, &rect, border);
                                DeleteObject(border);
                            }

                            RECT accentRect{
                                rect.left + 3,
                                rect.bottom - 4,
                                rect.right - 3,
                                rect.bottom - 2
                            };

                            HBRUSH accentBrush =
                                CreateSolidBrush(accent);

                            if (accentBrush) {
                                FillRect(hdc, &accentRect, accentBrush);
                                DeleteObject(accentBrush);
                            }

                            SetBkMode(hdc, TRANSPARENT);

                            SetTextColor(
                                hdc,
                                disabled
                                    ? RGB(145, 158, 167)
                                    : RGB(244, 249, 251));

                            SelectObject(
                                hdc,
                                state->font
                                    ? state->font
                                    : static_cast<HFONT>(
                                        GetStockObject(
                                            DEFAULT_GUI_FONT)));

                            RECT textRect = rect;
                            textRect.bottom -= 2;

                            if (pressed) {
                                OffsetRect(&textRect, 1, 1);
                            }

                            DrawTextW(
                                hdc,
                                caption,
                                -1,
                                &textRect,
                                DT_CENTER |
                                DT_VCENTER |
                                DT_SINGLELINE |
                                DT_END_ELLIPSIS |
                                DT_NOPREFIX);

                            if ((action->itemState & ODS_FOCUS) != 0) {
                                RECT focusRect = rect;
                                InflateRect(&focusRect, -4, -4);
                                DrawFocusRect(hdc, &focusRect);
                            }

                            RestoreDC(hdc, saved);
                            return TRUE;
                        }
                    }
                }
            }
            // FOOTBALLITO_TACTICS_ACTION_STYLE_267
            // Personalizar solo los dos botones tacticos.
            // No modificar identificadores, comandos ni eventos.
            if (state && lParam != 0 &&
                state->currentPage == GuiPage::Tactics) {

                const auto* action =
                    reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);

                if (action->CtlType == ODT_BUTTON &&
                    action->hwndItem &&
                    IsWindow(action->hwndItem)) {

                    wchar_t caption[128]{};

                    GetWindowTextW(
                        action->hwndItem,
                        caption,
                        128);

                    const std::wstring buttonText(caption);

                    const bool planRival =
                        buttonText == L"Plan rival";

                    const bool entrenamiento =
                        buttonText == L"Entreno+";

                    if (planRival || entrenamiento) {

                        HDC hdc = action->hDC;
                        RECT rect = action->rcItem;

                        const bool pressed =
                            (action->itemState & ODS_SELECTED) != 0;

                        const bool disabled =
                            (action->itemState & ODS_DISABLED) != 0;

                        const COLORREF background = disabled
                            ? RGB(24, 38, 49)
                            : entrenamiento
                                ? (pressed
                                    ? RGB(78, 57, 18)
                                    : RGB(47, 39, 22))
                                : (pressed
                                    ? RGB(16, 63, 78)
                                    : RGB(11, 38, 56));

                        const COLORREF outline = disabled
                            ? RGB(55, 70, 82)
                            : entrenamiento
                                ? RGB(218, 174, 74)
                                : RGB(70, 155, 196);

                        const COLORREF accent = disabled
                            ? RGB(88, 103, 115)
                            : entrenamiento
                                ? RGB(235, 187, 83)
                                : RGB(91, 209, 203);

                        const int saved = SaveDC(hdc);

                        if (saved > 0) {

                            HBRUSH fill =
                                CreateSolidBrush(background);

                            if (fill) {
                                FillRect(hdc, &rect, fill);
                                DeleteObject(fill);
                            }

                            HBRUSH border =
                                CreateSolidBrush(outline);

                            if (border) {
                                FrameRect(hdc, &rect, border);
                                DeleteObject(border);
                            }

                            RECT accentRect{
                                rect.left + 3,
                                rect.bottom - 4,
                                rect.right - 3,
                                rect.bottom - 2
                            };

                            HBRUSH accentBrush =
                                CreateSolidBrush(accent);

                            if (accentBrush) {
                                FillRect(
                                    hdc,
                                    &accentRect,
                                    accentBrush);
                                DeleteObject(accentBrush);
                            }

                            SetBkMode(hdc, TRANSPARENT);

                            SetTextColor(
                                hdc,
                                disabled
                                    ? RGB(136, 152, 161)
                                    : RGB(242, 248, 251));

                            SelectObject(
                                hdc,
                                state->font
                                    ? state->font
                                    : static_cast<HFONT>(
                                        GetStockObject(
                                            DEFAULT_GUI_FONT)));

                            RECT textRect = rect;
                            textRect.bottom -= 2;

                            if (pressed) {
                                OffsetRect(&textRect, 1, 1);
                            }

                            DrawTextW(
                                hdc,
                                caption,
                                -1,
                                &textRect,
                                DT_CENTER |
                                DT_VCENTER |
                                DT_SINGLELINE |
                                DT_END_ELLIPSIS |
                                DT_NOPREFIX);

                            if ((action->itemState & ODS_FOCUS) != 0) {
                                RECT focusRect = rect;
                                InflateRect(&focusRect, -4, -4);
                                DrawFocusRect(hdc, &focusRect);
                            }

                            RestoreDC(hdc, saved);
                            return TRUE;
                        }
                    }
                }
            }
            // FOOTBALLITO_SQUAD_ACTION_STYLE_244
            // Presentacion moderna de las acciones de jugadores.
            // No modifica los comandos ni sus identificadores.
            if (state && lParam != 0 &&
                state->currentPage == GuiPage::Squad) {

                const auto* action =
                    reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);

                if (action->CtlType == ODT_BUTTON) {

                    const HWND button = action->hwndItem;

                    const bool isSquadAction =
                        button == state->loanButton ||
                        button == state->renewButton ||
                        button == state->sellButton ||
                        button == state->individualTrainingButton ||
                        button == state->planButton ||
                        button == state->instructionButton;

                    if (isSquadAction) {

                        const bool pressed =
                            (action->itemState & ODS_SELECTED) != 0;

                        const bool disabled =
                            (action->itemState & ODS_DISABLED) != 0;

                        const bool renew =
                            button == state->renewButton;

                        const bool sell =
                            button == state->sellButton;

                        const bool talk =
                            button == state->instructionButton;

                        const COLORREF background = disabled
                            ? RGB(23, 36, 46)
                            : renew
                                ? (pressed
                                    ? RGB(5, 85, 64)
                                    : RGB(6, 104, 77))
                                : (pressed
                                    ? RGB(19, 55, 76)
                                    : RGB(11, 35, 53));

                        const COLORREF borderColor = disabled
                            ? RGB(51, 66, 77)
                            : renew
                                ? RGB(91, 208, 151)
                                : sell
                                    ? RGB(194, 155, 72)
                                    : RGB(66, 120, 154);

                        const COLORREF accent = disabled
                            ? RGB(68, 82, 93)
                            : renew
                                ? RGB(113, 225, 165)
                                : sell
                                    ? RGB(224, 179, 79)
                                    : talk
                                        ? RGB(97, 196, 214)
                                        : RGB(87, 151, 205);

                        HDC hdc = action->hDC;
                        RECT rect = action->rcItem;

                        const int saved = SaveDC(hdc);

                        if (saved > 0) {

                            HBRUSH fill =
                                CreateSolidBrush(background);

                            if (fill) {
                                FillRect(hdc, &rect, fill);
                                DeleteObject(fill);
                            }

                            HBRUSH border =
                                CreateSolidBrush(borderColor);

                            if (border) {
                                FrameRect(hdc, &rect, border);
                                DeleteObject(border);
                            }

                            RECT accentRect{
                                rect.left + 2,
                                rect.bottom - 4,
                                rect.right - 2,
                                rect.bottom - 2
                            };

                            HBRUSH accentBrush =
                                CreateSolidBrush(accent);

                            if (accentBrush) {
                                FillRect(hdc, &accentRect, accentBrush);
                                DeleteObject(accentBrush);
                            }

                            SetBkMode(hdc, TRANSPARENT);

                            SetTextColor(
                                hdc,
                                disabled
                                    ? RGB(134, 152, 164)
                                    : RGB(241, 248, 251));

                            SelectObject(
                                hdc,
                                state->font
                                    ? state->font
                                    : static_cast<HFONT>(
                                        GetStockObject(
                                            DEFAULT_GUI_FONT)));

                            wchar_t caption[128]{};
                            GetWindowTextW(button, caption, 128);

                            RECT textRect = rect;
                            textRect.bottom -= 2;

                            if (pressed) {
                                OffsetRect(&textRect, 1, 1);
                            }

                            DrawTextW(
                                hdc,
                                caption,
                                -1,
                                &textRect,
                                DT_CENTER | DT_VCENTER |
                                DT_SINGLELINE |
                                DT_END_ELLIPSIS |
                                DT_NOPREFIX);

                            if ((action->itemState & ODS_FOCUS) != 0) {
                                RECT focus = rect;
                                InflateRect(&focus, -4, -4);
                                DrawFocusRect(hdc, &focus);
                            }

                            RestoreDC(hdc, saved);
                        }

                        return TRUE;
                    }
                }
            }

            if (state && lParam != 0 && usesClubPageStyle(state->currentPage)) {
                const auto* nav = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
                if (nav->CtlType == ODT_BUTTON) {
                    const int id = static_cast<int>(nav->CtlID);
                    if (isPageButtonId(id)) {
                        const HWND button = nav->hwndItem;
                        const bool active = pageForControlId(id) == state->currentPage;
                        const bool pressed =
                            (nav->itemState & ODS_SELECTED) != 0;

                        const bool disabled =
                            (nav->itemState & ODS_DISABLED) != 0;

                        const COLORREF background =
                            active
                                ? (pressed
                                    ? RGB(5, 91, 67)
                                    : RGB(5, 111, 78))
                                : (pressed
                                    ? RGB(18, 62, 76)
                                    : RGB(11, 36, 53));

                        const COLORREF borderColor =
                            active
                                ? RGB(88, 207, 156)
                                : RGB(47, 91, 111);

                        HDC hdc = nav->hDC;
                        RECT rect = nav->rcItem;

                        const int saved = SaveDC(hdc);

                        if (saved > 0) {
                            HBRUSH fill =
                                CreateSolidBrush(background);

                            if (fill) {
                                FillRect(hdc, &rect, fill);
                                DeleteObject(fill);
                            }

                            HBRUSH border =
                                CreateSolidBrush(borderColor);

                            if (border) {
                                FrameRect(hdc, &rect, border);
                                DeleteObject(border);
                            }

                            RECT accent{
                                rect.left + 1,
                                rect.top + 1,
                                rect.left + 5,
                                rect.bottom - 1
                            };

                            HBRUSH accentBrush = CreateSolidBrush(
                                active
                                    ? RGB(101, 233, 172)
                                    : RGB(67, 119, 144));

                            if (accentBrush) {
                                FillRect(hdc, &accent, accentBrush);
                                DeleteObject(accentBrush);
                            }

                            const wchar_t* symbol = L"";

                            if (button == state->dashboardButton)
                                symbol = L"I";
                            else if (button == state->squadButton)
                                symbol = L"P";
                            else if (button == state->tacticsButton)
                                symbol = L"T";
                            else if (button == state->calendarButton)
                                symbol = L"C";
                            else if (button == state->leagueButton)
                                symbol = L"L";
                            else if (button == state->transfersButton)
                                symbol = L"F";
                            else if (button == state->financesButton)
                                symbol = L"$";
                            else if (button == state->youthButton)
                                symbol = L"J";
                            else if (button == state->boardButton)
                                symbol = L"D";
                            else if (button == state->newsButton)
                                symbol = L"N";

                            const LONG iconInset = std::clamp(
                                (rect.bottom - rect.top - scaleByDpi(*state, 20)) / 2, 1L, 7L);
                            RECT symbolRect{
                                rect.left + 12,
                                rect.top + iconInset,
                                rect.left + 34,
                                rect.bottom - iconInset
                            };

                            HBRUSH iconBackground = CreateSolidBrush(
                                active
                                    ? RGB(13, 128, 94)
                                    : RGB(16, 49, 68));

                            if (iconBackground) {
                                FillRect(
                                    hdc,
                                    &symbolRect,
                                    iconBackground);
                                DeleteObject(iconBackground);
                            }

                            HBRUSH iconBorder = CreateSolidBrush(
                                active
                                    ? RGB(163, 245, 205)
                                    : RGB(86, 153, 187));

                            if (iconBorder) {
                                FrameRect(
                                    hdc,
                                    &symbolRect,
                                    iconBorder);
                                DeleteObject(iconBorder);
                            }

                            SetBkMode(hdc, TRANSPARENT);

                            SetTextColor(
                                hdc,
                                disabled
                                    ? RGB(125, 145, 155)
                                    : RGB(235, 245, 250));

                            HFONT font = state->font
                                ? state->font
                                : static_cast<HFONT>(
                                    GetStockObject(
                                        DEFAULT_GUI_FONT));

                            SelectObject(hdc, font);

                            DrawTextW(
                                hdc,
                                symbol,
                                -1,
                                &symbolRect,
                                DT_CENTER | DT_VCENTER |
                                DT_SINGLELINE | DT_NOPREFIX);

                            wchar_t caption[128]{};
                            GetWindowTextW(
                                button,
                                caption,
                                128);

                            RECT textRect = rect;
                            textRect.left += 43;
                            textRect.right -= 8;

                            DrawTextW(
                                hdc,
                                caption,
                                -1,
                                &textRect,
                                DT_LEFT | DT_VCENTER |
                                DT_SINGLELINE |
                                DT_END_ELLIPSIS |
                                DT_NOPREFIX);

                            if ((nav->itemState & ODS_FOCUS) != 0) {
                                RECT focusRect = rect;
                                InflateRect(
                                    &focusRect, -3, -3);
                                DrawFocusRect(
                                    hdc, &focusRect);
                            }

                            RestoreDC(hdc, saved);
                        }

                        return TRUE;
                    }
                }
            }

            // FOOTBALLITO_DASHBOARD_ARCHIVE_BUTTON_232
            // Dibujar solamente Historial con el tema oscuro.
            if (state && lParam != 0) {
                const auto* item =
                    reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);

                if (item->CtlType == ODT_BUTTON &&
                    item->hwndItem == state->matchArchiveButton) {

                    HDC hdc = item->hDC;
                    RECT rect = item->rcItem;

                    const bool pressed =
                        (item->itemState & ODS_SELECTED) != 0;

                    const bool disabled =
                        (item->itemState & ODS_DISABLED) != 0;

                    const COLORREF background = pressed
                        ? RGB(25, 67, 88)
                        : RGB(19, 45, 68);

                    HBRUSH fill = CreateSolidBrush(background);

                    if (fill) {
                        FillRect(hdc, &rect, fill);
                        DeleteObject(fill);
                    }

                    HBRUSH border = CreateSolidBrush(
                        RGB(65, 116, 147));

                    if (border) {
                        FrameRect(hdc, &rect, border);
                        DeleteObject(border);
                    }

                    const int previousBackground =
                        SetBkMode(hdc, TRANSPARENT);

                    const COLORREF previousText = SetTextColor(
                        hdc,
                        disabled
                            ? RGB(137, 155, 167)
                            : RGB(238, 245, 249)
                    );

                    HFONT font = state->font
                        ? state->font
                        : static_cast<HFONT>(
                            GetStockObject(DEFAULT_GUI_FONT));

                    HGDIOBJ previousFont = SelectObject(hdc, font);

                    RECT textRect = rect;

                    if (pressed) {
                        OffsetRect(&textRect, 1, 1);
                    }

                    DrawTextW(
                        hdc,
                        L"Historial",
                        -1,
                        &textRect,
                        DT_CENTER | DT_VCENTER |
                        DT_SINGLELINE | DT_NOPREFIX
                    );

                    SelectObject(hdc, previousFont);
                    SetTextColor(hdc, previousText);
                    SetBkMode(hdc, previousBackground);

                    if ((item->itemState & ODS_FOCUS) != 0) {
                        RECT focusRect = rect;
                        InflateRect(&focusRect, -3, -3);
                        DrawFocusRect(hdc, &focusRect);
                    }

                    return TRUE;
                }
            }
            if (state && wParam == IDC_NEWS_LIST) {
                const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
                if (!item) return TRUE;

                HDC hdc = item->hDC;
                RECT row = item->rcItem;
                const bool saves = state->currentPage == GuiPage::Saves;
                const bool selected = (item->itemState & ODS_SELECTED) != 0;
                const auto s = [&](int value) { return scaleByDpi(*state, value); };

                HBRUSH background = CreateSolidBrush(RGB(12, 27, 37));
                FillRect(hdc, &row, background);
                DeleteObject(background);

                if (item->itemID == static_cast<UINT>(-1)) return TRUE;

                const LRESULT length = SendMessageW(
                    item->hwndItem, LB_GETTEXTLEN, item->itemID, 0);
                if (length == LB_ERR) return TRUE;

                std::wstring entry(static_cast<size_t>(length) + 1, L'\0');
                SendMessageW(
                    item->hwndItem, LB_GETTEXT, item->itemID,
                    reinterpret_cast<LPARAM>(entry.data()));
                entry.resize(static_cast<size_t>(length));

                SetBkMode(hdc, TRANSPARENT);

                if (!saves) {
                    if (selected) {
                        HBRUSH selection = CreateSolidBrush(RGB(31, 67, 82));
                        FillRect(hdc, &row, selection);
                        DeleteObject(selection);
                    }

                    RECT textRect = row;
                    textRect.left += s(8);
                    textRect.right -= s(8);

                    HGDIOBJ oldFont = SelectObject(
                        hdc, state->font ? state->font :
                        static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));

                    SetTextColor(hdc, RGB(225, 234, 240));
                    DrawTextW(
                        hdc, entry.c_str(), -1, &textRect,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                    SelectObject(hdc, oldFont);
                    return TRUE;
                }

                std::wstring parts[8];
                size_t begin = 0;
                int count = 0;

                while (count < 8) {
                    const size_t separator = entry.find(L" | ", begin);
                    parts[count++] = entry.substr(
                        begin,
                        separator == std::wstring::npos
                            ? std::wstring::npos
                            : separator - begin);

                    if (separator == std::wstring::npos) break;
                    begin = separator + 3;
                }

                RECT card = row;
                InflateRect(&card, -s(7), -s(5));

                HBRUSH cardBrush = CreateSolidBrush(
                    selected ? RGB(23, 48, 58) : RGB(17, 36, 48));
                HPEN cardPen = CreatePen(
                    PS_SOLID, selected ? 2 : 1,
                    selected ? RGB(217, 172, 83) : RGB(57, 91, 109));

                HGDIOBJ oldBrush = SelectObject(hdc, cardBrush);
                HGDIOBJ oldPen = SelectObject(hdc, cardPen);

                RoundRect(
                    hdc, card.left, card.top, card.right, card.bottom,
                    s(18), s(18));

                SelectObject(hdc, oldPen);
                SelectObject(hdc, oldBrush);
                DeleteObject(cardPen);
                DeleteObject(cardBrush);

                const int buttonWidth = s(82);
                const int textLeft = card.left + s(16);
                const int textRight = card.right - buttonWidth - s(29);

                auto drawField = [&](const std::wstring& value,
                                     int top, int bottom,
                                     COLORREF color, HFONT font) {
                    RECT field{
                        textLeft, card.top + s(top),
                        textRight, card.top + s(bottom)
                    };

                    HGDIOBJ previous = SelectObject(
                        hdc, font ? font :
                        static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));
                    SetTextColor(hdc, color);
                    DrawTextW(
                        hdc, value.c_str(), -1, &field,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                        DT_END_ELLIPSIS);
                    SelectObject(hdc, previous);
                };

                drawField(
                    count > 0 ? parts[0] : L"Guardado",
                    9, 35, RGB(247, 249, 250), state->sectionFont);

                drawField(
                    count > 1 ? L"Division: " + parts[1] : L"",
                    39, 59, RGB(214, 228, 236), state->font);

                drawField(
                    count > 3 ? L"Manager: " + parts[3] : L"",
                    60, 80, RGB(190, 210, 221), state->font);

                drawField(
                    count > 2 ? L"Carrera: " + parts[2] : L"",
                    81, 101, RGB(190, 210, 221), state->font);

                drawField(
                    count > 4 ? L"Modificado: " + parts[4] : L"",
                    102, 122, RGB(149, 179, 194), state->font);

                // Mostrar la ruta real para distinguir guardados del mismo club.
                drawField(
                    count > 5 ? L"Archivo: " + parts[count - 1] : L"",
                    125, 145, RGB(173, 207, 226), state->font);

                RECT action{
                    card.right - buttonWidth - s(12),
                    card.top + (card.bottom - card.top - s(38)) / 2,
                    card.right - s(12),
                    card.top + (card.bottom - card.top + s(38)) / 2
                };

                HBRUSH actionBrush = CreateSolidBrush(
                    selected ? RGB(196, 152, 68) : RGB(35, 69, 86));
                HPEN actionPen = CreatePen(
                    PS_SOLID, 1,
                    selected ? RGB(244, 201, 110) : RGB(78, 124, 148));

                oldBrush = SelectObject(hdc, actionBrush);
                oldPen = SelectObject(hdc, actionPen);

                RoundRect(
                    hdc, action.left, action.top,
                    action.right, action.bottom, s(12), s(12));

                SelectObject(hdc, oldPen);
                SelectObject(hdc, oldBrush);
                DeleteObject(actionPen);
                DeleteObject(actionBrush);

                HGDIOBJ oldFont = SelectObject(
                    hdc, state->font ? state->font :
                    static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));

                SetTextColor(
                    hdc, selected ? RGB(17, 29, 38) : RGB(231, 240, 245));

                DrawTextW(
                    hdc, L"Abrir", -1, &action,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);

                SelectObject(hdc, oldFont);
                return TRUE;
            }

            if (state && wParam != 0) {
                drawThemedButton(*state, reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
                return TRUE;
            }
            break;
        case WM_VSCROLL:
            if (state) {
                SCROLLINFO info{};
                info.cbSize = sizeof(info);
                info.fMask = SIF_ALL;
                GetScrollInfo(hwnd, SB_VERT, &info);

                const int scrollCommand = LOWORD(wParam);
                int target = state->pageScrollY;
                switch (scrollCommand) {
                    case SB_TOP:
                        target = 0;
                        break;
                    case SB_BOTTOM:
                        target = state->maxPageScrollY;
                        break;
                    case SB_LINEUP:
                        target -= pageScrollStep(*state);
                        break;
                    case SB_LINEDOWN:
                        target += pageScrollStep(*state);
                        break;
                    case SB_PAGEUP:
                        target -= pageScrollJump(*state);
                        break;
                    case SB_PAGEDOWN:
                        target += pageScrollJump(*state);
                        break;
                    case SB_THUMBPOSITION:
                    case SB_THUMBTRACK:
                        target = info.nTrackPos;
                        break;
                    default:
                        break;
                }
                if (scrollViewportTo(*state, target)) return 0;
            }
            break;
        case WM_MOUSEWHEEL:
            if (state && state->maxPageScrollY > 0) {
                const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                if (delta != 0 && scrollWheelBy(*state, -MulDiv(pageScrollStep(*state) * 3, delta, WHEEL_DELTA))) {
                    return 0;
                }
            }
            break;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORSTATIC:
            if (state) {
                HDC hdc = reinterpret_cast<HDC>(wParam);
                HWND control = reinterpret_cast<HWND>(lParam);
                SetBkMode(hdc, TRANSPARENT);
                if (message == WM_CTLCOLOREDIT || control == state->managerEdit || control == state->summaryEdit || control == state->detailEdit) {
                    SetBkMode(hdc, OPAQUE);
                    SetBkColor(hdc, kThemeInput);
                    SetTextColor(hdc, kThemeText);
                    return reinterpret_cast<LRESULT>(state->inputBrush ? state->inputBrush : state->panelBrush);
                }
                if (control == state->divisionCombo ||
    control == state->teamCombo ||
    control == state->filterCombo ||
    control == state->transferPageCombo ||
    control == state->tacticFormationCombo ||
    control == state->tacticMentalityCombo ||
    control == state->tacticPressingCombo ||
    control == state->tacticTempoCombo ||
    control == state->tacticWidthCombo ||
    control == state->tacticLineCombo ||
    control == state->tacticMarkingCombo ||
    control == state->tacticInstructionCombo ||
            control == state->tacticLineupSlotCombo) {
                    SetBkMode(hdc, OPAQUE);
                    SetBkColor(hdc, kThemeInput);
                    SetTextColor(hdc, kThemeText);
                    return reinterpret_cast<LRESULT>(state->inputBrush ? state->inputBrush : state->panelBrush);
                }
                if (message == WM_CTLCOLORLISTBOX || control == state->newsList) {
                    SetBkMode(hdc, OPAQUE);
                    SetBkColor(hdc, kThemeInput);
                    SetTextColor(hdc, kThemeText);
                    return reinterpret_cast<LRESULT>(state->inputBrush ? state->inputBrush : state->panelBrush);
                }
                const bool headerStatic = control == state->divisionLabel || control == state->teamLabel ||
                                          control == state->managerLabel || control == state->managerHelpLabel;
                const bool panelStatic = control == state->summaryLabel || control == state->tableLabel ||
                                         control == state->squadLabel || control == state->transferLabel ||
                                         control == state->detailLabel || control == state->newsLabel;
                const bool shellStatic = control == state->pageTitleLabel || control == state->breadcrumbLabel ||
                                         control == state->infoLabel ||
               control == state->filterLabel ||
               control == state->tacticFormationLabel ||
               control == state->tacticMentalityLabel ||
               control == state->tacticPressingLabel ||
               control == state->tacticTempoLabel ||
               control == state->tacticWidthLabel ||
               control == state->tacticLineLabel ||
               control == state->tacticMarkingLabel ||
               control == state->tacticInstructionLabel ||
               control == state->tacticLineupSlotLabel;
                const bool statusStatic = control == state->statusLabel;
                if (panelStatic) {
                    SetTextColor(hdc, kThemeAccent);
                } else if (control == state->pageTitleLabel) {
                    SetTextColor(hdc, RGB(242, 247, 249));
                } else if (control == state->breadcrumbLabel) {
                    SetTextColor(hdc, kThemeMuted);
                } else if (statusStatic) {
                    SetTextColor(hdc, RGB(188, 228, 216));
                } else if (control == state->managerHelpLabel) {
                    if (state->career.myTeam || state->gameSetup.ready) {
                        SetTextColor(hdc, kThemeAccentGreen);
                    } else if (!state->gameSetup.managerError.empty()) {
                        SetTextColor(hdc, kThemeDanger);
                    } else {
                        SetTextColor(hdc, kThemeWarning);
                    }
                } else if (control == state->infoLabel) {
                    if (!state->career.myTeam) {
                        if (state->gameSetup.ready) SetTextColor(hdc, kThemeAccentGreen);
                        else if (!state->gameSetup.managerError.empty()) SetTextColor(hdc, kThemeDanger);
                        else SetTextColor(hdc, kThemeWarning);
                    } else {
                        SetTextColor(hdc, kThemeText);
                    }
                } else {
                    SetTextColor(hdc, kThemeMuted);
                }
                if (headerStatic) {
                    SetBkMode(hdc, OPAQUE);
                    SetBkColor(hdc, kThemeTopBarPanel);
                    return reinterpret_cast<LRESULT>(state->topBarBrush ? state->topBarBrush : state->headerBrush);
                }
                if (panelStatic) {
                    SetBkMode(hdc, OPAQUE);
                    SetBkColor(hdc, kThemePanel);
                    return reinterpret_cast<LRESULT>(state->panelBrush ? state->panelBrush : state->backgroundBrush);
                }
                if (shellStatic) {
                    SetBkMode(hdc, OPAQUE);
                    SetBkColor(hdc, kThemeShell);
                    return reinterpret_cast<LRESULT>(state->shellBrush ? state->shellBrush : state->backgroundBrush);
                }
                if (statusStatic) {
                    SetBkMode(hdc, OPAQUE);
                    SetBkColor(hdc, RGB(11, 23, 31));
                    return reinterpret_cast<LRESULT>(state->shellBrush ? state->shellBrush : state->backgroundBrush);
                }
                SetBkMode(hdc, OPAQUE);
                SetBkColor(hdc, kThemeBg);
                return reinterpret_cast<LRESULT>(state->backgroundBrush ? state->backgroundBrush : GetStockObject(BLACK_BRUSH));
            }
            break;
        case WM_COMMAND:
            if (!state) break;
            if (state->actionInProgress &&
                !commandAllowedDuringAction(static_cast<int>(LOWORD(wParam)), static_cast<int>(HIWORD(wParam)))) {
                return 0;
            }
            // FOOTBALLITO_ARCHIVE_UI_1411
            if (!state->actionInProgress &&
                state->currentPage == GuiPage::Dashboard &&
                state->career.myTeam &&
                state->matchArchiveButton &&
                reinterpret_cast<HWND>(lParam) == state->matchArchiveButton &&
                HIWORD(wParam) == BN_CLICKED) {
                openMatchArchive(*state);
                return 0;
            }
            // FOOTBALLITO_LAST_MATCH_ENTRY_1400
            if (state &&
                !state->actionInProgress &&
                state->currentPage == GuiPage::Dashboard &&
                state->career.myTeam &&
                state->detailLabel &&
                IsWindowVisible(state->detailLabel) &&
                reinterpret_cast<HWND>(lParam) == state->detailLabel &&
                HIWORD(wParam) == STN_CLICKED) {
                openLastSavedMatchSummary(*state);
                return 0;
            }
            switch (LOWORD(wParam)) {
                case IDC_DIVISION_COMBO:
                    if (HIWORD(wParam) == CBN_SELCHANGE && !state->suppressComboEvents) {
                        int selected = comboIndex(state->divisionCombo);
                        std::string divisionId;
                        const auto& divisions = state->currentPage == GuiPage::NewCareer
                            ? state->newCareerCatalog.divisions : state->career.divisions;
                        if (selected >= 0 && selected < static_cast<int>(divisions.size())) {
                            divisionId = divisions[static_cast<size_t>(selected)].id;
                        }
                        set_division(*state, divisionId);
                    }
                    return 0;
                case IDC_TEAM_COMBO:
                    if (HIWORD(wParam) == CBN_SELCHANGE && !state->suppressComboEvents) {
                        set_club(*state, comboText(state->teamCombo));
                    }
                    return 0;
                case IDC_MANAGER_EDIT:
                    if (HIWORD(wParam) == EN_CHANGE) {
                        set_manager(*state, getWindowTextUtf8(state->managerEdit));
                    }
                    return 0;
                case IDC_TRANSFER_FILTERS:
                    if (HIWORD(wParam) == BN_CLICKED) editTransferFilters(*state);
                    return 0;
                case IDC_TEAM_DUTIES:
                    if (HIWORD(wParam)==BN_CLICKED) dialogs::showTeamDuties(*state);
                    return 0;
                case IDC_LINEUP_PRESETS:
                    if (HIWORD(wParam) == BN_CLICKED) openLineupPresets(*state);
                    return 0;
                case IDC_PITCH_APPLY:
                case IDC_PITCH_DISCARD:
                    if (state->currentPage == GuiPage::Tactics && state->tacticLineupDraftDirty &&
                        !state->simulationProgressActive && !state->matchCenter.live && HIWORD(wParam) == BN_CLICKED) {
                        if (LOWORD(wParam) == IDC_PITCH_APPLY) applyTacticsLineup(*state);
                        else discardTacticsLineup(*state);
                    }
                    return 0;
                case IDC_PLAYER_SHEET:
                    if (HIWORD(wParam) == BN_CLICKED) openPlayerSheet(*state);
                    return 0;
                case IDC_INDIVIDUAL_TRAINING:
                    if (HIWORD(wParam) == BN_CLICKED) runIndividualTrainingAction(*state);
                    return 0;
                case IDC_TRANSFER_PIN:
                    if (HIWORD(wParam) == BN_CLICKED) toggleTransferReference(*state);
                    return 0;
                case IDC_TRANSFER_COMPARE:
                    if (HIWORD(wParam) == BN_CLICKED) compareTransferPlayers(*state);
                    return 0;
                case IDC_TRANSFER_SEARCH_TOGGLE:
                    if (HIWORD(wParam) == BN_CLICKED && state->currentPage == GuiPage::Transfers) {
                        setTransferSearchActive(*state, !state->globalSearchActive);
                    }
                    return 0;
                case IDC_TRANSFER_SEARCH_CLEAR:
                    if (HIWORD(wParam) == BN_CLICKED && state->currentPage == GuiPage::Transfers &&
                        state->globalSearchActive) {
                        setTransferSearchActive(*state, true);
                    }
                    return 0;
                case IDC_TRANSFER_PREV_PLAYER:
                case IDC_TRANSFER_NEXT_PLAYER:
                    if (HIWORD(wParam) == BN_CLICKED) {
                        stepTransferPlayer(*state, LOWORD(wParam) == IDC_TRANSFER_NEXT_PLAYER ? 1 : -1);
                    }
                    return 0;
                case IDC_TRANSFER_PREV_PAGE:
                case IDC_TRANSFER_NEXT_PAGE:
                    if (HIWORD(wParam) == BN_CLICKED) {
                        const int delta = LOWORD(wParam) == IDC_TRANSFER_NEXT_PAGE ? 1 : -1;
                        changeTransferPage(*state, state->activeTransferPage() + delta);
                    }
                    return 0;
                case IDC_TRANSFER_PAGE_COMBO:
                    if (HIWORD(wParam) == CBN_SELCHANGE) {
                        changeTransferPage(*state, comboIndex(state->transferPageCombo));
                    }
                    return 0;
                case IDC_FILTER_COMBO:
                    if (HIWORD(wParam) == CBN_SELCHANGE && !state->suppressFilterEvents) {
                        handleFilterChange(*state);
                    }
                    return 0;

                case IDC_TACTIC_LINEUP_SLOT_COMBO:
                    if (HIWORD(wParam) == CBN_SELCHANGE &&
                        !state->suppressTacticEditorEvents) {

                        assignSelectedTacticLineupSlot(
                            *state);
                    }
                    return 0;

                case IDC_TACTIC_FORMATION_COMBO:
                case IDC_TACTIC_MENTALITY_COMBO:
                case IDC_TACTIC_PRESSING_COMBO:
                case IDC_TACTIC_TEMPO_COMBO:
                case IDC_TACTIC_WIDTH_COMBO:
                case IDC_TACTIC_LINE_COMBO:
                case IDC_TACTIC_MARKING_COMBO:
                case IDC_TACTIC_INSTRUCTION_COMBO:
                    if (HIWORD(wParam) == CBN_SELCHANGE &&
                        !state->suppressTacticEditorEvents &&
                        state->career.myTeam) {

                        Team& team = *state->career.myTeam;
                        const int controlId = static_cast<int>(LOWORD(wParam));
                        HWND combo = reinterpret_cast<HWND>(lParam);
                        const int selected = comboIndex(combo);

                        if (selected >= 0) {
                            static const std::array<const char*, 5> formations = {{
                                "4-4-2",
                                "4-3-3",
                                "3-5-2",
                                "5-3-2",
                                "3-4-3"
                            }};

                            static const std::array<const char*, 5> mentalities = {{
                                "Defensive",
                                "Balanced",
                                "Offensive",
                                "Pressing",
                                "Counter"
                            }};

                            if (controlId == IDC_TACTIC_FORMATION_COMBO &&
                                selected < static_cast<int>(formations.size())) {
                                auto& formation = state->lineupDraftFormation.empty() ?
                                    team.formation : state->lineupDraftFormation;
                                formation = formations[static_cast<size_t>(selected)];

                            } else if (controlId == IDC_TACTIC_MENTALITY_COMBO &&
                                       selected < static_cast<int>(mentalities.size())) {
                                team.tactics = mentalities[static_cast<size_t>(selected)];

                            } else if (controlId == IDC_TACTIC_PRESSING_COMBO) {
                                team.pressingIntensity = std::max(1, std::min(5, selected + 1));

                            } else if (controlId == IDC_TACTIC_TEMPO_COMBO) {
                                team.tempo = std::max(1, std::min(5, selected + 1));

                            } else if (controlId == IDC_TACTIC_WIDTH_COMBO) {
                                team.width = std::max(1, std::min(5, selected + 1));

                            } else if (controlId == IDC_TACTIC_LINE_COMBO) {
                                team.defensiveLine = std::max(1, std::min(5, selected + 1));

                            } else if (controlId == IDC_TACTIC_MARKING_COMBO) {
                                team.markingStyle = selected == 1 ? "Hombre" : "Zonal";

                            } else if (controlId == IDC_TACTIC_INSTRUCTION_COMBO) {
                                team.matchInstruction = comboText(state->tacticInstructionCombo);
                            }

                            state->modelCache.clear();
                            state->modelCacheSignatures.clear();
                            refreshCurrentPage(*state);
                        }
                    }
                    return 0;

                case IDC_GLOBAL_SEARCH_EDIT:
                    if (HIWORD(wParam) == EN_CHANGE && state->globalSearchActive) {
                        state->transferSearchPage = 0;
                        state->globalSearchQuery = getWindowTextUtf8(state->globalSearchEdit);
                        refreshCurrentPage(*state);
                    }
                    return 0;
                case IDC_NEWS_LIST:
                    if (HIWORD(wParam) == LBN_SELCHANGE) {
                        handleFeedSelectionChange(*state, IDC_NEWS_LIST);
                    } else if (HIWORD(wParam) == LBN_DBLCLK &&
                               state->currentPage == GuiPage::Saves) {
                        // Doble clic sobre un guardado: cargar la carrera seleccionada.
                        const LRESULT row = SendMessageW(state->newsList, LB_GETCURSEL, 0, 0);
                        if (row != LB_ERR && row >= 0 &&
                            row < static_cast<LRESULT>(state->saveSlotPaths.size())) {
                            state->selectedSavePath = state->saveSlotPaths[static_cast<size_t>(row)];
                            loadCareer(*state);
                        }
                    }
                    return 0;
                case IDC_NEW_CAREER_BUTTON:
                    startNewCareer(*state);
                    return 0;
                case IDC_LOAD_BUTTON:
                    loadCareer(*state);
                    return 0;
                case IDC_SAVE_BUTTON:
                    saveCareer(*state);
                    return 0;
                case IDC_SIMULATE_BUTTON:
                    simulateWeek(*state);
                    return 0;
                case IDC_VALIDATE_BUTTON:
                    validateSystem(*state);
                    return 0;
                case IDC_DISPLAY_MODE_BUTTON:
                    cycleDisplayMode(*state);
                    return 0;
                case IDC_FRONT_MENU_BUTTON:
                    openFrontendMenu(*state);
                    return 0;
                case IDC_MENU_CONTINUE_BUTTON:
                    continueCareer(*state);
                    return 0;
                case IDC_MENU_PLAY_BUTTON: {
                    // FOOTBALLITO_NEW_CAREER_CATALOG_1301
                    // Preparar los clubes oficiales sin modificar la carrera activa.
                    state->newCareerCatalog.initializeLeague(true);

                    const std::vector<std::pair<std::string, int>> expected = {
                        {"primera division", 16},
                        {"primera b", 16},
                        {"segunda division", 14},
                        {"tercera division a", 14},
                        {"tercera division b", 28}
                    };

                    std::vector<DivisionInfo> officialDivisions;
                    bool validCatalog = true;

                    for (const auto& requirement : expected) {
                        bool divisionFound = false;

                        for (const auto& division : state->newCareerCatalog.divisions) {
                            if (division.id == requirement.first) {
                                officialDivisions.push_back(division);
                                divisionFound = true;
                                break;
                            }
                        }

                        if (!divisionFound) validCatalog = false;

                        const auto teams =
                            state->newCareerCatalog.getDivisionTeams(requirement.first);

                        if (static_cast<int>(teams.size()) != requirement.second) {
                            validCatalog = false;
                        }

                        for (const Team* team : teams) {
                            if (team && (team->name == "Deportes Melipilla" ||
                                         team->name == "San Antonio Unido")) {
                                validCatalog = false;
                            }
                        }
                    }

                    if (!validCatalog) {
                        dialogs::message(
                            state->window,
                            L"Las ligas de 2026 no coinciden con los equipos esperados. Revisa los archivos de datos.",
                            gameWindowTitle().c_str(),
                            MB_OK | MB_ICONWARNING
                        );
                        return 0;
                    }

                    // Mostrar solo las cinco ligas oficiales, no la experimental.
                    state->newCareerCatalog.divisions = officialDivisions;
                    setCurrentPage(*state, GuiPage::NewCareer);
                    setStatus(*state, "Elige division, club y nombre del manager para comenzar.");
                    if (state->divisionCombo) SetFocus(state->divisionCombo);
                    return 0;
                }
                case IDC_MENU_SETTINGS_BUTTON:
                    openSettingsMenu(*state);
                    return 0;
                case IDC_MENU_LOAD_BUTTON:
                    if (state->currentPage == GuiPage::Saves) loadCareer(*state);
                    else openSavesPage(*state);
                    return 0;
                case IDC_MENU_DELETE_SAVE_BUTTON:
                    if (state->currentPage == GuiPage::Saves) deleteCareerSave(*state);
                    else openSavesPage(*state);
                    return 0;
                case IDC_MENU_CREDITS_BUTTON:
                    openCreditsPage(*state);
                    return 0;
                case IDC_MENU_EXIT_BUTTON:
                    DestroyWindow(state->window);
                    return 0;
                case IDC_MENU_BACK_BUTTON:
                    openFrontendMenu(*state);
                    return 0;
                case IDC_MENU_VOLUME_BUTTON:
                    cycleFrontendVolume(*state);
                    return 0;
                case IDC_MENU_DIFFICULTY_BUTTON:
                    cycleFrontendDifficulty(*state);
                    return 0;
                case IDC_MENU_SPEED_BUTTON:
                    cycleFrontendSimulationSpeed(*state);
                    return 0;
                case IDC_MENU_SIMULATION_BUTTON:
                    cycleFrontendSimulationMode(*state);
                    return 0;
                case IDC_MENU_LANGUAGE_BUTTON:
                    cycleFrontendLanguage(*state);
                    return 0;
                case IDC_MENU_TEXT_SPEED_BUTTON:
                    cycleFrontendTextSpeed(*state);
                    return 0;
                case IDC_MENU_VISUAL_BUTTON:
                    cycleFrontendVisualProfile(*state);
                    return 0;
                case IDC_MENU_MUSICMODE_BUTTON:
                    cycleFrontendMenuMusicMode(*state);
                    return 0;
                case IDC_MENU_AUDIOFADE_BUTTON:
                    toggleFrontendAudioFade(*state);
                    return 0;
                case IDC_MENU_APPLY_SETTINGS_BUTTON:
                    applyFrontendSettings(*state);
                    return 0;
                case IDC_MENU_RESET_SETTINGS_BUTTON:
                    restoreFrontendSettings(*state);
                    return 0;
                case IDC_EMPTY_NEW_BUTTON:
                    startNewCareer(*state);
                    return 0;
                case IDC_EMPTY_LOAD_BUTTON:
                    loadCareer(*state);
                    return 0;
                case IDC_EMPTY_VALIDATE_BUTTON:
                    validateSystem(*state);
                    return 0;
                case IDC_PAGE_DASHBOARD_BUTTON:
                case IDC_PAGE_SQUAD_BUTTON:
                case IDC_PAGE_TACTICS_BUTTON:
                case IDC_PAGE_CALENDAR_BUTTON:
                case IDC_PAGE_LEAGUE_BUTTON:
                case IDC_PAGE_TRANSFERS_BUTTON:
                case IDC_PAGE_FINANCES_BUTTON:
                case IDC_PAGE_YOUTH_BUTTON:
                case IDC_PAGE_BOARD_BUTTON:
                case IDC_PAGE_NEWS_BUTTON:
                    setCurrentPage(*state, pageForControlId(static_cast<int>(LOWORD(wParam))));
                    return 0;
                case IDC_SCOUT_BUTTON:
                    runScoutingAction(*state);
                    return 0;
                case IDC_SHORTLIST_BUTTON:
                    runShortlistAction(*state);
                    return 0;
                case IDC_FOLLOW_SHORTLIST_BUTTON:
                    runFollowShortlistAction(*state);
                    return 0;
                case IDC_BUY_BUTTON:
                    if (state->currentPage == GuiPage::Tactics) {
                        applyTacticsLineup(*state);
                    } else {
                        runBuyAction(*state);
                    }
                    return 0;
                case IDC_PRECONTRACT_BUTTON:
                    runPreContractAction(*state);
                    return 0;
                case IDC_LOAN_BUTTON:
                    if (state->currentPage == GuiPage::Tactics) {
                        setSelectedTacticPlayerRole(*state, "Titular");
                    } else {
                        runLoanAction(*state);
                    }
                    return 0;
                case IDC_RENEW_BUTTON:
                    if (state->currentPage==GuiPage::League || state->currentPage==GuiPage::Calendar) {
                        dialogs::showCups(*state);
                    } else if (state->currentPage == GuiPage::Tactics) {
                        setSelectedTacticPlayerRole(*state, "Suplente");
                    } else {
                        runRenewAction(*state);
                    }
                    return 0;
                case IDC_SELL_BUTTON:
                    if (state->currentPage == GuiPage::Tactics) {
                        setSelectedTacticPlayerRole(*state, "Fuera");
                    } else {
                        runSellAction(*state);
                    }
                    return 0;
                case IDC_PLAN_BUTTON:
                    if (state->currentPage == GuiPage::Tactics) {
                        autoSelectTacticsLineup(*state);
                    } else {
                        runPlanAction(*state);
                    }
                    return 0;
                case IDC_INSTRUCTION_BUTTON:
                    runInstructionAction(*state);
                    return 0;
                case IDC_YOUTH_UPGRADE_BUTTON:
                    runUpgradeAction(*state, ClubUpgrade::Youth, "Cantera");
                    return 0;
                case IDC_TRAINING_UPGRADE_BUTTON:
                    runUpgradeAction(*state, ClubUpgrade::Training, "Entrenamiento");
                    return 0;
                case IDC_SCOUTING_UPGRADE_BUTTON:
                    runUpgradeAction(*state, ClubUpgrade::Scouting, "Scouting");
                    return 0;
                case IDC_STADIUM_UPGRADE_BUTTON:
                    runUpgradeAction(*state, ClubUpgrade::Stadium, "Estadio");
                    return 0;
                default:
                    break;
            }
            break;
        case kGuiPageTransitionMessage:
            if (state) {
                // FOOTBALLITO_1454Q14H9_EVITAR_REFRESCO_DUPLICADO
                // El cambio de pagina ya se realizo en queuePageTransition().
                // Consumir solo el aviso vigente, sin repintar ni revertir la navegacion.
                if (state->pageChangeQueued &&
                    state->queuedPage == static_cast<GuiPage>(static_cast<int>(wParam))) {
                    state->pageChangeQueued = false;
                }
                return 0;
            }
            break;
        case kGuiSimulationProgressMessage:
            if (state) {
                handleSimulationProgress(*state, lParam);
                return 0;
            }
            break;
        case kGuiLiveMatchStateMessage:
            if (state) {
                handleLiveMatchState(*state, lParam);
                return 0;
            }
            break;
        case kGuiIncomingOfferMessage:
            if (state) {
                handleIncomingOfferDecision(*state, lParam);
                return 0;
            }
            break;
        case kGuiManagerJobMessage:
            if (state) {
                handleManagerJobDecision(*state, lParam);
                return 0;
            }
            break;        case kGuiSimulationCompleteMessage:
            if (state) {
                completeSimulationWeek(*state, lParam);
                return 0;
            }
            break;
        case WM_KEYDOWN:
            if (state) {
                if (state->currentPage == GuiPage::NewCareer && wParam == VK_ESCAPE) {
                    openFrontendMenu(*state);
                    return 0;
                }
                if (isFrontMenuPage(state->currentPage) && wParam == VK_ESCAPE) {
                    if (state->currentPage == GuiPage::Settings || state->currentPage == GuiPage::Credits || state->currentPage == GuiPage::Saves) {
                        openFrontendMenu(*state);
                        return 0;
                    }
                }
                if (state->maxPageScrollY > 0) {
                    switch (wParam) {
                        case VK_PRIOR:
                            if (scrollViewportBy(*state, -pageScrollJump(*state))) return 0;
                            break;
                        case VK_NEXT:
                            if (scrollViewportBy(*state, pageScrollJump(*state))) return 0;
                            break;
                        case VK_HOME:
                            if (scrollViewportTo(*state, 0)) return 0;
                            break;
                        case VK_END:
                            if (scrollViewportTo(*state, state->maxPageScrollY)) return 0;
                            break;
                        default:
                            break;
                    }
                }
            }
            break;
        // FOOTBALLITO_LIVE2D_1454Q6
        case WM_TIMER:
            if (wParam == kWheelTimer && state) {
                advanceWheelScroll(*state);
                return 0;
            }
            if (wParam == 0x4D32) {
                if (state && state->simulationProgressActive) {
                    auto& match = state->matchCenter;
                    const DWORD now = GetTickCount();
                    const int elapsedMs = static_cast<int>(now - match.lastAnimationTick);
                    match.lastAnimationTick = now;
                    if (match.live) syncStadiumAudio(*state);
                    if (match.controls.replaying) {
                        match.controls.replayFrame += elapsedMs;
                        if (match.controls.replayFrame >= 3500)
                            finishMatchReplay(*state);
                        else InvalidateRect(hwnd,&match.visualPitchRect,FALSE);
                        return 0;
                    }
                    if (!state->matchCenter.paused &&
                        state->simulationProgressPhase.rfind("EN VIVO |", 0) == 0) {
                        // Detener renderizado tras la llegada al vestuario.
                        const int start = state->matchCenter.halftimeStartFrame;
                        if (start < 0 || state->matchCenter.animationFrame - start < 16) {
                            footballito_match_playback_1454q14d4::tick(
                                match.animationFrame, match.animationFraction, elapsedMs,
                                match.animationIntervalMs, match.playbackSpeed);
                            // FOOTBALLITO_PARTIAL_PAINT_1454Q10B
                            const RECT& field = state->matchCenter.visualPitchRect;
                            // Al cerrar la escena tambien cambian reloj, marcador y cronologia.
                            const bool pitchOnly = !state->matchCenter.refreshMatchPanels &&
                                field.right > field.left && field.bottom > field.top;
                            InvalidateRect(hwnd, pitchOnly ? &field : nullptr, FALSE);
                        }
                    }
                } else {
                    KillTimer(hwnd, 0x4D32);
                }
                return 0;
            }
            break;
        // FOOTBALLITO_FRAMECACHE_1454Q9
        case WM_PAINT:
            if (state) {
                PAINTSTRUCT paint{};
                HDC hdc = BeginPaint(hwnd, &paint);
                // Pintar el area afectada en memoria antes de mostrarla, tambien en carrera.
                const RECT& dirty = paint.rcPaint;
                HDC buffer = isCareerPage(state->currentPage) || state->currentPage == GuiPage::NewCareer ||
                             state->simulationProgressActive
                    ? windowPaintBuffer(*state, hdc) : nullptr;
                const int saved = buffer ? SaveDC(buffer) : 0;
                if (saved != 0) {
                    IntersectClipRect(buffer, dirty.left, dirty.top, dirty.right, dirty.bottom);
                    paintWindowChrome(*state, buffer);
                    RestoreDC(buffer, saved);
                    BitBlt(hdc, dirty.left, dirty.top, dirty.right - dirty.left,
                           dirty.bottom - dirty.top, buffer, dirty.left, dirty.top, SRCCOPY);
                } else {
                    paintWindowChrome(*state, hdc);
                }
                EndPaint(hwnd,&paint);
                return 0;
            }
            break;
        case WM_DESTROY:
            if (state) {
                stopWheelScroll(*state);
                releasePaintBuffer(*state);
                cancelSimulationDecisionBridges(*state);
                shutdownMenuMusic(*state);
                // FOOTBALLITO_1454Q14H63_CLEANUP_NARROW_LIST
                if (state->calendarNarrowImageList) {
                    if (state->tableList && IsWindow(state->tableList) &&
                        ListView_GetImageList(state->tableList, LVSIL_SMALL) == state->calendarNarrowImageList) {
                        ListView_SetImageList(state->tableList, nullptr, LVSIL_SMALL);
                    }
                    ImageList_Destroy(state->calendarNarrowImageList);
                    state->calendarNarrowImageList = nullptr;
                }
                if (state->teamLogoImageList) ImageList_Destroy(state->teamLogoImageList);
                if (state->dashboardActionRowImageList) ImageList_Destroy(state->dashboardActionRowImageList);
                if (state->font) DeleteObject(state->font);
                if (state->titleFont) DeleteObject(state->titleFont);
                if (state->heroFont) DeleteObject(state->heroFont);
                if (state->sectionFont) DeleteObject(state->sectionFont);
                if (state->monoFont) DeleteObject(state->monoFont);
                if (state->backgroundBrush) DeleteObject(state->backgroundBrush);
                if (state->panelBrush) DeleteObject(state->panelBrush);
                if (state->headerBrush) DeleteObject(state->headerBrush);
                if (state->topBarBrush) DeleteObject(state->topBarBrush);
                if (state->shellBrush) DeleteObject(state->shellBrush);
                if (state->inputBrush) DeleteObject(state->inputBrush);
                if (state->mainMenuBackground) DeleteObject(state->mainMenuBackground);
                state->font = nullptr;
                state->titleFont = nullptr;
                state->heroFont = nullptr;
                state->sectionFont = nullptr;
                state->monoFont = nullptr;
                state->backgroundBrush = nullptr;
                state->panelBrush = nullptr;
                state->headerBrush = nullptr;
                state->topBarBrush = nullptr;
                state->shellBrush = nullptr;
                state->inputBrush = nullptr;
                state->mainMenuBackground = nullptr;
                state->teamLogoImageList = nullptr;
            }
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

}  // namespace gui_win32

int runGuiApp(GameSettings& settings) {
    gui_win32::enableHighDpiSupport();

    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_LISTVIEW_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&controls);

    gui_win32::AppState state;
    state.instance = GetModuleHandleW(nullptr);
    state.settings = settings;
    state.savedSettings = settings;
    global_search::PlayerSearchEngine::initialize(&state.career);

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = gui_win32::windowProc;
    windowClass.hInstance = state.instance;
    windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    windowClass.hIcon = static_cast<HICON>(LoadImageW(
        state.instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED));
    windowClass.hIconSm = static_cast<HICON>(LoadImageW(
        state.instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
    if (!windowClass.hIcon) {
        windowClass.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    }
    if (!windowClass.hIconSm) {
        windowClass.hIconSm = windowClass.hIcon;
    }
    windowClass.hbrBackground = nullptr;
    windowClass.lpszClassName = L"FootballManagerGuiWindow";
    RegisterClassExW(&windowClass);

    RECT workArea = gui_win32::primaryMonitorWorkArea();
    HWND window = CreateWindowExW(0,
                                  windowClass.lpszClassName,
                                  gui_win32::gameWindowTitle().c_str(),
                                  WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX |
                                  WS_VSCROLL | WS_CLIPCHILDREN,
                                  workArea.left,
                                  workArea.top,
                                  workArea.right - workArea.left,
                                  workArea.bottom - workArea.top,
                                  nullptr,
                                  nullptr,
                                  state.instance,
                                  &state);
    if (!window) {
        return 1;
    }

    gui_win32::dialogs::styleMain(window);
    ShowWindow(window, SW_MAXIMIZE);
    UpdateWindow(window);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        // FOOTBALLITO_TRANSFERS_DETAIL_WHEEL_303K
        // Scroll local del informe al situar el raton sobre el control.
        // No modificar la logica general de scroll ni los recortes.
        if (msg.message == WM_MOUSEWHEEL &&
            state.currentPage == gui_win32::GuiPage::Transfers &&
            state.detailEdit &&
            IsWindow(state.detailEdit) &&
            IsWindowVisible(state.detailEdit)) {
            RECT detailRect{};
            POINT cursor{};
            if (GetWindowRect(state.detailEdit, &detailRect) &&
                GetCursorPos(&cursor) &&
                PtInRect(&detailRect, cursor)) {
                const int delta = GET_WHEEL_DELTA_WPARAM(msg.wParam);
                if (delta != 0) {
                    const int magnitude = delta > 0 ? delta : -delta;
                    const int lines = std::max(1, MulDiv(3, magnitude, WHEEL_DELTA));
                    const LRESULT before =
                        SendMessageW(state.detailEdit, EM_GETFIRSTVISIBLELINE, 0, 0);
                    SendMessageW(state.detailEdit, EM_LINESCROLL, 0,
                                 delta > 0 ? -lines : lines);
                    const LRESULT after =
                        SendMessageW(state.detailEdit, EM_GETFIRSTVISIBLELINE, 0, 0);
                    if (after != before) {
                        continue;
                    }
                }
            }
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F11 && (msg.lParam & (1u << 30)) == 0) {
            gui_win32::cycleDisplayMode(state);
            continue;
        }
        if (gui_win32::handleCareerShortcut(state, msg)) {
            continue;
        }
        if (msg.message == WM_KEYDOWN && gui_win32::handleFrontMenuKey(state, msg.wParam)) {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    settings = state.settingsDirty ? state.savedSettings : state.settings;
    return static_cast<int>(msg.wParam);
}

#else

int runGuiApp(GameSettings&) {
    return 1;
}

#endif
