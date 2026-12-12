#include "gui/footballito_world_legacy_report_1454n8.h"
#include <map>
#include <cwctype>
#include <set>
#include <fstream>
#include "footballito_final_dashboard.h"
#ifdef _WIN32
#ifndef _WIN32_IE
#define _WIN32_IE 0x0700
#endif
#endif

#include "career/league_fixture_dates.h"
#include "io/save_manager.h"
#include "gui/gui_internal.h"
#include "gui/gui_audio.h"

#ifdef _WIN32

#include "competition/competition.h"
#include "career/career_runtime.h"
#include "career/game_events_system.h"
#include "engine/game_settings.h"
#include "simulation/match_engine.h"
#include "transfers/negotiation_system.h"
#include "utils/utils.h"

#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <iomanip>
#include <memory>
#include <mutex>
#include <sstream>
#include <utility>

namespace gui_win32 {

struct LiveMatchDecisionBridge {
    std::mutex mutex;
    std::condition_variable condition;
    match_engine::ManagerDecision decision;
    bool decisionReady = false;
    bool cancelled = false;
    bool paused = false;
    int playbackSpeed = 1;
};

struct IncomingOfferDecisionBridge {
    std::mutex mutex;
    std::condition_variable condition;
    IncomingOfferDecision decision{};
    bool decisionReady = false;
    bool cancelled = false;
};

struct ManagerJobDecisionBridge {
    std::mutex mutex;
    std::condition_variable condition;
    int selectedIndex = -1;
    bool decisionReady = false;
    bool cancelled = false;
};

namespace {

bool containsText(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

std::wstring buildValidationDialogText(const ValidationSuiteSummary& summary) {
    std::ostringstream out;
    out << "Resumen de validacion\n\n";
    out << "Fallos logicos: " << summary.logicFailureCount << "\n";
    out << "Errores de datos: " << summary.dataErrorCount << "\n";
    out << "Advertencias de datos: " << summary.dataWarningCount << "\n";

    int shown = 0;
    for (const auto& line : summary.lines) {
        if (!(containsText(line, "[FAIL]") || containsText(line, "[ERROR]") || containsText(line, "[WARNING]"))) {
            continue;
        }
        if (shown == 0) out << "\nIncidencias destacadas:";
        if (shown >= 6) {
            out << "\n- ... ver reporte completo en saves/roster_validation_report.txt";
            break;
        }
        out << "\n- " << line;
        ++shown;
    }

    if (shown == 0) {
        out << "\n\nNo se detectaron incidencias activas.";
    }
    out << "\n\nDetalle completo disponible en saves/roster_validation_report.txt";
    return utf8ToWide(out.str());
}

void showServiceMessages(AppState& state, const ServiceResult& result, const std::string& title) {
    if (result.messages.empty()) return;
    std::ostringstream out;
    for (size_t i = 0; i < result.messages.size(); ++i) {
        if (i) out << "\n";
        out << result.messages[i];
    }
    MessageBoxW(state.window,
                utf8ToWide(out.str()).c_str(),
                utf8ToWide(title).c_str(),
                MB_OK | (result.ok ? MB_ICONINFORMATION : MB_ICONWARNING));
}

void showLoadMessagesCompact(AppState& state, const ServiceResult& result, const std::string& title) {
    if (result.messages.empty()) return;

    int generatedTemporarySquads = 0;
    int warningLines = 0;
    std::string auditLine;
    std::vector<std::string> highlights;

    for (const auto& message : result.messages) {
        if (containsText(message, "se genera una base temporal para")) {
            generatedTemporarySquads++;
            continue;
        }
        if (containsText(message, "Errores: ") && containsText(message, "Advertencias:")) {
            auditLine = message;
            continue;
        }
        if (containsText(message, "roster_validation_report.txt")) {
            continue;
        }
        if (containsText(message, "[WARNING]") || containsText(message, "[ERROR]")) {
            warningLines++;
            if (highlights.size() < 3) highlights.push_back(message);
        }
    }

    const bool hasHardAuditErrors = containsText(auditLine, "Errores: ") && !containsText(auditLine, "Errores: 0");
    const bool hasUsefulSummary = generatedTemporarySquads > 0 || !auditLine.empty() || !highlights.empty();
    if (!hasUsefulSummary) return;
    if (generatedTemporarySquads == 0 && !hasHardAuditErrors) return;

    std::ostringstream out;
    out << result.messages.front();

    if (generatedTemporarySquads > 0) {
        out << "\n\nPlantillas temporales generadas: " << generatedTemporarySquads << ".";
    }
    if (!auditLine.empty()) {
        out << "\n" << auditLine;
    }
    if (!highlights.empty()) {
        out << "\n\nIncidencias destacadas:";
        for (const auto& line : highlights) {
            out << "\n- " << line;
        }
    }
    if (warningLines > static_cast<int>(highlights.size())) {
        out << "\n- ... y " << (warningLines - static_cast<int>(highlights.size())) << " incidencia(s) adicional(es).";
    }
    out << "\n\nDetalle completo disponible en saves/roster_validation_report.txt";

    MessageBoxW(state.window,
                utf8ToWide(out.str()).c_str(),
                utf8ToWide(title).c_str(),
                MB_OK | MB_ICONINFORMATION);
}

void recordCriticalGuiServiceEvent(const ServiceResult& result, const std::string& title) {
    if (result.ok) return;

    const std::string detail = result.messages.empty()
        ? "La accion del frontend fallo sin detalle adicional."
        : result.messages.back();

    career_events::EventNotificationSystem::recordEvent(
        career_events::EventType::ManagerAlert,
        "Accion critica: " + title,
        detail
    );
}

void finalizeAction(AppState& state,
                    const ServiceResult& result,
                    const std::string& title,
                    bool forceDialog = false) {
    recordCriticalGuiServiceEvent(result, title);

    if (result.ok) {
        syncCombosFromCareer(state);
        refreshAll(state);
    }
    if (!result.messages.empty()) {
        setStatus(state, result.messages.back());
    }
    if (!result.ok || forceDialog || result.messages.size() > 2) {
        showServiceMessages(state, result, title);
    }
}

bool dashboardShowsPostWeekDigest(const AppState& state) {
    return state.currentPage == GuiPage::Dashboard &&
           (state.currentModel.summary.content.find("Cierre post-semana") != std::string::npos ||
            state.currentModel.detail.content.find("Cierre post-semana") != std::string::npos);
}

void pumpGuiMessagesFor(int delay) {
    if (delay <= 0) return;

    const DWORD stopTime = GetTickCount() + static_cast<DWORD>(delay);
    MSG msg{};
    while (GetTickCount() < stopTime) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                PostQuitMessage(static_cast<int>(msg.wParam));
                return;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(4);
    }
}

void pulseFrontendTiming(AppState& state) {
    const int delay = game_settings::pageTransitionDelayMs(state.settings);
    if (delay <= 0) return;

    UpdateWindow(state.window);
    const DWORD stopTime = GetTickCount() + static_cast<DWORD>(delay);
    MSG msg{};
    while (GetTickCount() < stopTime) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                PostQuitMessage(static_cast<int>(msg.wParam));
                return;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(4);
    }
}

struct SimulationThreadArgs {
    HWND window = nullptr;
    Career career;
    GameSettings settings;
    std::shared_ptr<LiveMatchDecisionBridge> liveMatchDecisionBridge;
    std::shared_ptr<IncomingOfferDecisionBridge> incomingOfferDecisionBridge;
    std::shared_ptr<ManagerJobDecisionBridge> managerJobDecisionBridge;
};

struct SimulationJobResult {
    Career career;
    ServiceResult result;
    std::string managedTeamName;
};

struct SimulationProgressPayload {
    std::string phase;
    std::string detail;
    int percent = 0;
    std::vector<std::string> events;
};

struct IncomingOfferPayload {
    std::string playerName;
    std::string bidderName;
    long long offer = 0;
    long long maxOffer = 0;
    long long bidderBudget = 0;
    long long playerValue = 0;
};

enum {
    kOfferAcceptButton = 7401,
    kOfferNegotiateButton = 7402,
    kOfferRejectButton = 7403,
    kOfferCounterEdit = 7404
};

struct IncomingOfferDialogState {
    const IncomingOfferPayload* offer = nullptr;
    IncomingOfferDecision decision{};
    HWND counterEdit = nullptr;
    long long counterLimit = 0;
};

INT_PTR CALLBACK incomingOfferDialogProc(
    HWND dialog, UINT message, WPARAM wParam, LPARAM lParam) {

    auto* data = reinterpret_cast<IncomingOfferDialogState*>(
        GetWindowLongPtrW(dialog, DWLP_USER));

    if (message == WM_INITDIALOG) {
        data = reinterpret_cast<IncomingOfferDialogState*>(lParam);
        SetWindowLongPtrW(dialog, DWLP_USER, reinterpret_cast<LONG_PTR>(data));
        SetWindowTextW(dialog, L"Oferta de transferencia");

        RECT client{};
        GetClientRect(dialog, &client);
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

        auto addControl = [&](const wchar_t* className,
                              const std::wstring& label,
                              DWORD style,
                              int x, int y, int w, int h,
                              int id) -> HWND {
            HWND child = CreateWindowExW(
                0,
                className,
                label.c_str(),
                WS_CHILD | WS_VISIBLE | style,
                x, y, w, h,
                dialog,
                id ? reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)) : nullptr,
                reinterpret_cast<HINSTANCE>(
                    GetWindowLongPtrW(dialog, GWLP_HINSTANCE)),
                nullptr);

            if (child) {
                SendMessageW(child, WM_SETFONT,
                             reinterpret_cast<WPARAM>(font), TRUE);
            }
            return child;
        };

        const IncomingOfferPayload& offer = *data->offer;
        data->counterLimit = std::min(offer.maxOffer, offer.bidderBudget);

        addControl(L"STATIC",
                   L"Has recibido una oferta por un jugador.",
                   SS_LEFT, 18, 14, width - 36, 22, 0);

        addControl(L"STATIC",
                   L"Jugador: " + utf8ToWide(offer.playerName),
                   SS_LEFT, 18, 43, width - 36, 22, 0);

        addControl(L"STATIC",
                   L"Club comprador: " + utf8ToWide(offer.bidderName),
                   SS_LEFT, 18, 70, width - 36, 22, 0);

        addControl(L"STATIC",
                   L"Oferta recibida: $" + std::to_wstring(offer.offer),
                   SS_LEFT, 18, 97, width - 36, 22, 0);

        addControl(L"STATIC",
                   L"Valor del jugador: $" + std::to_wstring(offer.playerValue),
                   SS_LEFT, 18, 124, width - 36, 22, 0);

        addControl(L"STATIC",
                   L"Contraoferta máxima: $" +
                       std::to_wstring(data->counterLimit),
                   SS_LEFT, 18, 151, width - 36, 22, 0);

        addControl(L"STATIC",
                   L"Cantidad que deseas negociar:",
                   SS_LEFT, 18, 184, width - 36, 22, 0);

        data->counterEdit = addControl(
            L"EDIT",
            std::to_wstring(data->counterLimit),
            WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL | WS_TABSTOP,
            18, 211, width - 36, 27,
            kOfferCounterEdit);

        const int gap = 9;
        const int buttonWidth = (width - 36 - 2 * gap) / 3;
        const int buttonY = height - 48;

        addControl(L"BUTTON", L"Aceptar",
                   BS_PUSHBUTTON | WS_TABSTOP,
                   18, buttonY, buttonWidth, 30,
                   kOfferAcceptButton);

        HWND negotiateButton = addControl(
            L"BUTTON", L"Negociar",
            BS_PUSHBUTTON | WS_TABSTOP,
            18 + buttonWidth + gap, buttonY, buttonWidth, 30,
            kOfferNegotiateButton);

        addControl(L"BUTTON", L"Rechazar",
                   BS_PUSHBUTTON | WS_TABSTOP,
                   18 + (buttonWidth + gap) * 2,
                   buttonY, buttonWidth, 30,
                   kOfferRejectButton);

        if (data->counterLimit <= offer.offer) {
            EnableWindow(data->counterEdit, FALSE);
            EnableWindow(negotiateButton, FALSE);
        }

        return TRUE;
    }

    if (!data) return FALSE;

    if (message == WM_COMMAND) {
        const int id = LOWORD(wParam);

        if (id == kOfferAcceptButton) {
            data->decision.action = 1;
            EndDialog(dialog, IDOK);
            return TRUE;
        }

        if (id == kOfferRejectButton || id == IDCANCEL) {
            data->decision.action = 3;
            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }

        if (id == kOfferNegotiateButton) {
            wchar_t buffer[64]{};
            GetWindowTextW(data->counterEdit, buffer, 64);

            long long amount = 0;
            bool valid = false;

            try {
                std::wstring input(buffer);
                size_t parsed = 0;
                amount = std::stoll(input, &parsed, 10);
                valid = !input.empty() &&
                        parsed == input.size() &&
                        amount > data->offer->offer &&
                        amount <= data->counterLimit;
            } catch (...) {
                valid = false;
            }

            if (!valid) {
                MessageBoxW(
                    dialog,
                    L"La contraoferta debe superar la oferta actual "
                    L"y no exceder el máximo permitido.",
                    L"Cantidad no válida",
                    MB_OK | MB_ICONWARNING);
                return TRUE;
            }

            data->decision.action = 2;
            data->decision.counterOffer = amount;
            EndDialog(dialog, IDOK);
            return TRUE;
        }
    }

    if (message == WM_CLOSE) {
        data->decision.action = 3;
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }

    return FALSE;
}

struct ManagerJobPayload {
    std::string dismissedClub;
    std::vector<std::string> clubNames;
    std::vector<std::string> divisionNames;
};

struct ManagerJobDialogState {
    const ManagerJobPayload* payload = nullptr;
    HWND list = nullptr;
    int selectedIndex = -1;
};

enum {
    kManagerJobListId = 7451,
    kManagerJobAcceptId = 7452,
    kManagerJobRejectId = 7453
};

INT_PTR CALLBACK managerJobDialogProc(
    HWND dialog, UINT message, WPARAM wParam, LPARAM lParam) {

    if (message == WM_INITDIALOG) {
        auto* data = reinterpret_cast<ManagerJobDialogState*>(lParam);

        SetWindowLongPtrW(
            dialog, DWLP_USER, reinterpret_cast<LONG_PTR>(data));

        if (!data || !data->payload) {
            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }

        SetWindowTextW(dialog, L"Ofertas de trabajo - Footballito");

        RECT client{};
        GetClientRect(dialog, &client);

        const int width = client.right - client.left;
        const int height = client.bottom - client.top;

        HINSTANCE instance = reinterpret_cast<HINSTANCE>(
            GetWindowLongPtrW(dialog, GWLP_HINSTANCE));

        auto addControl = [&](LPCWSTR controlClass,
                              const std::wstring& label,
                              DWORD style,
                              int x, int y, int w, int h,
                              int id) -> HWND {
            return CreateWindowExW(
                0,
                controlClass,
                label.c_str(),
                WS_CHILD | WS_VISIBLE | style,
                x, y, w, h,
                dialog,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                instance,
                nullptr
            );
        };

        addControl(
            L"STATIC",
            data->payload->dismissedClub.empty()
                ? std::wstring(L"Sigues sin club. Estas son las nuevas ofertas de trabajo.")
                : std::wstring(L"La directiva de ") +
                      utf8ToWide(data->payload->dismissedClub) +
                      L" ha decidido despedirte.",
            SS_LEFT,
            18, 15, width - 36, 25, 0
        );

        addControl(
            L"STATIC",
            L"Selecciona el club donde deseas continuar tu carrera:",
            SS_LEFT,
            18, 44, width - 36, 23, 0
        );

        data->list = CreateWindowExW(
            WS_EX_CLIENTEDGE,
            L"LISTBOX",
            L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
            18, 75,
            width - 36,
            height - 145,
            dialog,
            reinterpret_cast<HMENU>(
                static_cast<INT_PTR>(kManagerJobListId)),
            instance,
            nullptr
        );

        if (!data->list) {
            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }

        for (size_t i = 0;
             i < data->payload->clubNames.size();
             ++i) {

            std::wstring division = L"Division no indicada";

            if (i < data->payload->divisionNames.size()) {
                division = utf8ToWide(
                    data->payload->divisionNames[i]);
            }

            const std::wstring label =
                utf8ToWide(data->payload->clubNames[i]) +
                L" (" + division + L")";

            SendMessageW(
                data->list,
                LB_ADDSTRING,
                0,
                reinterpret_cast<LPARAM>(label.c_str())
            );
        }

        if (!data->payload->clubNames.empty()) {
            SendMessageW(
                data->list,
                LB_SETCURSEL,
                0,
                0
            );
        }

        const int buttonWidth = (width - 46) / 2;
        const int buttonY = height - 52;

        HWND acceptButton = addControl(
            L"BUTTON",
            L"Elegir club",
            BS_DEFPUSHBUTTON | WS_TABSTOP,
            18, buttonY,
            buttonWidth, 32,
            kManagerJobAcceptId
        );

        addControl(
            L"BUTTON",
            L"Rechazar todas",
            BS_PUSHBUTTON | WS_TABSTOP,
            28 + buttonWidth, buttonY,
            buttonWidth, 32,
            kManagerJobRejectId
        );

        if (data->payload->clubNames.empty() && acceptButton) {
            EnableWindow(acceptButton, FALSE);
        }

        return TRUE;
    }

    auto* data = reinterpret_cast<ManagerJobDialogState*>(
        GetWindowLongPtrW(dialog, DWLP_USER));

    if (message == WM_COMMAND && data) {
        const int id = LOWORD(wParam);
        const int notification = HIWORD(wParam);

        const bool accept =
            id == kManagerJobAcceptId ||
            (id == kManagerJobListId &&
             notification == LBN_DBLCLK);

        if (accept && data->list) {
            const LRESULT selected = SendMessageW(
                data->list, LB_GETCURSEL, 0, 0);

            if (selected != LB_ERR &&
                selected >= 0 &&
                selected < static_cast<LRESULT>(
                    data->payload->clubNames.size())) {

                data->selectedIndex = static_cast<int>(selected);
                EndDialog(dialog, IDOK);
            }

            return TRUE;
        }

        if (id == kManagerJobRejectId || id == IDCANCEL) {
            data->selectedIndex = -1;
            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }
    }

    if (message == WM_CLOSE) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }

    return FALSE;
}

int showManagerJobDialog(
    AppState& state, const ManagerJobPayload& payload) {

    struct alignas(DWORD) DialogTemplate {
        DLGTEMPLATE header{};
        WORD menu = 0;
        WORD windowClass = 0;
        WORD title = 0;
    };

    DialogTemplate layout{};
    layout.header.style =
        WS_POPUP | WS_CAPTION | WS_SYSMENU |
        DS_MODALFRAME | DS_CENTER;

    layout.header.cdit = 0;
    layout.header.cx = 390;
    layout.header.cy = 270;

    ManagerJobDialogState data;
    data.payload = &payload;

    const INT_PTR result = DialogBoxIndirectParamW(
        state.instance,
        &layout.header,
        state.window,
        managerJobDialogProc,
        reinterpret_cast<LPARAM>(&data)
    );

    return result == IDOK ? data.selectedIndex : -1;
}
IncomingOfferDecision showIncomingOfferDialog(
    AppState& state, const IncomingOfferPayload& offer) {

    struct alignas(DWORD) DialogTemplate {
        DLGTEMPLATE header{};
        WORD menu = 0;
        WORD windowClass = 0;
        WORD title = 0;
    };

    DialogTemplate layout{};
    layout.header.style =
        WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER;
    layout.header.cdit = 0;
    layout.header.cx = 315;
    layout.header.cy = 205;

    IncomingOfferDialogState data;
    data.offer = &offer;
    data.decision.action = 3;

    DialogBoxIndirectParamW(
        state.instance,
        &layout.header,
        state.window,
        incomingOfferDialogProc,
        reinterpret_cast<LPARAM>(&data));

    return data.decision;
}

enum {
    kRenewalSubmitButton = 7501,
    kRenewalCounterButton = 7502,
    kRenewalCancelButton = 7503,
    kRenewalEditBase = 7520
};

struct RenewalContractDialogState {
    Career* career = nullptr;
    Team* team = nullptr;
    Player* player = nullptr;
    NegotiationPromise promise = NegotiationPromise::None;
    RenewalNegotiationSession session;
    RenewalNegotiationResponse lastResponse;
    HWND edits[7]{};
    HWND requestedLabels[7]{};
    HWND statusLabel = nullptr;
    HWND counterButton = nullptr;
    bool hasCounter = false;
    bool signedContract = false;
    ServiceResult result;
};

void fillRenewalContractEdits(
    RenewalContractDialogState& data,
    const ContractOffer& offer) {

    const long long values[7] = {
        offer.wage,
        offer.contractWeeks,
        offer.signingBonus,
        offer.agentFee,
        offer.loyaltyBonus,
        offer.appearanceBonus,
        offer.releaseClause
    };

    for (int i = 0; i < 7; ++i) {
        if (data.edits[i]) {
            SetWindowTextW(
                data.edits[i],
                std::to_wstring(values[i]).c_str()
            );
        }
    }
}

bool readRenewalContractEdit(
    HWND edit,
    long long& value) {

    wchar_t buffer[64]{};
    GetWindowTextW(edit, buffer, 64);

    try {
        const std::wstring input(buffer);
        size_t parsed = 0;

        value = std::stoll(input, &parsed, 10);

        return !input.empty() &&
               parsed == input.size() &&
               value >= 0;
    } catch (...) {
        return false;
    }
}

INT_PTR CALLBACK renewalContractDialogProc(
    HWND dialog,
    UINT message,
    WPARAM wParam,
    LPARAM lParam) {

    auto* data = reinterpret_cast<RenewalContractDialogState*>(
        GetWindowLongPtrW(dialog, DWLP_USER)
    );

    if (message == WM_INITDIALOG) {
        data = reinterpret_cast<RenewalContractDialogState*>(lParam);

        if (!data || !data->career ||
            !data->team || !data->player) {
            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }

        SetWindowLongPtrW(
            dialog,
            DWLP_USER,
            reinterpret_cast<LONG_PTR>(data)
        );

        SetWindowTextW(
            dialog,
            L"Footballito - Negociacion de renovacion"
        );

        RECT client{};
        GetClientRect(dialog, &client);

        const int width = client.right - client.left;
        const int height = client.bottom - client.top;

        HFONT font = static_cast<HFONT>(
            GetStockObject(DEFAULT_GUI_FONT)
        );

        auto addControl = [&](const wchar_t* className,
                              const std::wstring& title,
                              DWORD style,
                              int x, int y,
                              int w, int h,
                              int id) -> HWND {

            HWND child = CreateWindowExW(
                0,
                className,
                title.c_str(),
                WS_CHILD | WS_VISIBLE | style,
                x, y, w, h,
                dialog,
                id
                    ? reinterpret_cast<HMENU>(
                          static_cast<INT_PTR>(id))
                    : nullptr,
                reinterpret_cast<HINSTANCE>(
                    GetWindowLongPtrW(
                        dialog, GWLP_HINSTANCE)),
                nullptr
            );

            if (child) {
                SendMessageW(
                    child,
                    WM_SETFONT,
                    reinterpret_cast<WPARAM>(font),
                    TRUE
                );
            }

            return child;
        };

        addControl(
            L"STATIC",
            L"Jugador: " + utf8ToWide(data->player->name),
            SS_LEFT,
            18, 15, width - 36, 25, 0
        );

        addControl(
            L"STATIC",
            L"Club: " + utf8ToWide(data->team->name),
            SS_LEFT,
            18, 43, width - 36, 24, 0
        );

        addControl(
            L"STATIC",
            L"Rol prometido: " +
                utf8ToWide(data->session.requestedTerms.promisedRole),
            SS_LEFT,
            18, 71, width - 36, 24, 0
        );

        addControl(
            L"STATIC",
            L"Condicion",
            SS_LEFT,
            18, 103, 170, 22, 0
        );

        addControl(
            L"STATIC",
            L"Tu oferta",
            SS_LEFT,
            205, 103, 150, 22, 0
        );

        addControl(
            L"STATIC",
            L"Exigencia del agente",
            SS_LEFT,
            385, 103, width - 400, 22, 0
        );

        const wchar_t* labels[7] = {
            L"Salario semanal",
            L"Duracion (semanas)",
            L"Prima de firma",
            L"Comision del agente",
            L"Prima de fidelidad",
            L"Bonus por partido",
            L"Clausula de salida"
        };

        const ContractOffer& requested =
            data->session.requestedTerms;

        const long long values[7] = {
            requested.wage,
            requested.contractWeeks,
            requested.signingBonus,
            requested.agentFee,
            requested.loyaltyBonus,
            requested.appearanceBonus,
            requested.releaseClause
        };

        for (int i = 0; i < 7; ++i) {
            const int y = 133 + i * 35;

            addControl(
                L"STATIC",
                labels[i],
                SS_LEFT,
                18, y + 4, 175, 24, 0
            );

            data->edits[i] = addControl(
                L"EDIT",
                std::to_wstring(values[i]),
                WS_BORDER |
                    ES_NUMBER |
                    ES_AUTOHSCROLL |
                    WS_TABSTOP,
                205, y, 155, 27,
                kRenewalEditBase + i
            );

            data->requestedLabels[i] = addControl(
                L"STATIC",
                std::to_wstring(values[i]),
                SS_LEFT,
                385, y + 4, width - 400, 24, 0
            );
        }

        data->statusLabel = addControl(
            L"STATIC",
            L"Ronda 1 de 4. Modifica las condiciones "
            L"y presenta tu primera oferta.",
            SS_LEFT,
            18, height - 112, width - 36, 56, 0
        );

        const int gap = 8;
        const int buttonWidth = (width - 36 - gap * 2) / 3;
        const int buttonY = height - 47;

        addControl(
            L"BUTTON",
            L"Presentar oferta",
            BS_PUSHBUTTON | WS_TABSTOP,
            18, buttonY, buttonWidth, 30,
            kRenewalSubmitButton
        );

        data->counterButton = addControl(
            L"BUTTON",
            L"Aceptar contraoferta",
            BS_PUSHBUTTON | WS_TABSTOP,
            18 + buttonWidth + gap,
            buttonY,
            buttonWidth,
            30,
            kRenewalCounterButton
        );

        addControl(
            L"BUTTON",
            L"Retirarse",
            BS_PUSHBUTTON | WS_TABSTOP,
            18 + (buttonWidth + gap) * 2,
            buttonY,
            buttonWidth,
            30,
            kRenewalCancelButton
        );

        EnableWindow(data->counterButton, FALSE);

        return TRUE;
    }

    if (!data) return FALSE;

    if (message == WM_COMMAND) {
        const int id = LOWORD(wParam);

        if (id == kRenewalCancelButton || id == IDCANCEL) {
            withdrawRenewalNegotiation(data->session);
            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }

        if (id == kRenewalSubmitButton ||
            id == kRenewalCounterButton) {

            ContractOffer offer = data->session.requestedTerms;

            if (id == kRenewalCounterButton) {
                if (!data->hasCounter) return TRUE;
                offer = data->lastResponse.counterOffer;
            } else {
                long long values[7]{};

                for (int i = 0; i < 7; ++i) {
                    if (!readRenewalContractEdit(
                            data->edits[i], values[i])) {
                        MessageBoxW(
                            dialog,
                            L"Introduce cantidades enteras "
                            L"y no negativas.",
                            L"Oferta no valida",
                            MB_OK | MB_ICONWARNING
                        );
                        return TRUE;
                    }
                }

                if (values[1] < 26 || values[1] > 260) {
                    MessageBoxW(
                        dialog,
                        L"La duracion debe estar entre "
                        L"26 y 260 semanas.",
                        L"Duracion no valida",
                        MB_OK | MB_ICONWARNING
                    );
                    return TRUE;
                }

                offer.wage = values[0];
                offer.contractWeeks = static_cast<int>(values[1]);
                offer.signingBonus = values[2];
                offer.agentFee = values[3];
                offer.loyaltyBonus = values[4];
                offer.appearanceBonus = values[5];
                offer.releaseClause = values[6];
            }

            const RenewalNegotiationResponse response =
                submitRenewalNegotiationOffer(
                    *data->team,
                    *data->player,
                    data->session,
                    offer,
                    data->promise,
                    data->career->currentWeek
                );

            data->lastResponse = response;

            if (response.decision ==
                RenewalNegotiationDecision::Accepted) {

                data->result =
                    finalizeRenewalNegotiationService(
                        *data->career,
                        data->session,
                        data->promise
                    );

                if (data->result.ok) {
                    data->signedContract = true;
                    EndDialog(dialog, IDOK);
                    return TRUE;
                }

                std::string errorText;

                for (const std::string& line :
                     data->result.messages) {
                    if (!errorText.empty()) errorText += "\n";
                    errorText += line;
                }

                MessageBoxW(
                    dialog,
                    utf8ToWide(errorText).c_str(),
                    L"No se pudo firmar el contrato",
                    MB_OK | MB_ICONWARNING
                );

                SetWindowTextW(
                    data->statusLabel,
                    L"Acuerdo aceptado, pero la firma no "
                    L"se pudo completar. Puedes retirarte."
                );

                EnableWindow(
                    GetDlgItem(dialog, kRenewalSubmitButton),
                    FALSE
                );

                EnableWindow(data->counterButton, FALSE);

                return TRUE;
            }

            if (response.decision ==
                RenewalNegotiationDecision::CounterOffer) {

                data->hasCounter = true;

                fillRenewalContractEdits(
                    *data,
                    response.counterOffer
                );

                EnableWindow(data->counterButton, TRUE);

                const std::wstring status =
                    L"Siguiente ronda " +
                    std::to_wstring(data->session.round + 1) +
                    L" de " +
                    std::to_wstring(data->session.maxRounds) +
                    L". " +
                    utf8ToWide(response.message) +
                    L"\nSalario propuesto por el agente: $" +
                    std::to_wstring(
                        response.counterOffer.wage
                    );

                SetWindowTextW(
                    data->statusLabel,
                    status.c_str()
                );

                return TRUE;
            }

            if (!data->session.completed) {
                MessageBoxW(
                    dialog,
                    utf8ToWide(response.message).c_str(),
                    L"Oferta no valida",
                    MB_OK | MB_ICONWARNING
                );
                return TRUE;
            }

            MessageBoxW(
                dialog,
                utf8ToWide(response.message).c_str(),
                L"Negociacion terminada",
                MB_OK | MB_ICONINFORMATION
            );

            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }
    }

    if (message == WM_CLOSE) {
        withdrawRenewalNegotiation(data->session);
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }

    return FALSE;
}

struct RenewalContractDialogResult {
    bool signedContract = false;
    ServiceResult service;
};

RenewalContractDialogResult showRenewalContractDialog(
    AppState& state,
    Team& team,
    Player& player,
    NegotiationPromise promise) {

    struct alignas(DWORD) DialogTemplate {
        DLGTEMPLATE header{};
        WORD menu = 0;
        WORD windowClass = 0;
        WORD title = 0;
    };

    DialogTemplate layout{};

    layout.header.style =
        WS_POPUP |
        WS_CAPTION |
        WS_SYSMENU |
        DS_MODALFRAME |
        DS_CENTER;

    layout.header.cdit = 0;
    // Las dimensiones del dialogo se expresan en unidades
    // de dialogo de Windows, no en pixeles.
    layout.header.cx = 330;
    layout.header.cy = 255;

    RenewalContractDialogState data;
    data.career = &state.career;
    data.team = &team;
    data.player = &player;
    data.promise = promise;

    data.session = beginRenewalNegotiation(
        team,
        player,
        promise,
        state.career.currentWeek
    );

    const INT_PTR dialogResult = DialogBoxIndirectParamW(
        state.instance,
        &layout.header,
        state.window,
        renewalContractDialogProc,
        reinterpret_cast<LPARAM>(&data)
    );

    if (dialogResult == -1) {
        MessageBoxW(
            state.window,
            L"No se pudo abrir la ventana de negociacion.",
            L"Error de interfaz",
            MB_OK | MB_ICONERROR
        );
    }

    RenewalContractDialogResult outcome;
    outcome.signedContract = data.signedContract;
    outcome.service = data.result;

    return outcome;
}

enum {
    kClubTransferOfferButton = 7741,
    kClubTransferCounterButton = 7742,
    kClubTransferCancelButton = 7743,
    kClubTransferFeeEdit = 7750
};

struct ClubTransferDialogState {
    Career* career = nullptr;
    Team* buyer = nullptr;
    Team* seller = nullptr;
    const Player* player = nullptr;

    ClubTransferNegotiationSession session;
    ClubTransferNegotiationResponse lastResponse;

    HWND feeEdit = nullptr;
    HWND statusLabel = nullptr;
    HWND counterButton = nullptr;

    bool hasCounter = false;
    bool accepted = false;
};

INT_PTR CALLBACK clubTransferDialogProc(
    HWND dialog,
    UINT message,
    WPARAM wParam,
    LPARAM lParam) {

    auto* data = reinterpret_cast<ClubTransferDialogState*>(
        GetWindowLongPtrW(dialog, DWLP_USER)
    );

    if (message == WM_INITDIALOG) {
        data = reinterpret_cast<ClubTransferDialogState*>(
            lParam
        );

        if (!data ||
            !data->career ||
            !data->buyer ||
            !data->seller ||
            !data->player) {

            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }

        SetWindowLongPtrW(
            dialog,
            DWLP_USER,
            reinterpret_cast<LONG_PTR>(data)
        );

        SetWindowTextW(
            dialog,
            L"Footballito - Negociacion de traspaso"
        );

        RECT client{};
        GetClientRect(dialog, &client);

        const int width = client.right - client.left;
        const int height = client.bottom - client.top;

        HFONT font = static_cast<HFONT>(
            GetStockObject(DEFAULT_GUI_FONT)
        );

        auto addControl = [&](
            const wchar_t* className,
            const std::wstring& title,
            DWORD style,
            int x,
            int y,
            int w,
            int h,
            int id) -> HWND {

            HWND child = CreateWindowExW(
                0,
                className,
                title.c_str(),
                WS_CHILD | WS_VISIBLE | style,
                x, y, w, h,
                dialog,
                id
                    ? reinterpret_cast<HMENU>(
                          static_cast<INT_PTR>(id))
                    : nullptr,
                reinterpret_cast<HINSTANCE>(
                    GetWindowLongPtrW(
                        dialog, GWLP_HINSTANCE)),
                nullptr
            );

            if (child) {
                SendMessageW(
                    child,
                    WM_SETFONT,
                    reinterpret_cast<WPARAM>(font),
                    TRUE
                );
            }

            return child;
        };

        addControl(
            L"STATIC",
            L"Jugador: " +
                utf8ToWide(data->player->name),
            SS_LEFT,
            18, 15, width - 36, 25, 0
        );

        addControl(
            L"STATIC",
            L"Club vendedor: " +
                utf8ToWide(data->seller->name),
            SS_LEFT,
            18, 43, width - 36, 25, 0
        );

        addControl(
            L"STATIC",
            L"Precio solicitado: $" +
                std::to_wstring(
                    data->session.sellerDemand.transferFee),
            SS_LEFT,
            18, 72, width - 36, 25, 0
        );

        addControl(
            L"STATIC",
            L"Presupuesto disponible: $" +
                std::to_wstring(data->buyer->budget),
            SS_LEFT,
            18, 100, width - 36, 25, 0
        );

        addControl(
            L"STATIC",
            L"Tu oferta por el traspaso:",
            SS_LEFT,
            18, 138, 195, 26, 0
        );

        const long long openingFee =
            data->session.sellerDemand.transferFee -
            data->session.sellerDemand.transferFee / 4;

        data->feeEdit = addControl(
            L"EDIT",
            std::to_wstring(openingFee),
            WS_BORDER |
                ES_NUMBER |
                ES_AUTOHSCROLL |
                WS_TABSTOP,
            225, 133, width - 243, 28,
            kClubTransferFeeEdit
        );

        data->statusLabel = addControl(
            L"STATIC",
            L"Ronda 1 de 4. Presenta tu oferta "
            L"para comenzar la negociacion.",
            SS_LEFT,
            18, height - 123,
            width - 36, 66, 0
        );

        const int gap = 8;
        const int buttonWidth =
            (width - 36 - gap * 2) / 3;
        const int buttonY = height - 47;

        addControl(
            L"BUTTON",
            L"Presentar oferta",
            BS_PUSHBUTTON | WS_TABSTOP,
            18, buttonY, buttonWidth, 30,
            kClubTransferOfferButton
        );

        data->counterButton = addControl(
            L"BUTTON",
            L"Aceptar contraoferta",
            BS_PUSHBUTTON | WS_TABSTOP,
            18 + buttonWidth + gap,
            buttonY, buttonWidth, 30,
            kClubTransferCounterButton
        );

        addControl(
            L"BUTTON",
            L"Retirarse",
            BS_PUSHBUTTON | WS_TABSTOP,
            18 + (buttonWidth + gap) * 2,
            buttonY, buttonWidth, 30,
            kClubTransferCancelButton
        );

        EnableWindow(data->counterButton, FALSE);

        return TRUE;
    }

    if (!data) {
        return FALSE;
    }

    if (message == WM_COMMAND) {
        const int id = LOWORD(wParam);

        if (id == kClubTransferCancelButton ||
            id == IDCANCEL) {

            withdrawClubTransferNegotiation(
                data->session
            );

            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }

        if (id == kClubTransferOfferButton ||
            id == kClubTransferCounterButton) {

            long long amount = 0;

            if (id == kClubTransferCounterButton) {
                if (!data->hasCounter) {
                    return TRUE;
                }

                amount = data->lastResponse
                    .counterOffer.transferFee;

            } else {
                if (!readRenewalContractEdit(
                        data->feeEdit, amount) ||
                    amount <= 0) {

                    MessageBoxW(
                        dialog,
                        L"Introduce un importe entero "
                        L"y mayor que cero.",
                        L"Oferta no valida",
                        MB_OK | MB_ICONWARNING
                    );

                    return TRUE;
                }
            }

            TransferOffer offer;
            offer.transferFee = amount;

            const ClubTransferNegotiationResponse response =
                submitClubTransferNegotiationOffer(
                    *data->career,
                    *data->buyer,
                    *data->seller,
                    *data->player,
                    data->session,
                    offer
                );

            data->lastResponse = response;

            if (response.decision ==
                ClubTransferNegotiationDecision::Accepted) {

                data->accepted = true;

                const std::wstring acceptedText =
                    L"El club " +
                    utf8ToWide(data->seller->name) +
                    L" acepto tu oferta de $" +
                    std::to_wstring(
                        data->session.agreedTerms.transferFee
                    ) +
                    L".\nAhora puedes negociar "
                    L"el contrato del futbolista.";

                MessageBoxW(
                    dialog,
                    acceptedText.c_str(),
                    L"Oferta aceptada por el club",
                    MB_OK | MB_ICONINFORMATION
                );

                EndDialog(dialog, IDOK);
                return TRUE;
            }

            if (response.decision ==
                ClubTransferNegotiationDecision::CounterOffer) {

                data->hasCounter = true;

                SetWindowTextW(
                    data->feeEdit,
                    std::to_wstring(
                        response.counterOffer.transferFee
                    ).c_str()
                );

                EnableWindow(
                    data->counterButton, TRUE
                );

                const std::wstring status =
                    L"Siguiente ronda " +
                    std::to_wstring(data->session.round + 1) +
                    L" de " +
                    std::to_wstring(data->session.maxRounds) +
                    L". " +
                    utf8ToWide(response.message);

                SetWindowTextW(
                    data->statusLabel,
                    status.c_str()
                );

                return TRUE;
            }

            if (!data->session.completed) {
                MessageBoxW(
                    dialog,
                    utf8ToWide(response.message).c_str(),
                    L"Oferta no valida",
                    MB_OK | MB_ICONWARNING
                );

                return TRUE;
            }

            const std::wstring rejectionText =
                L"El club vendedor rechazo la oferta.\n" +
                utf8ToWide(response.message);

            MessageBoxW(
                dialog,
                rejectionText.c_str(),
                L"Oferta rechazada por el club",
                MB_OK | MB_ICONWARNING
            );

            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }
    }

    if (message == WM_CLOSE) {
        withdrawClubTransferNegotiation(
            data->session
        );

        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }

    return FALSE;
}

struct ClubTransferDialogResult {
    bool accepted = false;
    ClubTransferNegotiationSession session;
};

ClubTransferDialogResult showClubTransferDialog(
    AppState& state,
    Team& buyer,
    Team& seller,
    const Player& player) {

    ClubTransferDialogResult outcome;

    outcome.session = beginClubTransferNegotiation(
        state.career,
        buyer,
        seller,
        player
    );

    if (outcome.session.completed) {
        MessageBoxW(
            state.window,
            L"No se puede iniciar la negociacion "
            L"con este club.",
            L"Traspaso no disponible",
            MB_OK | MB_ICONWARNING
        );

        return outcome;
    }

    struct alignas(DWORD) DialogTemplate {
        DLGTEMPLATE header{};
        WORD menu = 0;
        WORD windowClass = 0;
        WORD title = 0;
    };

    DialogTemplate layout{};

    layout.header.style =
        WS_POPUP |
        WS_CAPTION |
        WS_SYSMENU |
        DS_MODALFRAME |
        DS_CENTER;

    layout.header.cdit = 0;
    layout.header.cx = 330;
    layout.header.cy = 210;

    ClubTransferDialogState data;

    data.career = &state.career;
    data.buyer = &buyer;
    data.seller = &seller;
    data.player = &player;
    data.session = outcome.session;

    const INT_PTR dialogResult =
        DialogBoxIndirectParamW(
            state.instance,
            &layout.header,
            state.window,
            clubTransferDialogProc,
            reinterpret_cast<LPARAM>(&data)
        );

    if (dialogResult == -1) {
        MessageBoxW(
            state.window,
            L"No se pudo abrir la ventana "
            L"de negociacion de traspaso.",
            L"Error de interfaz",
            MB_OK | MB_ICONERROR
        );
    }

    outcome.accepted =
        dialogResult == IDOK &&
        data.accepted &&
        data.session.completed &&
        data.session.accepted;

    outcome.session = data.session;

    return outcome;
}

enum {
    kPlayerTransferSubmitButton = 7801,
    kPlayerTransferCounterButton = 7802,
    kPlayerTransferCancelButton = 7803,
    kPlayerTransferEditBase = 7820
};

struct PlayerTransferDialogState {
    Career* career = nullptr;
    Team* buyer = nullptr;
    Team* seller = nullptr;
    const Player* player = nullptr;

    NegotiationPromise promise = NegotiationPromise::None;

    PlayerTransferNegotiationSession session;
    PlayerTransferNegotiationResponse lastResponse;

    HWND edits[7]{};
    HWND statusLabel = nullptr;
    HWND counterButton = nullptr;

    bool hasCounter = false;
    bool accepted = false;
};

void fillPlayerTransferContractEdits(
    PlayerTransferDialogState& data,
    const ContractOffer& offer) {

    const long long values[7] = {
        offer.wage,
        offer.contractWeeks,
        offer.signingBonus,
        offer.agentFee,
        offer.loyaltyBonus,
        offer.appearanceBonus,
        offer.releaseClause
    };

    for (int i = 0; i < 7; ++i) {
        if (data.edits[i]) {
            SetWindowTextW(
                data.edits[i],
                std::to_wstring(values[i]).c_str()
            );
        }
    }
}

INT_PTR CALLBACK playerTransferDialogProc(
    HWND dialog,
    UINT message,
    WPARAM wParam,
    LPARAM lParam) {

    auto* data = reinterpret_cast<PlayerTransferDialogState*>(
        GetWindowLongPtrW(dialog, DWLP_USER)
    );

    if (message == WM_INITDIALOG) {
        data = reinterpret_cast<PlayerTransferDialogState*>(
            lParam
        );

        if (!data ||
            !data->career ||
            !data->buyer ||
            !data->seller ||
            !data->player ||
            data->session.completed) {

            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }

        SetWindowLongPtrW(
            dialog,
            DWLP_USER,
            reinterpret_cast<LONG_PTR>(data)
        );

        SetWindowTextW(
            dialog,
            L"Footballito - Contrato del futbolista"
        );

        RECT client{};
        GetClientRect(dialog, &client);

        const int width = client.right - client.left;
        const int height = client.bottom - client.top;

        HFONT font = static_cast<HFONT>(
            GetStockObject(DEFAULT_GUI_FONT)
        );

        auto addControl = [&](
            const wchar_t* className,
            const std::wstring& title,
            DWORD style,
            int x,
            int y,
            int w,
            int h,
            int id) -> HWND {

            HWND child = CreateWindowExW(
                0,
                className,
                title.c_str(),
                WS_CHILD | WS_VISIBLE | style,
                x, y, w, h,
                dialog,
                id
                    ? reinterpret_cast<HMENU>(
                          static_cast<INT_PTR>(id))
                    : nullptr,
                reinterpret_cast<HINSTANCE>(
                    GetWindowLongPtrW(
                        dialog, GWLP_HINSTANCE)),
                nullptr
            );

            if (child) {
                SendMessageW(
                    child,
                    WM_SETFONT,
                    reinterpret_cast<WPARAM>(font),
                    TRUE
                );
            }

            return child;
        };

        addControl(
            L"STATIC",
            L"Jugador: " +
                utf8ToWide(data->player->name),
            SS_LEFT,
            18, 15, width - 36, 25, 0
        );

        addControl(
            L"STATIC",
            L"Procedencia: " +
                utf8ToWide(data->seller->name),
            SS_LEFT,
            18, 43, width - 36, 25, 0
        );

        addControl(
            L"STATIC",
            L"Rol prometido: " +
                utf8ToWide(
                    data->session.requestedTerms.promisedRole
                ),
            SS_LEFT,
            18, 71, width - 36, 25, 0
        );

        addControl(
            L"STATIC",
            L"Condicion",
            SS_LEFT,
            18, 104, 175, 24, 0
        );

        addControl(
            L"STATIC",
            L"Tu oferta",
            SS_LEFT,
            205, 104, 150, 24, 0
        );

        addControl(
            L"STATIC",
            L"Exigencia del agente",
            SS_LEFT,
            385, 104, width - 400, 24, 0
        );

        const wchar_t* labels[7] = {
            L"Salario semanal",
            L"Duracion (semanas)",
            L"Prima de firma",
            L"Comision del agente",
            L"Prima de fidelidad",
            L"Bonus por partido",
            L"Clausula de salida"
        };

        const ContractOffer& requested =
            data->session.requestedTerms;

        const long long values[7] = {
            requested.wage,
            requested.contractWeeks,
            requested.signingBonus,
            requested.agentFee,
            requested.loyaltyBonus,
            requested.appearanceBonus,
            requested.releaseClause
        };

        for (int i = 0; i < 7; ++i) {
            const int y = 132 + i * 35;

            addControl(
                L"STATIC",
                labels[i],
                SS_LEFT,
                18, y + 4, 175, 24, 0
            );

            data->edits[i] = addControl(
                L"EDIT",
                std::to_wstring(values[i]),
                WS_BORDER |
                    ES_NUMBER |
                    ES_AUTOHSCROLL |
                    WS_TABSTOP,
                205, y, 155, 27,
                kPlayerTransferEditBase + i
            );

            addControl(
                L"STATIC",
                std::to_wstring(values[i]),
                SS_LEFT,
                385, y + 4, width - 400, 24, 0
            );
        }

        data->statusLabel = addControl(
            L"STATIC",
            L"Ronda 1 de 4. Presenta tus condiciones "
            L"al representante del jugador.",
            SS_LEFT,
            18, height - 112,
            width - 36, 60, 0
        );

        const int gap = 8;
        const int buttonWidth =
            (width - 36 - gap * 2) / 3;
        const int buttonY = height - 47;

        addControl(
            L"BUTTON",
            L"Presentar oferta",
            BS_PUSHBUTTON | WS_TABSTOP,
            18, buttonY, buttonWidth, 30,
            kPlayerTransferSubmitButton
        );

        data->counterButton = addControl(
            L"BUTTON",
            L"Aceptar contraoferta",
            BS_PUSHBUTTON | WS_TABSTOP,
            18 + buttonWidth + gap,
            buttonY, buttonWidth, 30,
            kPlayerTransferCounterButton
        );

        addControl(
            L"BUTTON",
            L"Retirarse",
            BS_PUSHBUTTON | WS_TABSTOP,
            18 + (buttonWidth + gap) * 2,
            buttonY, buttonWidth, 30,
            kPlayerTransferCancelButton
        );

        EnableWindow(data->counterButton, FALSE);

        return TRUE;
    }

    if (!data) {
        return FALSE;
    }

    if (message == WM_COMMAND) {
        const int id = LOWORD(wParam);

        if (id == kPlayerTransferCancelButton ||
            id == IDCANCEL) {

            withdrawPlayerTransferNegotiation(
                data->session
            );

            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }

        if (id == kPlayerTransferSubmitButton ||
            id == kPlayerTransferCounterButton) {

            ContractOffer offer =
                data->session.requestedTerms;

            if (id == kPlayerTransferCounterButton) {
                if (!data->hasCounter) {
                    return TRUE;
                }

                offer = data->lastResponse.counterOffer;

            } else {
                long long values[7]{};

                for (int i = 0; i < 7; ++i) {
                    if (!readRenewalContractEdit(
                            data->edits[i], values[i])) {

                        MessageBoxW(
                            dialog,
                            L"Introduce cantidades enteras "
                            L"y no negativas.",
                            L"Oferta no valida",
                            MB_OK | MB_ICONWARNING
                        );

                        return TRUE;
                    }
                }

                if (values[0] <= 0 ||
                    values[1] < 26 ||
                    values[1] > 260 ||
                    values[6] <= 0) {

                    MessageBoxW(
                        dialog,
                        L"El salario y la clausula deben "
                        L"ser mayores que cero. "
                        L"La duracion debe estar entre "
                        L"26 y 260 semanas.",
                        L"Condiciones no validas",
                        MB_OK | MB_ICONWARNING
                    );

                    return TRUE;
                }

                offer.wage = values[0];
                offer.contractWeeks =
                    static_cast<int>(values[1]);
                offer.signingBonus = values[2];
                offer.agentFee = values[3];
                offer.loyaltyBonus = values[4];
                offer.appearanceBonus = values[5];
                offer.releaseClause = values[6];
            }

            const PlayerTransferNegotiationResponse response =
                submitPlayerTransferNegotiationOffer(
                    *data->career,
                    *data->buyer,
                    *data->seller,
                    *data->player,
                    data->session,
                    offer,
                    data->promise
                );

            data->lastResponse = response;

            if (response.decision ==
                PlayerTransferNegotiationDecision::Accepted) {

                data->accepted = true;

                const std::wstring acceptedText =
                    L"El representante de " +
                    utf8ToWide(data->player->name) +
                    L" acepto las condiciones.\n" +
                    L"Salario semanal: $" +
                    std::to_wstring(
                        data->session.agreedTerms.wage
                    ) +
                    L"\nDuracion del contrato: " +
                    std::to_wstring(
                        data->session.agreedTerms.contractWeeks
                    ) +
                    L" semanas.\nEl fichaje se formalizara "
                    L"despues de las validaciones finales.";

                MessageBoxW(
                    dialog,
                    acceptedText.c_str(),
                    L"Contrato aceptado por el jugador",
                    MB_OK | MB_ICONINFORMATION
                );

                EndDialog(dialog, IDOK);
                return TRUE;
            }

            if (response.decision ==
                PlayerTransferNegotiationDecision::CounterOffer) {

                data->hasCounter = true;

                fillPlayerTransferContractEdits(
                    *data,
                    response.counterOffer
                );

                EnableWindow(
                    data->counterButton,
                    TRUE
                );

                const std::wstring status =
                    L"Siguiente ronda " +
                    std::to_wstring(data->session.round + 1) +
                    L" de " +
                    std::to_wstring(data->session.maxRounds) +
                    L". " +
                    utf8ToWide(response.message) +
                    L"\nSalario solicitado: $" +
                    std::to_wstring(
                        response.counterOffer.wage
                    );

                SetWindowTextW(
                    data->statusLabel,
                    status.c_str()
                );

                return TRUE;
            }

            if (!data->session.completed) {
                MessageBoxW(
                    dialog,
                    utf8ToWide(response.message).c_str(),
                    L"Oferta no valida",
                    MB_OK | MB_ICONWARNING
                );

                return TRUE;
            }

            const std::wstring rejectionText =
                L"El representante rechazo el contrato.\n" +
                utf8ToWide(response.message);

            MessageBoxW(
                dialog,
                rejectionText.c_str(),
                L"Contrato rechazado por el jugador",
                MB_OK | MB_ICONWARNING
            );

            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }
    }

    if (message == WM_CLOSE) {
        withdrawPlayerTransferNegotiation(
            data->session
        );

        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }

    return FALSE;
}

struct PlayerTransferDialogResult {
    bool accepted = false;
    PlayerTransferNegotiationSession session;
};

PlayerTransferDialogResult showPlayerTransferDialog(
    AppState& state,
    Team& buyer,
    Team& seller,
    const Player& player,
    const ClubTransferNegotiationSession& clubSession,
    NegotiationProfile profile,
    NegotiationPromise promise) {

    PlayerTransferDialogResult outcome;

    outcome.session = beginPlayerTransferNegotiation(
        state.career,
        buyer,
        seller,
        player,
        clubSession,
        profile,
        promise
    );

    if (outcome.session.completed) {
        const std::string reason =
            outcome.session.rejectionReason.empty()
                ? "No es posible negociar el contrato."
                : outcome.session.rejectionReason;

        MessageBoxW(
            state.window,
            utf8ToWide(reason).c_str(),
            L"Contrato no disponible",
            MB_OK | MB_ICONWARNING
        );

        return outcome;
    }

    struct alignas(DWORD) DialogTemplate {
        DLGTEMPLATE header{};
        WORD menu = 0;
        WORD windowClass = 0;
        WORD title = 0;
    };

    DialogTemplate layout{};

    layout.header.style =
        WS_POPUP |
        WS_CAPTION |
        WS_SYSMENU |
        DS_MODALFRAME |
        DS_CENTER;

    layout.header.cdit = 0;
    layout.header.cx = 330;
    layout.header.cy = 345;

    PlayerTransferDialogState data;

    data.career = &state.career;
    data.buyer = &buyer;
    data.seller = &seller;
    data.player = &player;
    data.promise = promise;
    data.session = outcome.session;

    const INT_PTR dialogResult =
        DialogBoxIndirectParamW(
            state.instance,
            &layout.header,
            state.window,
            playerTransferDialogProc,
            reinterpret_cast<LPARAM>(&data)
        );

    if (dialogResult == -1) {
        MessageBoxW(
            state.window,
            L"No se pudo abrir la ventana "
            L"de negociacion contractual.",
            L"Error de interfaz",
            MB_OK | MB_ICONERROR
        );
    }

    outcome.accepted =
        dialogResult == IDOK &&
        data.accepted &&
        data.session.completed &&
        data.session.accepted;

    outcome.session = data.session;

    return outcome;
}

struct LiveMatchStatePayload {
    std::string homeTeam;
    std::string awayTeam;
    match_engine::InteractiveMatchState state;
    bool awaitingDecision = false;
};

struct SimulationWorkerProgressContext {
    HWND window = nullptr;
    GameSettings settings;
    int spinner = 0;
    std::vector<std::string> events;
    int lastPercent = 35;
    std::string currentPhase = "Partidos";
    int liveMatchMinute = 0;
    std::string liveHomeTeam;
    std::string liveAwayTeam;
    std::shared_ptr<LiveMatchDecisionBridge> liveMatchDecisionBridge;
    std::shared_ptr<IncomingOfferDecisionBridge> incomingOfferDecisionBridge;
    std::shared_ptr<ManagerJobDecisionBridge> managerJobDecisionBridge;
};

thread_local SimulationWorkerProgressContext* g_workerProgressContext = nullptr;

constexpr size_t kMaxSimulationProgressEvents = 4;
constexpr size_t kMaxSimulationProgressEventChars = 118;

std::string buildSimulationStatus(const GameSettings& settings, int spinnerIndex) {
    static const char spinner[] = "|/-\\";
    std::ostringstream status;
    status << "Simulando semana en modo "
           << game_settings::simulationModeLabel(settings.simulationMode)
           << " a velocidad "
           << game_settings::simulationSpeedLabel(settings.simulationSpeed)
           << " " << spinner[spinnerIndex % 4];
    return status.str();
}

std::string progressStatusLine(const std::string& phase, const std::string& detail, int percent) {
    std::ostringstream status;
    status << phase << " (" << clampValue(percent, 0, 100) << "%)";
    if (!detail.empty()) status << ": " << detail;
    return status.str();
}

void setSimulationProgress(AppState& state,
                           const std::string& phase,
                           const std::string& detail,
                           int percent,
                           const std::vector<std::string>& events = {}) {
    const bool wasActive = state.simulationProgressActive;
    state.simulationProgressActive = true;
    state.simulationProgressPhase = phase;
    state.simulationProgressDetail = detail;
    state.simulationProgressPercent = clampValue(percent, 0, 100);
    state.simulationProgressEvents = events;
    setStatus(state, progressStatusLine(phase, detail, state.simulationProgressPercent));
    if (state.window && IsWindow(state.window)) {
        if (!wasActive) layoutWindow(state);
        InvalidateRect(state.window, nullptr, TRUE);
        UpdateWindow(state.window);
    }
}

void clearSimulationProgress(AppState& state) {
    const bool wasActive = state.simulationProgressActive;
    state.simulationProgressActive = false;
    state.simulationProgressPhase.clear();
    state.simulationProgressDetail.clear();
    state.simulationProgressEvents.clear();
    state.simulationProgressPercent = 0;
    if (state.window && IsWindow(state.window)) {
        if (wasActive) layoutWindow(state);
        InvalidateRect(state.window, nullptr, TRUE);
    }
}

std::string managedTeamName(const Career& career) {
    return career.myTeam ? career.myTeam->name : std::string();
}

const Player* findManagedPlayer(const Career& career, const std::string& playerName) {
    if (!career.myTeam) return nullptr;
    for (const Player& player : career.myTeam->players) {
        if (player.name == playerName) return &player;
    }
    return nullptr;
}

std::string recommendedLoanDestination(const Career& career, const Player& player) {
    if (!career.myTeam) return "";
    const std::string role = normalizePosition(player.position);
    const Team* bestTeam = nullptr;
    int bestScore = -100000;
    for (const Team& candidate : career.allTeams) {
        if (&candidate == career.myTeam) continue;
        if (candidate.name == player.parentClub) continue;
        const int maxSquadSize = getCompetitionConfig(candidate.division).maxSquadSize;
        if (maxSquadSize > 0 && static_cast<int>(candidate.players.size()) >= maxSquadSize) continue;

        bool duplicateName = false;
        int sameRoleCount = 0;
        int sameRoleSkill = 0;
        for (const Player& squadPlayer : candidate.players) {
            if (squadPlayer.name == player.name) {
                duplicateName = true;
                break;
            }
            if (normalizePosition(squadPlayer.position) == role) {
                sameRoleCount++;
                sameRoleSkill += squadPlayer.skill;
            }
        }
        if (duplicateName) continue;

        const int averageRoleSkill = sameRoleCount == 0 ? 45 : sameRoleSkill / sameRoleCount;
        int score = 0;
        score += candidate.division == career.myTeam->division ? 10 : 0;
        score += std::max(0, player.skill - averageRoleSkill);
        score += std::max(0, 3 - sameRoleCount) * 8;
        score += std::max(0, 24 - static_cast<int>(candidate.players.size()));
        score += candidate.trainingFacilityLevel + candidate.youthFacilityLevel;
        if (!bestTeam || score > bestScore || (score == bestScore && candidate.name < bestTeam->name)) {
            bestTeam = &candidate;
            bestScore = score;
        }
    }
    return bestTeam ? bestTeam->name : std::string();
}

bool selectedTransferTarget(AppState& state, std::string& sellerTeamName, std::string& playerName) {
    int row = selectedListViewRow(state.tableList);
    if (row >= 0) {
        playerName = listViewText(state.tableList, row, 0);
        sellerTeamName = listViewText(state.tableList, row, 10);
        return !playerName.empty() && !sellerTeamName.empty();
    }
    playerName = state.selectedTransferPlayer;
    sellerTeamName = state.selectedTransferClub;
    return !playerName.empty() && !sellerTeamName.empty();
}

bool selectedManagedPlayerName(AppState& state, std::string& playerName) {
    int row = selectedListViewRow(state.squadList);
    if (row >= 0) {
        playerName = listViewText(state.squadList, row, 0);
        return !playerName.empty();
    }
    playerName = state.selectedPlayerName;
    return !playerName.empty();
}

Player* findMutablePlayer(Team& team, const std::string& playerName) {
    for (Player& player : team.players) {
        if (player.name == playerName) return &player;
    }
    return nullptr;
}

const Player* findPlayerInTeam(const Team& team, const std::string& playerName) {
    for (const Player& player : team.players) {
        if (player.name == playerName) return &player;
    }
    return nullptr;
}

NegotiationPromise guiPromiseForTarget(const Team& buyer, const Player& player) {
    const int avgSkill = buyer.getAverageSkill();
    if (player.skill >= avgSkill + 6) return NegotiationPromise::Starter;
    if (player.age <= 21 && player.potential >= player.skill + 9) return NegotiationPromise::Prospect;
    if (player.skill >= avgSkill - 2) return NegotiationPromise::Rotation;
    return NegotiationPromise::None;
}

NegotiationProfile guiTransferProfileForTarget(const Career& career, const Team& seller, const Player& player) {
    if (!career.myTeam) return NegotiationProfile::Balanced;
    const Team& buyer = *career.myTeam;
    const long long estimatedPackage = player.value + estimatedAgentFee(player, std::max(1LL, player.value)) +
                                       std::max(player.wage, wageDemandFor(player)) * 26;
    const bool keyUpgrade = player.skill >= buyer.getAverageSkill() + 6;
    const bool openMarket = player.contractWeeks <= 16 || player.wantsToLeave;
    const bool rivalryDeal = areRivalClubs(buyer, seller);
    if (keyUpgrade && buyer.budget >= estimatedPackage * 3 / 2) return NegotiationProfile::Safe;
    if (rivalryDeal && buyer.budget >= estimatedPackage * 2) return NegotiationProfile::Safe;
    if (openMarket || buyer.budget < estimatedPackage) return NegotiationProfile::Aggressive;
    return NegotiationProfile::Balanced;
}


void prependNegotiationPlan(ServiceResult& result,
                            NegotiationProfile profile,
                            NegotiationPromise promise,
                            const std::string& context) {
    std::string line = "Plan de negociacion GUI: perfil " + negotiationLabel(profile) +
                       " | promesa " + promiseLabel(promise);
    if (!context.empty()) line += " | " + context;
    result.messages.insert(result.messages.begin(), line + ".");
}

void relinkCareerPointers(Career& career, const std::string& teamName) {
    std::string divisionId = career.activeDivision;
    if (divisionId.empty() && !teamName.empty()) {
        if (Team* team = career.findTeamByName(teamName)) {
            divisionId = team->division;
        }
    }

    career.refreshActiveDivisionTeamLinks(divisionId);
    career.myTeam = teamName.empty() ? nullptr : career.findTeamByName(teamName);
}

void postSimulationProgress(HWND window,
                            const std::string& phase,
                            const std::string& detail,
                            int percent,
                            const std::vector<std::string>& events = {}) {
    if (!window || !IsWindow(window)) return;
    auto* payload = new SimulationProgressPayload{phase, detail, clampValue(percent, 0, 100), events};
    if (!PostMessageW(window, kGuiSimulationProgressMessage, 0, reinterpret_cast<LPARAM>(payload))) {
        delete payload;
    }
}

void postLiveMatchState(
    HWND window,
    const std::string& homeTeam,
    const std::string& awayTeam,
    const match_engine::InteractiveMatchState& state,
    bool awaitingDecision = false) {
    if (!window || !IsWindow(window)) return;
    auto* payload = new LiveMatchStatePayload{homeTeam, awayTeam, state, awaitingDecision};
    if (!PostMessageW(
            window,
            kGuiLiveMatchStateMessage,
            0,
            reinterpret_cast<LPARAM>(payload))) {
        delete payload;
    }
}

std::string compactSimulationEvent(const std::string& message) {
    std::string event = trim(message);
    if (event.empty()) return {};
    std::replace(event.begin(), event.end(), '\r', ' ');
    std::replace(event.begin(), event.end(), '\n', ' ');
    while (event.find("  ") != std::string::npos) {
        event.replace(event.find("  "), 2, " ");
    }
    if (event.size() > kMaxSimulationProgressEventChars) {
        event = event.substr(0, kMaxSimulationProgressEventChars - 3) + "...";
    }
    return event;
}

bool shouldShowSimulationEvent(const std::string& event) {
    if (event.empty()) return false;
    if (event.rfind("---", 0) == 0 || event.rfind("===", 0) == 0) return false;

    const std::string lower = toLower(event);
    return lower.find("simulando semana") != std::string::npos ||
           lower.find("[evento]") != std::string::npos ||
           lower.find("[mundo]") != std::string::npos ||
           lower.find("[staff]") != std::string::npos ||
           lower.find("[deuda]") != std::string::npos ||
           lower.find("[vestuario]") != std::string::npos ||
           lower.find("[directiva]") != std::string::npos ||
           lower.find("[hito]") != std::string::npos ||
           lower.find("finanzas semanales") != std::string::npos ||
           lower.find("oferta recibida") != std::string::npos ||
           lower.find("transferencia aceptada") != std::string::npos ||
           lower.find("contraoferta") != std::string::npos ||
           lower.find("contrato expirado") != std::string::npos ||
           lower.find("renovado.") != std::string::npos ||
           lower.find("deja el club") != std::string::npos ||
           lower.find("copa") != std::string::npos ||
           lower.find("campeon") != std::string::npos ||
           lower.find("logro desbloqueado") != std::string::npos ||
           lower.find("no hay calendario") != std::string::npos ||
           lower.find("semana invalida") != std::string::npos;
}

std::string simulationPhaseForEvent(const std::string& event) {
    const std::string lower = toLower(event);
    if (lower.find("finanzas") != std::string::npos ||
        lower.find("deuda") != std::string::npos ||
        lower.find("patrocinio") != std::string::npos) {
        return "Finanzas";
    }
    if (lower.find("mercado") != std::string::npos ||
        lower.find("oferta") != std::string::npos ||
        lower.find("transferencia") != std::string::npos ||
        lower.find("contraoferta") != std::string::npos ||
        lower.find("contrato") != std::string::npos ||
        lower.find("renovado") != std::string::npos) {
        return "Mercado";
    }
    if (lower.find("lesion") != std::string::npos ||
        lower.find("entrenamiento") != std::string::npos ||
        lower.find("vestuario") != std::string::npos ||
        lower.find("moral") != std::string::npos ||
        lower.find("staff") != std::string::npos ||
        lower.find("cantera") != std::string::npos) {
        return "Plantel";
    }
    if (lower.find("mundo") != std::string::npos ||
        lower.find("directiva") != std::string::npos ||
        lower.find("hito") != std::string::npos ||
        lower.find("cierre") != std::string::npos ||
        lower.find("logro") != std::string::npos) {
        return "Noticias";
    }
    return "Partidos";
}

int progressPercentForEventPhase(const std::string& phase, int fallback) {
    int phasePercent = 45;
    if (phase == "Plantel") phasePercent = 62;
    else if (phase == "Mercado") phasePercent = 70;
    else if (phase == "Finanzas") phasePercent = 78;
    else if (phase == "Noticias") phasePercent = 86;
    return clampValue(std::max(fallback, phasePercent), 0, 95);
}

int liveMatchMinuteDelayMs(const GameSettings& settings) {
    switch (settings.simulationSpeed) {
        case SimulationSpeed::Relaxed: return 5000;
        case SimulationSpeed::Standard: return 3300;
        case SimulationSpeed::Rapid: return 1000;
    }
    return 3300;
}

bool shouldShowLiveMatchEvent(const MatchEvent& event) {
    switch (event.type) {
        case MatchEventType::Shot:
        case MatchEventType::BigChance:
        case MatchEventType::Goal:
        case MatchEventType::Miss:
        case MatchEventType::Save:
        case MatchEventType::Foul:
        case MatchEventType::YellowCard:
        case MatchEventType::RedCard:
        case MatchEventType::Injury:
        case MatchEventType::Corner:
        case MatchEventType::Offside:
        case MatchEventType::Counterattack:
        case MatchEventType::TacticalChange:
        case MatchEventType::Substitution:
            return true;
        default:
            return false;
    }
}

std::string liveMatchEventText(const MatchEvent& event) {
    std::ostringstream out;
    out << event.minute << "' ";
    if (!event.teamName.empty()) out << event.teamName << ": ";

    if (!event.description.empty()) {
        out << event.description;
    } else if (!event.playerName.empty()) {
        out << event.playerName;
    } else {
        out << "Evento de partido";
    }

    return out.str();
}

struct LiveMatchTotals {
    int homeGoals = 0;
    int awayGoals = 0;
    int homeShots = 0;
    int homeShotsOnTarget = 0;
    int awayShotsOnTarget = 0;
    int awayShots = 0;
    int homeDangerousAttacks = 0;
    int awayDangerousAttacks = 0;
    int homeYellowCards = 0;
    int awayYellowCards = 0;
    int homeRedCards = 0;
    int awayRedCards = 0;
    int homeCorners = 0;
    int awayCorners = 0;
    double homeExpectedGoals = 0.0;
    double awayExpectedGoals = 0.0;
};

LiveMatchTotals liveMatchTotalsAtMinute(
    const std::vector<MatchEvent>& events,
    int minute) {

    LiveMatchTotals totals;

    for (const MatchEvent& event : events) {
        if (event.minute > minute) continue;

        totals.homeGoals += event.impact.homeGoalsDelta;
        totals.awayGoals += event.impact.awayGoalsDelta;
        totals.homeShots += event.impact.homeShotsDelta;
        totals.awayShots += event.impact.awayShotsDelta;
        totals.homeShotsOnTarget += event.impact.homeShotsOnTargetDelta;
        totals.awayShotsOnTarget += event.impact.awayShotsOnTargetDelta;
        totals.homeDangerousAttacks += event.impact.homeDangerousAttacksDelta;
        totals.awayDangerousAttacks += event.impact.awayDangerousAttacksDelta;
        totals.homeYellowCards += event.impact.homeYellowCardsDelta;
        totals.awayYellowCards += event.impact.awayYellowCardsDelta;
        totals.homeRedCards += event.impact.homeRedCardsDelta;
        totals.awayRedCards += event.impact.awayRedCardsDelta;
        totals.homeCorners += event.impact.homeCornersDelta;
        totals.awayCorners += event.impact.awayCornersDelta;
        totals.homeExpectedGoals += event.impact.homeExpectedGoalsDelta;
        totals.awayExpectedGoals += event.impact.awayExpectedGoalsDelta;
    }

    return totals;
}

void postWorkerLiveMatchState(
    const std::string& homeTeamName,
    const std::string& awayTeamName,
    const match_engine::InteractiveMatchState& state) {

    if (!g_workerProgressContext) return;

    SimulationWorkerProgressContext& progress =
        *g_workerProgressContext;

    if (!progress.window || !IsWindow(progress.window)) return;

    postLiveMatchState(progress.window, homeTeamName, awayTeamName, state);

    const bool newMatch =
        progress.liveHomeTeam != homeTeamName ||
        progress.liveAwayTeam != awayTeamName ||
        state.minute <= progress.liveMatchMinute;

    if (newMatch) {
        progress.liveMatchMinute = 0;
        progress.liveHomeTeam = homeTeamName;
        progress.liveAwayTeam = awayTeamName;
        progress.events.clear();
    }

    const int targetMinute =
        clampValue(state.minute, 0, 90);

    const int delayMs =
        liveMatchMinuteDelayMs(progress.settings);

    for (int minute = progress.liveMatchMinute + 1;
         minute <= targetMinute;
         ++minute) {

        if (!progress.window || !IsWindow(progress.window)) {
            return;
        }

        const LiveMatchTotals totals =
            liveMatchTotalsAtMinute(
                state.timelineEventsDetailed,
                minute);

        for (const MatchEvent& event :
             state.timelineEventsDetailed) {

            if (event.minute != minute ||
                !shouldShowLiveMatchEvent(event)) {
                continue;
            }

            const std::string eventText =
                liveMatchEventText(event);

            if (progress.events.empty() ||
                progress.events.back() != eventText) {

                progress.events.push_back(eventText);

                if (progress.events.size() >
                    kMaxSimulationProgressEvents) {

                    progress.events.erase(
                        progress.events.begin());
                }
            }
        }

        std::ostringstream phase;
        phase << "EN VIVO | "
              << minute << "' | "
              << homeTeamName << " "
              << totals.homeGoals
              << " - "
              << totals.awayGoals
              << " "
              << awayTeamName;

        std::ostringstream detail;
        detail << "Posesion "
               << state.homePossession << "%-"
               << state.awayPossession << "%"
               << " | Tiros "
               << totals.homeShots << "-"
               << totals.awayShots
               << " | Al arco "
               << totals.homeShotsOnTarget << "-"
               << totals.awayShotsOnTarget
               << " | xG "
               << std::fixed << std::setprecision(2)
               << totals.homeExpectedGoals << "-"
               << totals.awayExpectedGoals
               << " | Amarillas "
               << totals.homeYellowCards << "-"
               << totals.awayYellowCards
               << " | Corners "
               << totals.homeCorners << "-"
               << totals.awayCorners;

        if (minute == 45) {
            detail << " | DESCANSO";
        } else if (minute == 90) {
            detail << " | FINAL";
        }

        const int weeklyPercent =
            35 + (minute * 50 / 90);

        progress.lastPercent = weeklyPercent;

        postSimulationProgress(
            progress.window,
            phase.str(),
            detail.str(),
            weeklyPercent,
            progress.events);

        int remainingDelayMs = delayMs;

        while (remainingDelayMs > 0) {
            if (!progress.window || !IsWindow(progress.window)) {
                return;
            }

            bool paused = false;
            bool cancelled = false;
            int playbackSpeed = 1;

            if (progress.liveMatchDecisionBridge) {
                std::lock_guard<std::mutex> lock(
                    progress.liveMatchDecisionBridge->mutex);

                paused =
                    progress.liveMatchDecisionBridge->paused;

                cancelled =
                    progress.liveMatchDecisionBridge->cancelled;

                playbackSpeed = clampValue(
                    progress.liveMatchDecisionBridge->playbackSpeed,
                    1,
                    4);
            }

            if (cancelled) {
                return;
            }

            if (paused) {
                Sleep(40);
                continue;
            }

            const int sleepMs = std::min(
                40,
                std::max(
                    1,
                    (remainingDelayMs + playbackSpeed - 1) /
                        playbackSpeed));

            Sleep(static_cast<DWORD>(sleepMs));

            remainingDelayMs -=
                sleepMs * playbackSpeed;
        }
    }

    // FOOTBALLITO_ADDED_TIME_1454Q8
    // Mostrar 45+N / 90+N si hubo incidencias recientes.
    // No se generan goles ni eventos fuera del reloj del motor.
    if (targetMinute == 45 || targetMinute == 90) {
        int incidents = 0;
        for (const MatchEvent& ev : state.timelineEventsDetailed) {
            if (ev.minute < targetMinute - 14 || ev.minute > targetMinute) continue;
            const auto& imp = ev.impact;
            const int notable = imp.homeGoalsDelta + imp.awayGoalsDelta +
                imp.homeYellowCardsDelta + imp.awayYellowCardsDelta +
                imp.homeRedCardsDelta + imp.awayRedCardsDelta;
            if (notable > 0) {
                incidents += notable;
            } else {
                std::string description = ev.description;
                for (char& ch : description)
                    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
                if (description.find("lesion") != std::string::npos ||
                    description.find("lesión") != std::string::npos ||
                    description.find("sustit") != std::string::npos ||
                    description.find("cambio") != std::string::npos) {
                    ++incidents;
                }
            }
        }
        const int extraMinutes = std::min(4, (incidents + 1) / 2);
        if (extraMinutes > 0) {
            const LiveMatchTotals t = liveMatchTotalsAtMinute(
                state.timelineEventsDetailed, targetMinute);
            for (int extraMinute = 1; extraMinute <= extraMinutes; ++extraMinute) {
                if (!progress.window || !IsWindow(progress.window)) return;
                std::ostringstream clock;
                clock << "EN VIVO | " << targetMinute << "+" << extraMinute
                      << "' | " << homeTeamName << " " << t.homeGoals
                      << " - " << t.awayGoals << " " << awayTeamName;
                std::ostringstream detail;
                detail << "TIEMPO ANADIDO (PRESENTACION) " << extraMinute
                       << "/" << extraMinutes << " | Posesion "
                       << state.homePossession << "%-" << state.awayPossession
                       << "% | Tiros " << t.homeShots << "-" << t.awayShots
                       << " | Al arco " << t.homeShotsOnTarget << "-"
                       << t.awayShotsOnTarget << " | xG "
                       << std::fixed << std::setprecision(2)
                       << t.homeExpectedGoals << "-" << t.awayExpectedGoals
                       << " | Corners " << t.homeCorners << "-" << t.awayCorners;
                postSimulationProgress(progress.window, clock.str(), detail.str(),
                    progress.lastPercent, progress.events);
                // FOOTBALLITO_LATEPAUSE_1454Q12E: pausa real durante descuento visual.
                int addedRemainingMs = delayMs;
                while (addedRemainingMs > 0) {
                    if (!progress.window || !IsWindow(progress.window)) return;
                    bool paused = false;
                    bool cancelled = false;
                    int playbackSpeed = 1;
                    if (progress.liveMatchDecisionBridge) {
                        std::lock_guard<std::mutex> lock(progress.liveMatchDecisionBridge->mutex);
                        paused = progress.liveMatchDecisionBridge->paused;
                        cancelled = progress.liveMatchDecisionBridge->cancelled;
                        playbackSpeed = clampValue(progress.liveMatchDecisionBridge->playbackSpeed, 1, 4);
                    }
                    if (cancelled) return;
                    if (paused) { Sleep(40); continue; }
                    const int step = std::min(40, std::max(1,
                        (addedRemainingMs + playbackSpeed - 1) / playbackSpeed));
                    Sleep(static_cast<DWORD>(step));
                    addedRemainingMs -= step * playbackSpeed;
                }
            }
        }
    }

    progress.liveMatchMinute = targetMinute;

    if (targetMinute >= 90) {
        progress.liveMatchMinute = 0;
        progress.liveHomeTeam.clear();
        progress.liveAwayTeam.clear();
        progress.events.clear();
    }
}

IncomingOfferDecision waitForWorkerIncomingOfferDecision(
    const Career&,
    const Player& player,
    const Team& bidder,
    long long offer,
    long long maxOffer) {

    IncomingOfferDecision rejected;
    rejected.action = 3;

    if (!g_workerProgressContext) {
        return rejected;
    }

    SimulationWorkerProgressContext& progress = *g_workerProgressContext;
    auto bridge = progress.incomingOfferDecisionBridge;
    HWND window = progress.window;

    if (!bridge || !window || !IsWindow(window)) {
        return rejected;
    }

    std::unique_lock<std::mutex> lock(bridge->mutex);

    if (bridge->cancelled) {
        return rejected;
    }

    bridge->decision = rejected;
    bridge->decisionReady = false;

    auto* payload = new IncomingOfferPayload{
        player.name,
        bidder.name,
        offer,
        maxOffer,
        bidder.budget,
        player.value
    };

    if (!PostMessageW(
            window,
            kGuiIncomingOfferMessage,
            0,
            reinterpret_cast<LPARAM>(payload))) {
        delete payload;
        return rejected;
    }

    while (!bridge->decisionReady && !bridge->cancelled) {
        bridge->condition.wait_for(
            lock,
            std::chrono::milliseconds(100));

        if (!IsWindow(window)) {
            bridge->cancelled = true;
            break;
        }
    }

    if (bridge->cancelled || !bridge->decisionReady) {
        return rejected;
    }

    IncomingOfferDecision decision = bridge->decision;
    bridge->decisionReady = false;
    return decision;
}

int waitForWorkerManagerJobDecision(
    const Career& career,
    const std::vector<Team*>& jobs) {

    if (!g_workerProgressContext || jobs.empty()) {
        return -1;
    }

    SimulationWorkerProgressContext& progress =
        *g_workerProgressContext;

    auto bridge = progress.managerJobDecisionBridge;
    HWND window = progress.window;

    if (!bridge || !window || !IsWindow(window)) {
        return -1;
    }

    auto* payload = new ManagerJobPayload{};

    payload->dismissedClub =
        career.myTeam ? career.myTeam->name : std::string();

    for (Team* team : jobs) {
        payload->clubNames.push_back(
            team ? team->name : "Club no disponible");

        payload->divisionNames.push_back(
            team ? team->division : "");
    }

    std::unique_lock<std::mutex> lock(bridge->mutex);

    if (bridge->cancelled) {
        delete payload;
        return -1;
    }

    bridge->selectedIndex = -1;
    bridge->decisionReady = false;

    if (!PostMessageW(
            window,
            kGuiManagerJobMessage,
            0,
            reinterpret_cast<LPARAM>(payload))) {
        delete payload;
        return -1;
    }

    while (!bridge->decisionReady && !bridge->cancelled) {
        bridge->condition.wait_for(
            lock,
            std::chrono::milliseconds(100));

        if (!IsWindow(window)) {
            bridge->cancelled = true;
            break;
        }
    }

    if (bridge->cancelled || !bridge->decisionReady) {
        return -1;
    }

    const int selectedIndex = bridge->selectedIndex;
    bridge->decisionReady = false;

    if (selectedIndex < 0 ||
        selectedIndex >= static_cast<int>(jobs.size()) ||
        !jobs[static_cast<size_t>(selectedIndex)]) {
        return -1;
    }

    return selectedIndex;
}
match_engine::ManagerDecision waitForWorkerLiveMatchDecision(
    const match_engine::InteractiveMatchState& state) {
    if (!g_workerProgressContext) {
        return match_engine::ManagerDecision{};
    }

    SimulationWorkerProgressContext& progress =
        *g_workerProgressContext;

    auto bridge = progress.liveMatchDecisionBridge;
    if (!bridge || !progress.window || !IsWindow(progress.window)) {
        return match_engine::ManagerDecision{};
    }

    // FOOTBALLITO_TIMEFLOW_1454Q8
    // Evitar detenciones obligatorias cada 15 minutos sin alterar el motor.
    // El descanso del 45 se conserva; la pausa manual tiene prioridad.
    // FOOTBALLITO_QUEUED_TACTICS_1454Q9
    // Aplicar al llegar a un corte una orden configurada en pausa manual.
    if (state.minute != 45) {
        std::lock_guard<std::mutex> guard(bridge->mutex);
        if (!bridge->paused) {
            const bool staged = bridge->decision.changeTactics ||
                bridge->decision.changeInstruction ||
                bridge->decision.type == match_engine::ManagerDecisionType::Substitute;
            if (staged) {
                const auto queued = bridge->decision;
                bridge->decision = match_engine::ManagerDecision{};
                bridge->decisionReady = false;
                return queued;
            }
            return match_engine::ManagerDecision{};
        }
    }

    std::unique_lock<std::mutex> lock(bridge->mutex);
    // No descartar un ajuste realizado mientras el partido estaba pausado.
    if (!bridge->decision.changeTactics &&
        !bridge->decision.changeInstruction &&
        bridge->decision.type != match_engine::ManagerDecisionType::Substitute) {
        bridge->decision = match_engine::ManagerDecision{};
    }
    bridge->decisionReady = false;

    postLiveMatchState(
        progress.window,
        progress.liveHomeTeam,
        progress.liveAwayTeam,
        state,
        true);

    while (!bridge->decisionReady && !bridge->cancelled) {
        bridge->condition.wait_for(
            lock,
            std::chrono::milliseconds(100));

        if (!progress.window || !IsWindow(progress.window)) {
            bridge->cancelled = true;
            break;
        }
    }

    if (bridge->cancelled || !bridge->decisionReady) {
        return match_engine::ManagerDecision{};
    }

    match_engine::ManagerDecision decision = bridge->decision;
    bridge->decisionReady = false;
    return decision;
}

void postWorkerSimulationEvent(const std::string& message) {
    if (!g_workerProgressContext) return;

    SimulationWorkerProgressContext& progress = *g_workerProgressContext;
    const std::string event = compactSimulationEvent(message);
    if (!shouldShowSimulationEvent(event)) return;

    if (progress.events.empty() || progress.events.back() != event) {
        progress.events.push_back(event);
        if (progress.events.size() > kMaxSimulationProgressEvents) {
            progress.events.erase(progress.events.begin());
        }
    }

    const std::string phase = simulationPhaseForEvent(event);
    progress.currentPhase = phase;
    progress.lastPercent = progressPercentForEventPhase(phase, progress.lastPercent);
    postSimulationProgress(progress.window, phase, event, progress.lastPercent, progress.events);
}

void pumpWorkerSimulationProgress() {
    if (!g_workerProgressContext) return;

    SimulationWorkerProgressContext& progress = *g_workerProgressContext;
    const int sweep = (progress.spinner % 36);
    const int percent = std::max(progress.lastPercent, 35 + std::min(35, sweep));
    progress.lastPercent = percent;
    if ((progress.spinner % 8) == 0) {
        const std::string detail = progress.currentPhase == "Partidos"
            ? buildSimulationStatus(progress.settings, progress.spinner)
            : "Procesando actividades posteriores al partido.";
        postSimulationProgress(progress.window,
                               progress.currentPhase,
                               detail,
                               percent,
                               progress.events);
    }
    progress.spinner = (progress.spinner + 1) % 64;
}

DWORD WINAPI simulationThreadProc(LPVOID rawArgs) {
    std::unique_ptr<SimulationThreadArgs> args(static_cast<SimulationThreadArgs*>(rawArgs));
    if (!args) return 0;

    SimulationWorkerProgressContext progress;
    progress.window = args->window;
    progress.settings = args->settings;
    progress.liveMatchDecisionBridge = args->liveMatchDecisionBridge;
    progress.incomingOfferDecisionBridge = args->incomingOfferDecisionBridge;
    progress.managerJobDecisionBridge = args->managerJobDecisionBridge;
    g_workerProgressContext = &progress;
    const bool playingMatch =
        footballito_calendar::canPlayManagedLeagueMatchToday(
            args->career
        );

    postSimulationProgress(
        args->window,
        playingMatch ? "Partido" : "Calendario",
        playingMatch
            ? (game_settings::isDetailedSimulation(args->settings)
                   ? "Abriendo el Match Center..."
                   : "Simulando partido con el modo seleccionado...")
            : "Avanzando un dia del calendario...",
        35
    );

    CareerRuntimeContext runtime = currentCareerRuntimeContext();
    runtime.difficulty = args->settings.difficulty;
    if (game_settings::isDetailedSimulation(args->settings)) {
        runtime.presentation = WeekSimulationPresentation::MatchCenter;
        runtime.liveMatchState = postWorkerLiveMatchState;
        runtime.liveMatchDecision = waitForWorkerLiveMatchDecision;
    } else {
        runtime.presentation = WeekSimulationPresentation::Compact;
        runtime.liveMatchState = nullptr;
        runtime.liveMatchDecision = nullptr;
    }
    runtime.uiMessage = postWorkerSimulationEvent;
    runtime.idle = pumpWorkerSimulationProgress;
    runtime.incomingOfferDecision = waitForWorkerIncomingOfferDecision;
    runtime.managerJobSelection = waitForWorkerManagerJobDecision;
    ScopedCareerRuntimeContext scopedRuntime(runtime);
    ServiceResult result = playingMatch
        ? playScheduledCareerMatchService(args->career)
        : simulateCareerDayService(
              args->career,
              pumpWorkerSimulationProgress
          );
    postSimulationProgress(
        args->window,
        playingMatch ? "Partido completado" : "Actualizacion diaria",
        playingMatch
            ? "Registrando el resultado del encuentro."
            : "Actualizando los eventos correspondientes a la fecha.",
        88,
        progress.events
    );
    g_workerProgressContext = nullptr;

    const std::string teamName = managedTeamName(args->career);
    auto* payload = new SimulationJobResult{std::move(args->career), std::move(result), teamName};
    if (!args->window || !IsWindow(args->window) ||
        !PostMessageW(args->window, kGuiSimulationCompleteMessage, 0, reinterpret_cast<LPARAM>(payload))) {
        delete payload;
    }
    return 0;
}

void markSettingsDirty(AppState& state, const std::string& status) {
    state.settingsDirty = true;
    refreshCurrentPage(state);
    setStatus(state, status + " Pendiente: aplica o restaura los ajustes.");
}

}  // namespace

void startNewCareer(AppState& state) {
    if (state.career.divisions.empty()) {
        MessageBoxW(state.window, L"No se encontraron divisiones disponibles.", L"Football Manager", MB_OK | MB_ICONWARNING);
        return;
    }

    syncManagerNameFromUi(state);
    if (!check_game_ready(state)) {
        refreshCurrentPage(state);
        if (state.gameSetup.division.empty()) {
            SetFocus(state.divisionCombo);
        } else if (state.gameSetup.club.empty()) {
            SetFocus(state.teamCombo);
        } else {
            SetFocus(state.managerEdit);
        }
        setStatus(state, state.gameSetup.inlineMessage + (state.gameSetup.managerError.empty() ? std::string() : " " + state.gameSetup.managerError));
        return;
    }

    ServiceResult result = startCareerService(state.career,
                                              state.gameSetup.division,
                                              state.gameSetup.club,
                                              state.gameSetup.manager);
    if (result.ok) {
        game_settings::applyNewCareerDifficulty(state.career, state.settings);
        result.messages.push_back("Configuracion aplicada: " + game_settings::settingsSummary(state.settings) + ".");
    }
    if (!result.ok) {
        std::string message = result.messages.empty() ? "No se pudo iniciar la carrera." : result.messages.front();
        MessageBoxW(state.window, utf8ToWide(message).c_str(), L"Football Manager", MB_OK | MB_ICONWARNING);
        setStatus(state, message);
        refreshCurrentPage(state);
        return;
    }
    syncCombosFromCareer(state);
    state.selectedPlayerName.clear();
    state.selectedTransferPlayer.clear();
    setCurrentPage(state, GuiPage::Dashboard);
    setStatus(state, result.messages.empty()
                         ? (result.ok ? "Nueva carrera iniciada." : "No se pudo iniciar la carrera.")
                         : result.messages.back());
    if (!result.messages.empty() && result.messages.size() > 1) {
        showLoadMessagesCompact(state, result, "Nueva carrera");
    }
}

bool hasActiveUnemployedCareer(const Career& career) {
    const int profileIndex = career.activeHumanManagerIndex;

    return !career.myTeam &&
           profileIndex >= 0 &&
           profileIndex < static_cast<int>(career.humanManagers.size()) &&
           career.humanManagers[
               static_cast<size_t>(profileIndex)
           ].teamName.empty() &&
           career.getActiveTeamCount() > 0 &&
           !career.schedule.empty();
}

void continueCareer(AppState& state) {
    const Career& career = state.career;
    const bool unemployedCareer = hasActiveUnemployedCareer(career);

    if (career.myTeam || unemployedCareer) {
        pulseFrontendTiming(state);
        queuePageTransition(state, GuiPage::Dashboard);
        setStatus(
            state,
            unemployedCareer
                ? "Carrera sin club retomada desde memoria."
                : "Carrera activa retomada desde memoria."
        );
        return;
    }

    loadCareer(state);
}

void loadCareer(AppState& state) {
    pulseFrontendTiming(state);

    // FOOTBALLITO_SWITCH_CAREER_1454O5
    // Probar la nueva carrera sin alterar la carrera activa.
    const std::string originalPath =
        state.currentPage == GuiPage::Saves &&
        !state.selectedSavePath.empty()
            ? state.selectedSavePath
            : state.career.saveFile;

    Career candidate;
    candidate.saveFile = originalPath;

    ServiceResult result = loadCareerService(candidate);

    if (result.ok) {
        state.career = std::move(candidate);
    }

    bool recovered = false;
    std::string recoveredPath;

    // FOOTBALLITO_RECOVERY_GUI_1453K
    if (!result.ok) {
        Career backupProbe;
        backupProbe.saveFile = originalPath + ".bak";

        if (backupProbe.loadCareer()) {
            const int decision = MessageBoxW(
                state.window,
                L"No se pudo cargar la partida principal.\n\n"
                L"Se encontro un respaldo valido.\n\n"
                L"Quieres recuperarlo en una partida nueva?\n\n"
                L"La partida original y su .bak no se modificaran.",
                L"Footballito - Recuperacion de partida",
                MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2
            );

            if (decision == IDYES) {
                if (save_manager::recoverBackupCopy(
                        originalPath, "saves", recoveredPath)) {

                    Career recoveredCandidate;
                    recoveredCandidate.saveFile = recoveredPath;

                    ServiceResult recoveryResult =
                        loadCareerService(recoveredCandidate);

                    if (recoveryResult.ok) {
                        state.career = std::move(recoveredCandidate);
                        result = std::move(recoveryResult);
                        state.selectedSavePath = recoveredPath;
                        recovered = true;
                    } else {
                        MessageBoxW(
                            state.window,
                            L"Se creo una copia independiente, pero "
                            L"no se pudo cargar. Los archivos originales "
                            L"siguen intactos.",
                            L"Footballito - Recuperacion",
                            MB_OK | MB_ICONWARNING
                        );
                    }
                } else {
                    MessageBoxW(
                        state.window,
                        L"No se pudo crear la copia recuperada.\n"
                        L"El archivo original y su respaldo no "
                        L"se modificaron.",
                        L"Footballito - Recuperacion",
                        MB_OK | MB_ICONWARNING
                    );
                }
            }
        }
    }

    if (!result.ok) {
        std::string message = result.messages.empty()
            ? "No se pudo cargar la partida."
            : result.messages.front();

        MessageBoxW(
            state.window,
            utf8ToWide(message).c_str(),
            L"Football Manager",
            MB_OK | MB_ICONINFORMATION
        );

        setStatus(state, message);
        fillDivisionCombo(state, state.gameSetup.division);
        fillTeamCombo(state, state.gameSetup.division, state.gameSetup.club);
        refreshAll(state);
        return;
    }

    // FOOTBALLITO_SWITCH_VIEW_SYNC_1454O9
    // La carrera ya fue cargada: descartar modelos de la carrera anterior.
    state.selectedSavePath = state.career.saveFile;
    state.modelCache.clear();
    state.modelCacheSignatures.clear();

    // El club y la division de la nueva carrera deben sustituir la cabecera
    // antes de inferir la division desde los controles Win32 antiguos.
    if (state.career.myTeam) {
        state.gameSetup.division = state.career.myTeam->division;
        state.gameSetup.club = state.career.myTeam->name;
    } else {
        state.gameSetup.division = state.career.activeDivision;
        state.gameSetup.club.clear();
    }
    fillDivisionCombo(state, state.gameSetup.division);
    fillTeamCombo(state, state.gameSetup.division, state.gameSetup.club);
    syncCombosFromCareer(state);
    state.selectedPlayerName.clear();
    state.selectedTransferPlayer.clear();
    state.selectedTransferClub.clear();

    queuePageTransition(state, GuiPage::Dashboard);

    setStatus(
        state,
        result.messages.empty()
            ? "Carrera cargada."
            : result.messages.back()
    );

    if (recovered) {
        const std::string notice =
            "Partida recuperada correctamente:\n\n" +
            recoveredPath +
            "\n\nEl guardado original y su .bak "
            "permanecen intactos.";

        MessageBoxW(
            state.window,
            utf8ToWide(notice).c_str(),
            L"Footballito - Recuperacion completada",
            MB_OK | MB_ICONINFORMATION
        );
    }

    if (!result.messages.empty() && result.messages.size() > 1) {
        showLoadMessagesCompact(state, result, "Carga de carrera");
    }
}

void saveCareer(AppState& state) {
    if (!state.career.myTeam &&
        !hasActiveUnemployedCareer(state.career)) return;
    syncManagerNameFromUi(state);
    ServiceResult result = saveCareerService(state.career);
    refreshAll(state);

    // FOOTBALLITO_MANUAL_SAVE_FEEDBACK_1454Q14H177
    const std::string saveFeedback = result.messages.empty()
        ? (result.ok ? "Carrera guardada." : "No se pudo guardar la carrera.")
        : result.messages.back();

    setStatus(state, saveFeedback);

    if (!result.ok) {
        MessageBoxW(
            state.window,
            utf8ToWide(saveFeedback).c_str(),
            L"Error al guardar la carrera",
            MB_OK | MB_ICONWARNING
        );
    }
}

void deleteCareerSave(AppState& state) {
    if (state.career.myTeam ||
        hasActiveUnemployedCareer(state.career)) {
        MessageBoxW(state.window,
                    L"No se puede borrar un guardado mientras hay una carrera activa.",
                    L"Football Manager", MB_OK | MB_ICONWARNING);
        setStatus(state, "No se puede borrar un guardado con carrera activa.");
        return;
    }

    const bool validSelection =
        state.currentPage == GuiPage::Saves &&
        !state.selectedSavePath.empty() &&
        std::find(state.saveSlotPaths.begin(),
                  state.saveSlotPaths.end(),
                  state.selectedSavePath) != state.saveSlotPaths.end();

    if (!validSelection) {
        MessageBoxW(state.window,
                    L"Selecciona una partida valida antes de borrarla.",
                    L"Football Manager", MB_OK | MB_ICONWARNING);
        setStatus(state, "No hay una partida valida seleccionada.");
        return;
    }

    const std::string savePath = state.selectedSavePath;
    const std::string backupPath = savePath + ".bak";

    if (!pathExists(savePath)) {
        MessageBoxW(state.window, L"No se encontro el guardado seleccionado.",
                    L"Football Manager", MB_OK | MB_ICONWARNING);
        setStatus(state, "La partida seleccionada ya no existe.");
        refreshAll(state);
        return;
    }

    const bool hasBackup = pathExists(backupPath);

    const std::wstring confirmation = utf8ToWide(
        "¿Enviar esta partida a la Papelera de reciclaje?\n\n" +
        savePath +
        (hasBackup ? "\n\nTambien se enviara su archivo .bak." : "") +
        "\n\nPodras intentar restaurarla desde la Papelera."
    );

    const int answer = MessageBoxW(
        state.window,
        confirmation.c_str(),
        L"Confirmar envio a la Papelera",
        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2
    );

    if (answer != IDYES) {
        setStatus(state, "Borrado cancelado.");
        return;
    }

    const HRESULT initResult =
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    if (FAILED(initResult)) {
        MessageBoxW(state.window,
                    L"No se pudo iniciar la Papelera de Windows. No se eliminara la partida.",
                    L"Football Manager", MB_OK | MB_ICONERROR);
        setStatus(state, "No fue posible iniciar el reciclaje.");
        return;
    }

    IFileOperation* operation = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_FileOperation,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_IFileOperation,
        reinterpret_cast<void**>(&operation)
    );

    if (SUCCEEDED(hr)) {
        hr = operation->SetOperationFlags(
            FOFX_RECYCLEONDELETE |
            FOF_ALLOWUNDO |
            FOF_NOCONFIRMATION |
            FOF_NOERRORUI |
            FOF_SILENT
        );
    }

    auto queueForRecycle = [&](const std::string& path) -> HRESULT {
        const std::wstring absolutePath =
            utf8ToWide(resolveProjectPath(path));

        const DWORD attributes = GetFileAttributesW(absolutePath.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES ||
            (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            return E_FAIL;
        }

        IShellItem* item = nullptr;
        HRESULT itemResult = SHCreateItemFromParsingName(
            absolutePath.c_str(),
            nullptr,
            IID_IShellItem,
            reinterpret_cast<void**>(&item)
        );

        if (SUCCEEDED(itemResult)) {
            itemResult = operation->DeleteItem(item, nullptr);
            item->Release();
        }

        return itemResult;
    };

    if (SUCCEEDED(hr)) {
        hr = queueForRecycle(savePath);
    }

    if (SUCCEEDED(hr) && hasBackup) {
        hr = queueForRecycle(backupPath);
    }

    BOOL aborted = TRUE;

    if (SUCCEEDED(hr)) {
        hr = operation->PerformOperations();
    }

    if (SUCCEEDED(hr)) {
        hr = operation->GetAnyOperationsAborted(&aborted);
    }

    if (operation) {
        operation->Release();
    }

    CoUninitialize();

    const bool complete =
        SUCCEEDED(hr) &&
        !aborted &&
        !pathExists(savePath) &&
        (!hasBackup || !pathExists(backupPath));

    if (!complete) {
        refreshAll(state);
        setStatus(state, "No se completo el envio a la Papelera.");
        MessageBoxW(
            state.window,
            L"No se completo el envio a la Papelera.\n\n"
            L"Revisa los guardados y la Papelera de Windows. "
            L"Si alguno se movio, puedes intentar restaurarlo.",
            L"Football Manager",
            MB_OK | MB_ICONERROR
        );
        return;
    }

    if (state.career.saveFile == savePath) {
        state.career.saveFile.clear();
    }

    state.selectedSavePath.clear();
    state.saveSlotPaths.clear();
    refreshAll(state);
    setStatus(state, "Partida enviada a la Papelera de Windows.");

    MessageBoxW(
        state.window,
        L"La partida y su respaldo, si existia, se enviaron a la Papelera.",
        L"Football Manager",
        MB_OK | MB_ICONINFORMATION
    );
}

void simulateWeek(AppState& state) {
    const Career& career = state.career;
    const int managerIndex = career.activeHumanManagerIndex;
    const bool unemployedCareer =
        !career.myTeam &&
        managerIndex >= 0 &&
        managerIndex < static_cast<int>(career.humanManagers.size()) &&
        career.humanManagers[
            static_cast<size_t>(managerIndex)
        ].teamName.empty() &&
        career.getActiveTeamCount() > 0 &&
        !career.schedule.empty();

    if (!career.myTeam && !unemployedCareer) return;
    if (state.actionInProgress) return;
    syncManagerNameFromUi(state);

    setSimulationProgress(state, "Autosave", "Guardando carrera antes de simular.", 8);
    UpdateWindow(state.window);
    ServiceResult autosave = saveCareerService(state.career);
    if (!autosave.ok) {
        const std::string message = autosave.messages.empty()
            ? std::string("No se pudo crear el autosave antes de simular.")
            : autosave.messages.back();
        const int choice = MessageBoxW(state.window,
                                       utf8ToWide(message + "\n\nQuieres simular igual?").c_str(),
                                       L"Autosave",
                                       MB_YESNO | MB_ICONWARNING);
        if (choice != IDYES) {
            clearSimulationProgress(state);
            setStatus(state, "Simulacion cancelada: autosave no disponible.");
            refreshAll(state);
            return;
        }
        setSimulationProgress(state, "Autosave", "Autosave no disponible; simulando por decision del manager.", 18);
    } else {
        setSimulationProgress(state,
                              "Autosave",
                              autosave.messages.empty()
                                  ? "Autosave listo. Preparando la semana."
                                  : autosave.messages.back() + " Preparando la semana.",
                              22);
    }
    UpdateWindow(state.window);

    setSimulationProgress(state,
                          "Preparacion",
                          "Modo " + game_settings::simulationModeLabel(state.settings.simulationMode) +
                              " | Velocidad " + game_settings::simulationSpeedLabel(state.settings.simulationSpeed),
                          30);
    UpdateWindow(state.window);

    const std::string teamName = managedTeamName(state.career);
    Career workerCareer = state.career;
    relinkCareerPointers(workerCareer, teamName);
    auto liveMatchDecisionBridge = std::make_shared<LiveMatchDecisionBridge>();
    auto incomingOfferDecisionBridge = std::make_shared<IncomingOfferDecisionBridge>();
    auto managerJobDecisionBridge = std::make_shared<ManagerJobDecisionBridge>();
    state.liveMatchDecisionBridge = liveMatchDecisionBridge;
    state.incomingOfferDecisionBridge = incomingOfferDecisionBridge;
    state.managerJobDecisionBridge = managerJobDecisionBridge;
    auto* args = new SimulationThreadArgs{
        state.window,
        std::move(workerCareer),
        state.settings,
        liveMatchDecisionBridge,
        incomingOfferDecisionBridge,
        managerJobDecisionBridge};

    state.actionInProgress = true;
    if (state.simulateButton) setWindowTextUtf8(state.simulateButton, "Simulando...");
    refreshAll(state);

    HANDLE thread = CreateThread(nullptr, 0, simulationThreadProc, args, 0, nullptr);
    if (!thread) {
        delete args;
        state.actionInProgress = false;
        state.liveMatchDecisionBridge.reset();
        state.incomingOfferDecisionBridge.reset();
        state.managerJobDecisionBridge.reset();
        if (state.simulateButton) setWindowTextUtf8(state.simulateButton, "Simular");
        clearSimulationProgress(state);
        refreshAll(state);
        MessageBoxW(state.window,
                    L"No se pudo iniciar la simulacion en segundo plano.",
                    L"Simulacion",
                    MB_OK | MB_ICONERROR);
        setStatus(state, "No se pudo iniciar la simulacion de la semana.");
        return;
    }
    CloseHandle(thread);
    const bool playingMatch =
        footballito_calendar::canPlayManagedLeagueMatchToday(
            state.career
        );

    setSimulationProgress(
        state,
        playingMatch ? "Partido" : "Calendario",
        playingMatch
            ? "Preparando el partido segun el modo seleccionado..."
            : "Avanzando al siguiente dia...",
        34
    );
}

void handleSimulationProgress(AppState& state, LPARAM payload) {
    std::unique_ptr<SimulationProgressPayload> progress(reinterpret_cast<SimulationProgressPayload*>(payload));
    if (!progress) return;
    setSimulationProgress(state, progress->phase, progress->detail, progress->percent, progress->events);
}

void handleIncomingOfferDecision(AppState& state, LPARAM rawPayload) {
    std::unique_ptr<IncomingOfferPayload> payload(
        reinterpret_cast<IncomingOfferPayload*>(rawPayload));

    if (!payload) return;

    auto bridge = state.incomingOfferDecisionBridge;
    if (!bridge) return;

    bool canShow = false;
    {
        std::lock_guard<std::mutex> lock(bridge->mutex);
        canShow = state.actionInProgress &&
                  !bridge->cancelled &&
                  !bridge->decisionReady;
    }

    IncomingOfferDecision decision{};
    decision.action = 3;

    if (canShow && IsWindow(state.window)) {
        decision = showIncomingOfferDialog(state, *payload);
    }

    {
        std::lock_guard<std::mutex> lock(bridge->mutex);
        if (!bridge->cancelled) {
            bridge->decision = decision;
            bridge->decisionReady = true;
        }
    }

    bridge->condition.notify_all();
}

void handleManagerJobDecision(AppState& state, LPARAM rawPayload) {
    std::unique_ptr<ManagerJobPayload> payload(
        reinterpret_cast<ManagerJobPayload*>(rawPayload));

    if (!payload) return;

    auto bridge = state.managerJobDecisionBridge;
    if (!bridge) return;

    bool canShow = false;
    {
        std::lock_guard<std::mutex> lock(bridge->mutex);
        canShow = state.actionInProgress &&
                  !bridge->cancelled &&
                  !bridge->decisionReady;
    }

    int selectedIndex = -1;

    if (canShow && IsWindow(state.window)) {
        selectedIndex = showManagerJobDialog(state, *payload);
    }

    {
        std::lock_guard<std::mutex> lock(bridge->mutex);

        if (!bridge->cancelled) {
            bridge->selectedIndex = selectedIndex;
            bridge->decisionReady = true;
        }
    }

    bridge->condition.notify_all();
}
void handleLiveMatchState(AppState& state, LPARAM payload) {
    std::unique_ptr<LiveMatchStatePayload> live(
        reinterpret_cast<LiveMatchStatePayload*>(payload));
    if (!live) return;

    // FOOTBALLITO_LATEPAUSE_1454Q12E: 90 motor no equivale a final visual.
    // El cierre real queda controlado por simulationProgressActive.
    state.matchCenter.live = state.simulationProgressActive;
    state.matchCenter.awaitingDecision = live->awaitingDecision;
    // FOOTBALLITO_HALFTIME_1454Q9: se retiran del campo al terminar el 45.
    if (live->state.minute == 45 && live->awaitingDecision) {
        if (state.matchCenter.halftimeStartFrame < 0)
            state.matchCenter.halftimeStartFrame = state.matchCenter.animationFrame;
    } else {
        state.matchCenter.halftimeStartFrame = -1;
    }
    state.matchCenter.minute = live->state.minute;
    state.matchCenter.userIsHome = live->state.userIsHome;
    state.matchCenter.substitutionsUsed = live->state.substitutionsUsed;
    state.matchCenter.homeTeam = live->homeTeam;
    state.matchCenter.awayTeam = live->awayTeam;
    state.matchCenter.currentTactics = live->state.currentTactics;
    state.matchCenter.currentInstruction = live->state.currentInstruction;
    state.matchCenter.activeXi = live->state.activeXi;
    state.matchCenter.availableBench = live->state.availableBench;
    // FOOTBALLITO_EVENT2D_1454Q10B
    // No interpretar texto de comentarios: son eventos del motor con tipo y zona.
    state.matchCenter.visualActions.clear();
    for (const MatchEvent& event : live->state.timelineEventsDetailed) {
        if (!shouldShowLiveMatchEvent(event)) continue;
        VisualMatchAction2D action;
        action.minute = event.minute;
        action.zone = static_cast<int>(event.zone);
        action.away = !live->awayTeam.empty() && event.teamName == live->awayTeam;
        switch (event.type) {
            case MatchEventType::Shot: action.type=1; break;
            case MatchEventType::BigChance: action.type=2; break;
            case MatchEventType::Goal: action.type=3; break;
            case MatchEventType::Miss: action.type=4; break;
            case MatchEventType::Save: action.type=5; break;
            case MatchEventType::Foul: action.type=6; break;
            case MatchEventType::Corner: action.type=7; break;
            case MatchEventType::Offside: action.type=8; break;
            case MatchEventType::Counterattack: action.type=9; break;
            case MatchEventType::Substitution: action.type=10; break;
            case MatchEventType::RedCard: action.type=11; break;
            case MatchEventType::YellowCard: action.type=12; break;
            case MatchEventType::Injury: action.type=13; break;
            default: action.type=14; break;
        }
        state.matchCenter.visualActions.push_back(action);
    }

    if (state.liveMatchDecisionBridge) {
        std::lock_guard<std::mutex> lock(
            state.liveMatchDecisionBridge->mutex);

        state.matchCenter.paused =
            state.liveMatchDecisionBridge->paused;

        state.matchCenter.playbackSpeed =
            clampValue(
                state.liveMatchDecisionBridge->playbackSpeed,
                1,
                4);
    }

    if (state.window && IsWindow(state.window)) {
        // FOOTBALLITO_LIVE2D_1454Q6: activar solo durante el partido en vivo.
        if (state.simulationProgressActive) SetTimer(state.window, 0x4D32, 100, nullptr);
        else KillTimer(state.window, 0x4D32);
        InvalidateRect(state.window, nullptr, FALSE);
    }
}

// FOOTBALLITO_TACTIC_FEEDBACK_IMPLEMENTATION_1454Q13D
// Esta implementacion reside junto a la definicion completa de LiveMatchDecisionBridge.
void matchCenterReadPendingTactics(
    const AppState& state,
    std::string& tactic,
    std::string& instruction) {
    tactic.clear();
    instruction.clear();
    const auto bridge = state.liveMatchDecisionBridge;
    if (!bridge) return;
    std::lock_guard<std::mutex> guard(bridge->mutex);
    if (bridge->cancelled) return;
    const auto& decision = bridge->decision;
    if (decision.changeTactics) tactic = decision.tactics;
    if (decision.changeInstruction) instruction = decision.instruction;
}
bool handleMatchCenterClick(AppState& state, POINT point) {
    if (!state.simulationProgressActive ||
        !state.matchCenter.live ||
        !state.liveMatchDecisionBridge) {
        return false;
    }

    if (PtInRect(&state.matchCenter.pauseRect, point)) {
        auto bridge = state.liveMatchDecisionBridge;
        bool paused = false;

        {
            std::lock_guard<std::mutex> lock(bridge->mutex);

            if (bridge->cancelled) {
                return true;
            }

            bridge->paused = !bridge->paused;
            paused = bridge->paused;
        }

        state.matchCenter.paused = paused;
        bridge->condition.notify_all();

        if (state.window && IsWindow(state.window)) {
            InvalidateRect(state.window, nullptr, FALSE);
        }

        return true;
    }

    if (PtInRect(&state.matchCenter.speedRect, point)) {
        auto bridge = state.liveMatchDecisionBridge;
        int playbackSpeed = 1;

        {
            std::lock_guard<std::mutex> lock(bridge->mutex);

            if (bridge->cancelled) {
                return true;
            }

            if (bridge->playbackSpeed == 1) {
                bridge->playbackSpeed = 2;
            } else if (bridge->playbackSpeed == 2) {
                bridge->playbackSpeed = 4;
            } else {
                bridge->playbackSpeed = 1;
            }

            playbackSpeed = bridge->playbackSpeed;
        }

        state.matchCenter.playbackSpeed = playbackSpeed;
        bridge->condition.notify_all();

        if (state.window && IsWindow(state.window)) {
            InvalidateRect(state.window, nullptr, FALSE);
        }

        return true;
    }

    // FOOTBALLITO_MANUAL_TACTICS_1454Q9
    // En pausa se pueden preparar mentalidad, instruccion y sustituciones.
    if (!state.matchCenter.awaitingDecision && !state.matchCenter.paused) {
        return false;
    }
    const auto instructionAllowedForTactics =
        [](const std::string& tactics,
           const std::string& instruction) {
            if (tactics == "Defensive") {
                return instruction == "Equilibrado" ||
                       instruction == "Bloque bajo" ||
                       instruction == "Balon parado" ||
                       instruction == "Juego directo" ||
                       instruction == "Pausar juego";
            }
            if (tactics == "Balanced") {
                return instruction == "Equilibrado" ||
                       instruction == "Laterales altos" ||
                       instruction == "Balon parado" ||
                       instruction == "Por bandas" ||
                       instruction == "Juego directo";
            }
            if (tactics == "Offensive") {
                return instruction == "Laterales altos" ||
                       instruction == "Balon parado" ||
                       instruction == "Presion final" ||
                       instruction == "Por bandas" ||
                       instruction == "Juego directo";
            }
            if (tactics == "Pressing") {
                return instruction == "Laterales altos" ||
                       instruction == "Presion final" ||
                       instruction == "Por bandas" ||
                       instruction == "Juego directo" ||
                       instruction == "Contra-presion";
            }
            if (tactics == "Counter") {
                return instruction == "Bloque bajo" ||
                       instruction == "Balon parado" ||
                       instruction == "Juego directo" ||
                       instruction == "Contra-presion" ||
                       instruction == "Pausar juego";
            }
            return true;
        };

    const auto defaultInstructionForTactics =
        [](const std::string& tactics) -> std::string {
            if (tactics == "Defensive") return "Bloque bajo";
            if (tactics == "Offensive") return "Por bandas";
            if (tactics == "Pressing") return "Contra-presion";
            if (tactics == "Counter") return "Juego directo";
            return "Equilibrado";
        };

    if (state.matchCenter.substitutionPanelOpen &&
        PtInRect(&state.matchCenter.substitutionPanelRect, point)) {

        for (size_t i = 0;
             i < state.matchCenter.substitutionOutRects.size() &&
             i < state.matchCenter.activeXi.size();
             ++i) {

            if (!PtInRect(
                    &state.matchCenter.substitutionOutRects[i],
                    point)) {
                continue;
            }

            state.matchCenter.pendingPlayerOutIndex =
                state.matchCenter.activeXi[i];

            if (state.window && IsWindow(state.window)) {
                InvalidateRect(state.window, nullptr, FALSE);
            }
            return true;
        }

        for (size_t i = 0;
             i < state.matchCenter.substitutionInRects.size() &&
             i < state.matchCenter.availableBench.size();
             ++i) {

            if (!PtInRect(
                    &state.matchCenter.substitutionInRects[i],
                    point)) {
                continue;
            }

            state.matchCenter.pendingPlayerInIndex =
                state.matchCenter.availableBench[i];

            if (state.window && IsWindow(state.window)) {
                InvalidateRect(state.window, nullptr, FALSE);
            }
            return true;
        }

        return true;
    }
    if (PtInRect(&state.matchCenter.tacticsRect, point)) {
        static const std::array<const char*, 5> tactics = {{
            "Defensive",
            "Balanced",
            "Offensive",
            "Pressing",
            "Counter"
        }};

        const int gap = scaleByDpi(state, 6);
        const int totalWidth =
            state.matchCenter.tacticsRect.right -
            state.matchCenter.tacticsRect.left;
        const int buttonWidth =
            (totalWidth - gap * 4) / 5;

        for (size_t i = 0; i < tactics.size(); ++i) {
            RECT option{
                state.matchCenter.tacticsRect.left +
                    static_cast<int>(i) * (buttonWidth + gap),
                state.matchCenter.tacticsRect.top,
                state.matchCenter.tacticsRect.left +
                    static_cast<int>(i) * (buttonWidth + gap) +
                    buttonWidth,
                state.matchCenter.tacticsRect.bottom
            };

            if (!PtInRect(&option, point)) continue;

            auto bridge = state.liveMatchDecisionBridge;
            {
                std::lock_guard<std::mutex> lock(bridge->mutex);
                if (bridge->cancelled || bridge->decisionReady) {
                    return true;
                }
                if (!bridge->decision.changeInstruction &&
                    bridge->decision.type !=
                        match_engine::ManagerDecisionType::ChangeInstruction) {
                    bridge->decision.type =
                        match_engine::ManagerDecisionType::ChangeTactics;
                }
                bridge->decision.changeTactics = true;
                bridge->decision.tactics = tactics[i];

                if (!instructionAllowedForTactics(
                        tactics[i],
                        state.matchCenter.currentInstruction)) {
                    bridge->decision.changeInstruction = true;
                    bridge->decision.instruction =
                        defaultInstructionForTactics(tactics[i]);
                }
            }

            state.matchCenter.currentTactics = tactics[i];
            if (!instructionAllowedForTactics(
                    tactics[i],
                    state.matchCenter.currentInstruction)) {
                state.matchCenter.currentInstruction =
                    defaultInstructionForTactics(tactics[i]);
            }

            if (state.window && IsWindow(state.window)) {
                InvalidateRect(state.window, nullptr, FALSE);
            }
            return true;
        }
        return true;
    }

    if (PtInRect(&state.matchCenter.instructionRect, point)) {
        static const std::array<const char*, 9> instructions = {{
            "Equilibrado",
            "Laterales altos",
            "Bloque bajo",
            "Balon parado",
            "Presion final",
            "Por bandas",
            "Juego directo",
            "Contra-presion",
            "Pausar juego"
        }};

                // FOOTBALLITO_INSTRUCTION_CLICK_1454Q13F
        // Posiciones identicas a las cinco opciones dibujadas en gui_layout.
        std::array<size_t, 5> available = {{0, 1, 3, 5, 6}}; // Balanced
        const std::string& mentality = state.matchCenter.currentTactics;
        if (mentality == "Defensive") available = {{0, 2, 3, 6, 8}};
        else if (mentality == "Offensive") available = {{1, 3, 4, 5, 6}};
        else if (mentality == "Pressing") available = {{1, 4, 5, 6, 7}};
        else if (mentality == "Counter") available = {{2, 3, 6, 7, 8}};
        const int gap = scaleByDpi(state, 6);
        const int totalWidth =
            state.matchCenter.instructionRect.right - state.matchCenter.instructionRect.left;
        const int totalHeight =
            state.matchCenter.instructionRect.bottom - state.matchCenter.instructionRect.top;
        const int buttonWidth = (totalWidth - gap * 4) / 5;
        const int buttonHeight = std::min(totalHeight, scaleByDpi(state, 54));
        const int top = state.matchCenter.instructionRect.top +
            (totalHeight - buttonHeight) / 2;
        if (buttonWidth <= scaleByDpi(state, 16) ||
            buttonHeight <= scaleByDpi(state, 14)) return true;
        for (size_t slot = 0; slot < available.size(); ++slot) {
            const size_t i = available[slot];
            const int left = state.matchCenter.instructionRect.left +
                static_cast<int>(slot) * (buttonWidth + gap);
            RECT option{left, top, left + buttonWidth, top + buttonHeight};
            if (!PtInRect(&option, point)) continue;

            if (!instructionAllowedForTactics(
                    state.matchCenter.currentTactics,
                    instructions[i])) {
                return true;
            }

            auto bridge = state.liveMatchDecisionBridge;
            {
                std::lock_guard<std::mutex> lock(bridge->mutex);
                if (bridge->cancelled || bridge->decisionReady) {
                    return true;
                }
                if (!bridge->decision.changeTactics &&
                    bridge->decision.type !=
                        match_engine::ManagerDecisionType::ChangeTactics) {
                    bridge->decision.type =
                        match_engine::ManagerDecisionType::ChangeInstruction;
                }
                bridge->decision.changeInstruction = true;
                bridge->decision.instruction = instructions[i];
            }

            state.matchCenter.currentInstruction = instructions[i];

            if (state.window && IsWindow(state.window)) {
                InvalidateRect(state.window, nullptr, FALSE);
            }
            return true;
        }
        return true;
    }

    if (PtInRect(&state.matchCenter.substituteRect, point)) {
        const bool substitutionsAvailable =
            state.matchCenter.substitutionsUsed < 5 &&
            !state.matchCenter.activeXi.empty() &&
            !state.matchCenter.availableBench.empty();

        if (!substitutionsAvailable) {
            return true;
        }

        state.matchCenter.substitutionPanelOpen =
            !state.matchCenter.substitutionPanelOpen;

        if (!state.matchCenter.substitutionPanelOpen) {
            state.matchCenter.pendingPlayerOutIndex = -1;
            state.matchCenter.pendingPlayerInIndex = -1;
        }

        if (state.window && IsWindow(state.window)) {
            InvalidateRect(state.window, nullptr, FALSE);
        }
        return true;
    }

    if (!PtInRect(&state.matchCenter.continueRect, point)) {
        return false;
    }

    // FOOTBALLITO_MANUAL_RESUME_1454Q9C
    // Si se pulsa CONTINUAR durante una pausa normal, solo reanudar.
    // No enviar decisionReady al motor: aun no esta en un corte tactico.
    if (!state.matchCenter.awaitingDecision && state.matchCenter.paused) {
        auto bridge = state.liveMatchDecisionBridge;
        {
            std::lock_guard<std::mutex> lock(bridge->mutex);
            if (bridge->cancelled) return true;
            if (state.matchCenter.pendingPlayerOutIndex >= 0 &&
                state.matchCenter.pendingPlayerInIndex >= 0) {
                bridge->decision.type = match_engine::ManagerDecisionType::Substitute;
                bridge->decision.playerOutIndex = state.matchCenter.pendingPlayerOutIndex;
                bridge->decision.playerInIndex = state.matchCenter.pendingPlayerInIndex;
            }
            bridge->paused = false;
        }
        state.matchCenter.paused = false;
        state.matchCenter.substitutionPanelOpen = false;
        state.matchCenter.pendingPlayerOutIndex = -1;
        state.matchCenter.pendingPlayerInIndex = -1;
        bridge->condition.notify_all();
        if (state.window && IsWindow(state.window))
            InvalidateRect(state.window, nullptr, FALSE);
        return true;
    }

    auto bridge = state.liveMatchDecisionBridge;
    {
        std::lock_guard<std::mutex> lock(bridge->mutex);
        if (bridge->cancelled || bridge->decisionReady) {
            return true;
        }

        const bool hasPendingSubstitution =
            state.matchCenter.pendingPlayerOutIndex >= 0 &&
            state.matchCenter.pendingPlayerInIndex >= 0;

        if (hasPendingSubstitution) {
            bridge->decision.type =
                match_engine::ManagerDecisionType::Substitute;
            bridge->decision.playerOutIndex =
                state.matchCenter.pendingPlayerOutIndex;
            bridge->decision.playerInIndex =
                state.matchCenter.pendingPlayerInIndex;
        }

        const bool hasPendingDecision =
            hasPendingSubstitution ||
            bridge->decision.changeTactics ||
            bridge->decision.changeInstruction ||
            bridge->decision.type ==
                match_engine::ManagerDecisionType::ChangeTactics ||
            bridge->decision.type ==
                match_engine::ManagerDecisionType::ChangeInstruction;

        if (!hasPendingDecision) {
            bridge->decision = match_engine::ManagerDecision{};
        }

        bridge->decisionReady = true;
    }

    // FOOTBALLITO_RESUME_HALFTIME_1454Q9C
    // Salir de vestuarios al confirmar la decision de descanso.
    state.matchCenter.awaitingDecision = false;
    state.matchCenter.halftimeStartFrame = -1;
    if (state.matchCenter.paused) {
        auto resumeBridge = state.liveMatchDecisionBridge;
        {
            std::lock_guard<std::mutex> lock(resumeBridge->mutex);
            resumeBridge->paused = false;
        }
        state.matchCenter.paused = false;
        resumeBridge->condition.notify_all();
    }
    state.matchCenter.substitutionPanelOpen = false;
    state.matchCenter.pendingPlayerOutIndex = -1;
    state.matchCenter.pendingPlayerInIndex = -1;
    bridge->condition.notify_one();

    if (state.window && IsWindow(state.window)) {
        InvalidateRect(state.window, nullptr, FALSE);
    }
    return true;
}

void cancelSimulationDecisionBridges(AppState& state) {
    auto liveBridge = state.liveMatchDecisionBridge;

    if (liveBridge) {
        {
            std::lock_guard<std::mutex> lock(liveBridge->mutex);
            liveBridge->cancelled = true;
        }

        liveBridge->condition.notify_all();
    }

    auto offerBridge = state.incomingOfferDecisionBridge;

    if (offerBridge) {
        {
            std::lock_guard<std::mutex> lock(offerBridge->mutex);
            offerBridge->cancelled = true;
        }

        offerBridge->condition.notify_all();
    }

    auto managerBridge = state.managerJobDecisionBridge;

    if (managerBridge) {
        {
            std::lock_guard<std::mutex> lock(managerBridge->mutex);
            managerBridge->cancelled = true;
        }

        managerBridge->condition.notify_all();
    }
}
struct FootballitoArchivePicker1411 {
    // FOOTBALLITO_ARCHIVE_UI_1411
    const Career* career = nullptr;
    HWND list = nullptr;
    HWND open = nullptr;
    HWND close = nullptr;
};

static std::wstring footballitoArchiveClub1414(
    const MatchArchiveEntry& item, const Career& career
) {
    // FOOTBALLITO_ARCHIVE_FIX_1414
    if (!item.managedClub.empty()) {
        return footballito_final_dashboard::asWide(
            item.managedClub
        );
    }

    if (career.myTeam) {
        return footballito_final_dashboard::asWide(
            career.myTeam->name
        );
    }

    return L"Equipo sin identificar";
}

static std::wstring footballitoArchiveDate1414(
    const MatchArchiveEntry& item, const Career& career
) {
    if (!item.playedDate.empty() &&
        item.playedDate != "Fecha no registrada") {
        return footballito_final_dashboard::asWide(
            item.playedDate
        );
    }

    // Los partidos anteriores al archivo persistente
    // no conservaban su fecha original.
    const auto& date = career.currentDate;

    if (date.day < 1 || date.day > 31 ||
        date.month < 1 || date.month > 12 ||
        date.year < 1900) {
        return L"Fecha no registrada";
    }

    std::wstring value = L"Fecha estimada: ";

    if (date.day < 10) value += L"0";
    value += std::to_wstring(date.day);
    value += L"/";

    if (date.month < 10) value += L"0";
    value += std::to_wstring(date.month);
    value += L"/";
    value += std::to_wstring(date.year);

    return value;
}
static std::vector<std::string> footballitoArchiveSplitCsv1415(
    const std::string& line
) {
    std::vector<std::string> fields;
    std::string current;
    bool quoted = false;

    for (size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];

        if (ch == '"') {
            if (quoted && i + 1 < line.size() && line[i + 1] == '"') {
                current.push_back('"');
                ++i;
            } else {
                quoted = !quoted;
            }
            continue;
        }

        if (ch == ',' && !quoted) {
            fields.push_back(current);
            current.clear();
            continue;
        }

        current.push_back(ch);
    }

    fields.push_back(current);
    return fields;
}

static std::string footballitoArchiveLookupStadium1415(
    const std::string& divisionId,
    const std::string& clubName
) {
    // FOOTBALLITO_ARCHIVE_STADIUM_1415
    if (clubName.empty()) {
        return "No registrado";
    }

    std::ifstream file(
        resolveProjectPath("data/configs/stadium_registry.csv")
    );

    if (!file.is_open()) {
        return "No registrado";
    }

    std::string line;
    std::string fallback;

    if (!std::getline(file, line)) {
        return "No registrado";
    }

    while (std::getline(file, line)) {
        const std::vector<std::string> fields =
            footballitoArchiveSplitCsv1415(line);

        if (fields.size() < 5) {
            continue;
        }

        const std::string& division = fields[0];
        const std::string& club = fields[2];
        const std::string& stadium = fields[4];

        if (club != clubName || stadium.empty()) {
            continue;
        }

        if (division == divisionId) {
            return stadium;
        }

        if (fallback.empty()) {
            fallback = stadium;
        }
    }

    return fallback.empty() ? "No registrado" : fallback;
}

static std::wstring footballitoArchiveStadium1415(
    const MatchArchiveEntry& item,
    const Career& career
) {
    const MatchCenterSnapshot& match = item.report;

    const bool local = match.venueLabel == "Local" ||
                       match.venueLabel == "local" ||
                       match.venueLabel == "Casa";

    std::string managedClub = item.managedClub;

    if (managedClub.empty() && career.myTeam) {
        managedClub = career.myTeam->name;
    }

    const std::string homeClub = local
        ? managedClub
        : match.opponentName;

    const std::string stadium =
        footballitoArchiveLookupStadium1415(
            career.activeDivision,
            homeClub
        );

    return footballito_final_dashboard::asWide(stadium);
}
static void footballitoShowArchivedMatch1411(
    HWND parent, FootballitoArchivePicker1411& picker
) {
    if (!picker.career || !picker.list) return;

    const LRESULT selected =
        SendMessageW(picker.list, LB_GETCURSEL, 0, 0);

    if (selected == LB_ERR) {
        MessageBoxW(parent, L"Selecciona un partido.",
                    L"Historial", MB_OK | MB_ICONINFORMATION);
        return;
    }

    const LRESULT data =
        SendMessageW(picker.list, LB_GETITEMDATA, selected, 0);

    if (data == LB_ERR || data < 0 ||
        static_cast<size_t>(data) >= picker.career->matchArchive.size()) {
        return;
    }

    const MatchArchiveEntry& item =
        picker.career->matchArchive[static_cast<size_t>(data)];

    const MatchCenterSnapshot& match = item.report;
    const bool local = match.venueLabel == "Local" ||
                       match.venueLabel == "local" ||
                       match.venueLabel == "Casa";

    const std::wstring club = footballitoArchiveClub1414(item, *picker.career);

    const std::wstring opponent =
        footballito_final_dashboard::asWide(match.opponentName);

    footballito_final_dashboard::Summary summary{};
    summary.managedTeam = club;
    summary.homeName = local ? club : opponent;
    summary.awayName = local ? opponent : club;
    summary.homeGoals = local ? match.myGoals : match.oppGoals;
    summary.awayGoals = local ? match.oppGoals : match.myGoals;

    summary.competition =
        footballito_final_dashboard::asWide(match.competitionLabel) +
        L" | " +
        footballitoArchiveDate1414(item, *picker.career) +
        L" | " +
        footballitoArchiveStadium1415(item, *picker.career) +
        L" (" +
        footballito_final_dashboard::asWide(match.venueLabel) +
        L")";

    summary.figure =
        footballito_final_dashboard::asWide(item.playerOfMatch);
    summary.analysis =
        footballito_final_dashboard::asWide(match.dominanceSummary);
    summary.tactics =
        footballito_final_dashboard::asWide(match.tacticalSummary);
    summary.fatigue =
        footballito_final_dashboard::asWide(match.fatigueSummary);
    summary.impact =
        footballito_final_dashboard::asWide(match.postMatchImpact);

    summary.myPossession = match.myPossession;
    summary.oppPossession = match.oppPossession;
    summary.myShots = match.myShots;
    summary.oppShots = match.oppShots;
    summary.myOnTarget = match.myShotsOnTarget;
    summary.oppOnTarget = match.oppShotsOnTarget;
    summary.myCorners = match.myCorners;
    summary.oppCorners = match.oppCorners;
    summary.myXgTenths = match.myExpectedGoalsTenths;
    summary.oppXgTenths = match.oppExpectedGoalsTenths;
    summary.mySubs = match.mySubstitutions;
    summary.oppSubs = match.oppSubstitutions;

    for (const std::string& text : match.timelineLines) {
        summary.timeline.push_back(
            footballito_final_dashboard::asWide(text));
    }

    if (summary.timeline.empty()) {
        for (const std::string& text : item.events) {
            summary.timeline.push_back(
                footballito_final_dashboard::asWide(text));
        }
    }

    for (const std::string& text : match.playerRatingLines) {
        summary.ratings.push_back(
            footballito_final_dashboard::asWide(text));
    }

    if (!footballito_final_dashboard::show(parent, summary)) {
        MessageBoxW(parent, L"No se pudo abrir el informe.",
                    L"Historial", MB_OK | MB_ICONWARNING);
    }
}

struct FootballitoWorldPicker1425 {
    // FOOTBALLITO_GLOBAL_VIEW_1425
    const Career* career = nullptr;
    HWND list = nullptr;
    HWND season = nullptr;
    HWND division = nullptr;
    HWND competition = nullptr;
    HWND week = nullptr;
    HWND team = nullptr;
    HWND details = nullptr;
    HWND status = nullptr;

    // Clasificacion de consulta; no modifica las partidas.
    std::vector<std::wstring> classifiedDivisions;
};

static std::wstring footballitoWorldKey1425(
    const WorldMatchRecord& match
) {
    // FOOTBALLITO_WORLD_ORDER_1427F
    if (match.divisionId == "primera division") {
        return L"Primera División";
    }

    if (match.divisionId == "primera b") {
        return L"Primera B";
    }

    if (match.divisionId == "segunda division") {
        // Segunda es una sola liga de 14 clubes.
        // No modificar los datos historicos originales.
        return L"Segunda División Profesional";
    }

    if (match.divisionId == "tercera division a") {
        return L"Tercera División A";
    }

    if (match.divisionId == "tercera division b") {
        if (match.groupLabel == "Grupo Norte" ||
            match.groupLabel == "Zona Norte") {
            return L"Tercera División B - Grupo Norte";
        }

        if (match.groupLabel == "Grupo Sur" ||
            match.groupLabel == "Zona Sur") {
            return L"Tercera División B - Grupo Sur";
        }

        return L"Tercera División B - Historial sin grupo";
    }

    return footballito_final_dashboard::asWide(match.divisionId);
}

static int footballitoWorldDivisionRank1427F(
    const std::wstring& key
) {
    if (key == L"Primera División") return 0;
    if (key == L"Primera B") return 1;
    if (key == L"Segunda División Profesional") return 2;
    if (key == L"Tercera División A") return 3;
    if (key == L"Tercera División B - Grupo Norte") return 4;
    if (key == L"Tercera División B - Grupo Sur") return 5;
    if (key == L"Tercera División B - Historial sin grupo") return 6;
    return 99;
}

static int footballitoWorldMatchRank1427F(
    const WorldMatchRecord& match,
    const Career& career,
    const std::wstring& divisionKey
) {
    const int rank = footballitoWorldDivisionRank1427F(
        divisionKey
    );

    // El campeonato del equipo dirigido aparece primero.
    if (match.divisionId == career.activeDivision) {
        return rank - 100;
    }

    return rank;
}

static void footballitoClassifyHistory1430(
    FootballitoWorldPicker1425& picker
) {
    // FOOTBALLITO_TERCERAB_HISTORY_1430
    if (!picker.career) return;

    using ClubKey = std::pair<int, std::string>;
    std::map<ClubKey, int> clubZones;

    const auto& history = picker.career->worldMatchHistory;

    for (const WorldMatchRecord& match : history) {
        if (match.divisionId != "tercera division b") {
            continue;
        }

        int zone = 0;

        if (match.groupLabel == "Grupo Norte" ||
            match.groupLabel == "Zona Norte") {
            zone = 1;
        } else if (match.groupLabel == "Grupo Sur" ||
                   match.groupLabel == "Zona Sur") {
            zone = 2;
        }

        if (zone == 0) continue;

        for (const std::string& club :
             {match.homeTeam, match.awayTeam}) {
            const ClubKey key(match.season, club);
            auto it = clubZones.find(key);

            if (it == clubZones.end()) {
                clubZones.emplace(key, zone);
            } else if (it->second != zone) {
                // Tres significa que hay evidencia contradictoria.
                it->second = 3;
            }
        }
    }

    picker.classifiedDivisions.clear();
    picker.classifiedDivisions.reserve(history.size());

    for (const WorldMatchRecord& match : history) {
        std::wstring division = footballitoWorldKey1425(match);

        if (match.divisionId == "tercera division b" &&
            match.groupLabel.empty()) {
            const auto home = clubZones.find(
                ClubKey(match.season, match.homeTeam)
            );

            const auto away = clubZones.find(
                ClubKey(match.season, match.awayTeam)
            );

            const int homeZone = home == clubZones.end()
                ? 0 : home->second;

            const int awayZone = away == clubZones.end()
                ? 0 : away->second;

            if (homeZone == 1 && awayZone == 1) {
                division = L"Tercera División B - Grupo Norte";
            } else if (homeZone == 2 && awayZone == 2) {
                division = L"Tercera División B - Grupo Sur";
            } else if ((homeZone == 1 && awayZone == 2) ||
                       (homeZone == 2 && awayZone == 1)) {
                division = L"Tercera División B (intergrupo histórico)";
            } else {
                // No asignar un grupo sin evidencia suficiente.
                division = L"Tercera División B (grupo no determinable)";
            }
        }

        picker.classifiedDivisions.push_back(division);
    }
}
static bool footballitoWorldContains1425(
    std::wstring text, std::wstring query
) {
    for (wchar_t& ch : text) {
        ch = static_cast<wchar_t>(std::towlower(ch));
    }

    for (wchar_t& ch : query) {
        ch = static_cast<wchar_t>(std::towlower(ch));
    }

    return text.find(query) != std::wstring::npos;
}

static void footballitoWorldDetails1425(
    FootballitoWorldPicker1425& picker
) {
    if (!picker.career || !picker.list || !picker.details) return;

    const LRESULT selected =
        SendMessageW(picker.list, LB_GETCURSEL, 0, 0);

    if (selected == LB_ERR) {
        SetWindowTextW(
            picker.details,
            L"Selecciona un partido para consultar su informacion."
        );
        return;
    }

    const LRESULT data =
        SendMessageW(picker.list, LB_GETITEMDATA, selected, 0);

    const auto& matches = picker.career->worldMatchHistory;

    if (data == LB_ERR || data < 0 ||
        static_cast<size_t>(data) >= matches.size()) {
        return;
    }

    const WorldMatchRecord& match =
        matches[static_cast<size_t>(data)];

    std::wstring description =
        L"Fecha: " +
        footballito_final_dashboard::asWide(match.playedDate) +
        L"  |  Temporada: " +
        std::to_wstring(match.season) +
        L"  |  Jornada: " +
        std::to_wstring(match.round) +
        L"  |  " +
        footballito_final_dashboard::asWide(match.competition);

    description += L"\r\nLocal: ";
    description += footballito_final_dashboard::asWide(match.homeTeam);
    description += L"  |  Visitante: ";
    description += footballito_final_dashboard::asWide(match.awayTeam);

    description += L"\r\nEstadio registrado: ";
    description += footballito_final_dashboard::asWide(match.stadiumName);

    if (match.neutralVenue) {
        description += L" (sede neutral)";
    }

    if (!match.verdict.empty()) {
        description += L"  |  ";
        description += footballito_final_dashboard::asWide(match.verdict);
    }

    if (match.divisionId == "tercera division b" &&
        match.groupLabel.empty() &&
        static_cast<size_t>(data) <
            picker.classifiedDivisions.size()) {
        description += L"\r\nClasificación histórica: ";
        description +=
            picker.classifiedDivisions[static_cast<size_t>(data)];
    }

    SetWindowTextW(picker.details, description.c_str());
}

static void footballitoWorldFilter1425(
    FootballitoWorldPicker1425& picker
) {
    if (!picker.career || !picker.list) return;

    const LRESULT seasonSelection =
        SendMessageW(picker.season, CB_GETCURSEL, 0, 0);

    const LRESULT weekSelection =
        SendMessageW(picker.week, CB_GETCURSEL, 0, 0);

    const int selectedSeason = seasonSelection > 0
        ? static_cast<int>(SendMessageW(
              picker.season, CB_GETITEMDATA,
              static_cast<WPARAM>(seasonSelection), 0
          ))
        : 0;

    const int selectedWeek = weekSelection > 0
        ? static_cast<int>(SendMessageW(
              picker.week, CB_GETITEMDATA,
              static_cast<WPARAM>(weekSelection), 0
          ))
        : 0;

    wchar_t divisionText[512] = {};
    wchar_t competitionText[256] = {};
    wchar_t teamText[256] = {};

    const LRESULT divisionSelection =
        SendMessageW(picker.division, CB_GETCURSEL, 0, 0);

    if (divisionSelection > 0) {
        SendMessageW(
            picker.division, CB_GETLBTEXT,
            static_cast<WPARAM>(divisionSelection),
            reinterpret_cast<LPARAM>(divisionText)
        );
    }

    const LRESULT competitionSelection =
        SendMessageW(picker.competition, CB_GETCURSEL, 0, 0);

    if (competitionSelection > 0) {
        SendMessageW(
            picker.competition, CB_GETLBTEXT,
            static_cast<WPARAM>(competitionSelection),
            reinterpret_cast<LPARAM>(competitionText)
        );
    }

    GetWindowTextW(picker.team, teamText, 256);

    SendMessageW(picker.list, LB_RESETCONTENT, 0, 0);

    const auto& matches = picker.career->worldMatchHistory;

    size_t found = 0;
    size_t displayed = 0;
    const size_t displayLimit = 3000;

    std::vector<size_t> ordered;
    ordered.reserve(matches.size());

    for (size_t i = 0; i < matches.size(); ++i) {
        ordered.push_back(i);
    }

    std::sort(
        ordered.begin(),
        ordered.end(),
        [&](size_t a, size_t b) {
            const WorldMatchRecord& left = matches[a];
            const WorldMatchRecord& right = matches[b];

            const int leftRank = footballitoWorldMatchRank1427F(
                left, *picker.career, picker.classifiedDivisions[a]
            );

            const int rightRank = footballitoWorldMatchRank1427F(
                right, *picker.career, picker.classifiedDivisions[b]
            );

            if (leftRank != rightRank) {
                return leftRank < rightRank;
            }

            if (left.season != right.season) {
                return left.season > right.season;
            }

            if (left.week != right.week) {
                return left.week > right.week;
            }

            return a > b;
        }
    );

    for (size_t i : ordered) {
        const WorldMatchRecord& match = matches[i];

        if (selectedSeason != 0 &&
            match.season != selectedSeason) {
            continue;
        }

        if (selectedWeek != 0 &&
            match.week != selectedWeek) {
            continue;
        }

        if (divisionText[0] != L'\0' &&
            picker.classifiedDivisions[i] != divisionText) {
            continue;
        }

        if (competitionText[0] != L'\0' &&
            footballito_final_dashboard::asWide(
                match.competition) != competitionText) {
            continue;
        }

        if (teamText[0] != L'\0') {
            const std::wstring clubs =
                footballito_final_dashboard::asWide(match.homeTeam) +
                L" " +
                footballito_final_dashboard::asWide(match.awayTeam);

            if (!footballitoWorldContains1425(clubs, teamText)) {
                continue;
            }
        }

        ++found;

        if (displayed >= displayLimit) {
            continue;
        }

        std::wstring label =
            footballito_final_dashboard::asWide(match.playedDate) +
            L"  |  " +
            picker.classifiedDivisions[i] +
            L"  |  " +
            footballito_final_dashboard::asWide(match.competition) +
            L"  |  " +
            footballito_final_dashboard::asWide(match.homeTeam) +
            L"  " +
            std::to_wstring(match.homeGoals) +
            L" - " +
            std::to_wstring(match.awayGoals) +
            L"  " +
            footballito_final_dashboard::asWide(match.awayTeam);

        const LRESULT row = SendMessageW(
            picker.list, LB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(label.c_str())
        );

        if (row != LB_ERR && row != LB_ERRSPACE) {
            SendMessageW(
                picker.list, LB_SETITEMDATA,
                static_cast<WPARAM>(row),
                static_cast<LPARAM>(i)
            );
            ++displayed;
        }
    }

    if (displayed > 0) {
        SendMessageW(picker.list, LB_SETCURSEL, 0, 0);
    }

    footballitoWorldDetails1425(picker);

    std::wstring status =
        L"Mostrando " +
        std::to_wstring(displayed) +
        L" de " +
        std::to_wstring(found) +
        L" resultados";

    if (found > displayLimit) {
        status += L". Usa los filtros para ver los demas.";
    }

    SetWindowTextW(picker.status, status.c_str());
}

static std::wstring footballitoWorldReportText1437(
    const WorldMatchRecord& match,
    const std::wstring& division
) {
    // FOOTBALLITO_WORLD_REPORT_VIEW_1437
    const auto wide = [](const std::string& value) {
        return footballito_final_dashboard::asWide(value);
    };

    std::wstring text =
        wide(match.homeTeam) + L"  " +
        std::to_wstring(match.homeGoals) + L" - " +
        std::to_wstring(match.awayGoals) + L"  " +
        wide(match.awayTeam) + L"\r\n\r\n";

    text += L"Competicion: " + division +
            L"  |  " + wide(match.competition) + L"\r\n";
    text += L"Fecha: " + wide(match.playedDate) +
            L"  |  Temporada: " + std::to_wstring(match.season) +
            L"  |  Jornada: " + std::to_wstring(match.round) +
            L"\r\n";
    text += L"Estadio registrado: " + wide(match.stadiumName) +
            L"\r\n";

    if (match.neutralVenue) {
        text += L"Sede neutral indicada en el registro.\r\n";
    }

    if (!match.verdict.empty()) {
        text += L"Resultado / observacion: " +
                wide(match.verdict) + L"\r\n";
    }

    if (!match.hasDetailedReport) {
        text +=
            L"\r\nINFORME HISTORICO BASICO\r\n"
            L"Este partido fue guardado antes de que Footballito "
            L"archivara las estadisticas globales.\r\n"
            L"Se conservan el marcador y los datos originales, "
            L"pero no existe una cronologia completa almacenada.\r\n";
        return text;
    }

    text += L"\r\nESTADISTICAS DEL ENCUENTRO\r\n";

    text += L"Tiros: " +
            std::to_wstring(match.homeShots) + L" - " +
            std::to_wstring(match.awayShots) + L"\r\n";

    text += L"Posesion: " +
            std::to_wstring(match.homePossession) + L"% - " +
            std::to_wstring(match.awayPossession) + L"%\r\n";

    text += L"Corners: " +
            std::to_wstring(match.homeCorners) + L" - " +
            std::to_wstring(match.awayCorners) + L"\r\n";

    text += L"Sustituciones: " +
            std::to_wstring(match.homeSubstitutions) + L" - " +
            std::to_wstring(match.awaySubstitutions) + L"\r\n";

    if (!match.weather.empty()) {
        text += L"Clima: " + wide(match.weather) + L"\r\n";
    }

    if (!match.playerOfMatch.empty()) {
        text += L"Figura: " + wide(match.playerOfMatch) + L"\r\n";
    }

    text += L"\r\nINFORME DEL SIMULADOR\r\n";

    if (match.reportLines.empty()) {
        text += L"No hay lineas adicionales registradas.\r\n";
    } else {
        for (const std::string& line : match.reportLines) {
            text += L"- " + wide(line) + L"\r\n";
        }
    }

    text += L"\r\nCRONOLOGIA DEL PARTIDO\r\n";

    if (match.events.empty()) {
        text += L"No se registraron eventos detallados.\r\n";
    } else {
        text += L"Eventos registrados: " +
                std::to_wstring(match.events.size()) + L"\r\n\r\n";

        for (const std::string& event : match.events) {
            text += wide(event) + L"\r\n";
        }
    }

    return text;
}

struct FootballitoWorldReportViewer1437 {
    std::wstring content;
    HWND edit = nullptr;
    HWND close = nullptr;
};

static LRESULT CALLBACK footballitoWorldReportProc1437(
    HWND hwnd, UINT msg, WPARAM wp, LPARAM lp
) {
    if (msg == WM_NCCREATE) {
        const CREATESTRUCTW* cs =
            reinterpret_cast<const CREATESTRUCTW*>(lp);

        SetWindowLongPtrW(
            hwnd, GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(cs->lpCreateParams)
        );

        return TRUE;
    }

    auto* viewer =
        reinterpret_cast<FootballitoWorldReportViewer1437*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA)
        );

    switch (msg) {
        case WM_CREATE: {
            if (!viewer) return -1;

            const HINSTANCE inst = GetModuleHandleW(nullptr);

            viewer->edit = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL |
                ES_MULTILINE | ES_READONLY |
                ES_AUTOVSCROLL | ES_AUTOHSCROLL,
                16, 16, 930, 590,
                hwnd, reinterpret_cast<HMENU>(45141),
                inst, nullptr
            );

            viewer->close = CreateWindowExW(
                0, L"BUTTON", L"CERRAR INFORME",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                16, 610, 230, 34,
                hwnd, reinterpret_cast<HMENU>(45142),
                inst, nullptr
            );

            if (!viewer->edit || !viewer->close) return -1;

            const HFONT font = reinterpret_cast<HFONT>(
                GetStockObject(DEFAULT_GUI_FONT)
            );

            SendMessageW(
                viewer->edit, WM_SETFONT,
                reinterpret_cast<WPARAM>(font), TRUE
            );

            SendMessageW(
                viewer->close, WM_SETFONT,
                reinterpret_cast<WPARAM>(font), TRUE
            );

            SendMessageW(
                viewer->edit, EM_LIMITTEXT,
                static_cast<WPARAM>(viewer->content.size() + 1), 0
            );

            SetWindowTextW(
                viewer->edit, viewer->content.c_str()
            );

            SendMessageW(viewer->edit, EM_SETSEL, 0, 0);
            return 0;
        }

        case WM_SIZE:
            if (viewer && viewer->edit && viewer->close) {
                const int width = LOWORD(lp);
                const int height = HIWORD(lp);

                MoveWindow(
                    viewer->edit, 16, 16,
                    width > 32 ? width - 32 : 1,
                    height > 86 ? height - 86 : 1,
                    TRUE
                );

                MoveWindow(
                    viewer->close, 16,
                    height > 54 ? height - 54 : 0,
                    230, 34, TRUE
                );
            }
            return 0;

        case WM_COMMAND:
            if (LOWORD(wp) == 45142) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_NCDESTROY:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void footballitoOpenWorldReport1437(
    HWND parent, FootballitoWorldPicker1425& picker
) {
    if (!picker.career || !picker.list) return;

    const LRESULT selected =
        SendMessageW(picker.list, LB_GETCURSEL, 0, 0);

    if (selected == LB_ERR) {
        MessageBoxW(
            parent, L"Selecciona primero un encuentro.",
            L"Informe del partido", MB_OK | MB_ICONINFORMATION
        );
        return;
    }

    const LRESULT index =
        SendMessageW(picker.list, LB_GETITEMDATA, selected, 0);

    const auto& matches = picker.career->worldMatchHistory;

    if (index == LB_ERR || index < 0 ||
        static_cast<size_t>(index) >= matches.size()) {
        return;
    }

    const size_t i = static_cast<size_t>(index);
    const WorldMatchRecord& match = matches[i];

    std::wstring division = footballitoWorldKey1425(match);

    if (i < picker.classifiedDivisions.size()) {
        division = picker.classifiedDivisions[i];
    }

    // FOOTBALLITO_WORLD_SUMMARY_1454M5
    // Reutilizar el resumen visual para partidos del historial global.
    // Mantener el visor textual anterior como alternativa para
    // registros incompletos que no identifican ambos equipos.
    if (!match.homeTeam.empty() && !match.awayTeam.empty()) {
        footballito_final_dashboard::Summary summary{};

        summary.fromWorldHistory = true;
        summary.hasHistoricalStatistics = match.hasDetailedReport;

        // FOOTBALLITO_WORLD_XG_LINK_1454N3
        summary.hasAdvancedStatistics = match.hasAdvancedStatistics;

        summary.homeName =
            footballito_final_dashboard::asWide(match.homeTeam);
        summary.awayName =
            footballito_final_dashboard::asWide(match.awayTeam);

        summary.homeGoals = match.homeGoals;
        summary.awayGoals = match.awayGoals;

        summary.competition = division + L" | " +
            footballito_final_dashboard::asWide(match.competition) +
            L" | " +
            (match.playedDate.empty()
                 ? L"Fecha no registrada"
                 : footballito_final_dashboard::asWide(match.playedDate)) +
            L" | " +
            (match.stadiumName.empty()
                 ? L"Estadio no registrado"
                 : footballito_final_dashboard::asWide(match.stadiumName));

        if (match.hasDetailedReport) {
            summary.myPossession = match.homePossession;
            summary.oppPossession = match.awayPossession;

            summary.myShots = match.homeShots;
            summary.oppShots = match.awayShots;

            if (match.hasAdvancedStatistics) {
                summary.myOnTarget = match.homeShotsOnTarget;
                summary.oppOnTarget = match.awayShotsOnTarget;

                summary.myXgTenths = match.homeExpectedGoalsTenths;
                summary.oppXgTenths = match.awayExpectedGoalsTenths;
            } else {
                // FOOTBALLITO_WORLD_LEGACY_LINK_1454N8
                // Solo para registros anteriores sin datos avanzados.
                const auto oldStats =
                    footballito_world_legacy_report_1454n8::parse(
                        match.reportLines,
                        match.homeShots,
                        match.awayShots
                    );

                if (oldStats.hasShotsOnTarget) {
                    summary.hasLegacyOnTarget = true;
                    summary.myOnTarget = oldStats.homeShotsOnTarget;
                    summary.oppOnTarget = oldStats.awayShotsOnTarget;
                }

                if (oldStats.hasXg) {
                    summary.hasLegacyXg = true;
                    summary.myXgTenths = oldStats.homeXgTenths;
                    summary.oppXgTenths = oldStats.awayXgTenths;
                    summary.legacyHomeXg =
                        footballito_final_dashboard::asWide(
                            oldStats.homeXgLabel
                        );
                    summary.legacyAwayXg =
                        footballito_final_dashboard::asWide(
                            oldStats.awayXgLabel
                        );
                }
            }

            summary.myCorners = match.homeCorners;
            summary.oppCorners = match.awayCorners;

            summary.mySubs = match.homeSubstitutions;
            summary.oppSubs = match.awaySubstitutions;

            summary.figure =
                footballito_final_dashboard::asWide(match.playerOfMatch);

            for (const std::string& event : match.events) {
                if (!event.empty()) {
                    summary.timeline.push_back(
                        footballito_final_dashboard::asWide(event));
                }
            }

            for (const std::string& line : match.reportLines) {
                if (!line.empty()) {
                    if (!summary.analysis.empty()) {
                        summary.analysis += L"\n";
                    }
                    summary.analysis +=
                        footballito_final_dashboard::asWide(line);
                }
            }

            if (summary.analysis.empty()) {
                summary.analysis =
                    L"No hay analisis adicional registrado.";
            }
        } else {
            summary.analysis =
                L"Este partido pertenece a un historial antiguo. "
                L"Se conserva el resultado, pero no se archivaron "
                L"estadisticas ni acontecimientos detallados.";
        }

        if (!footballito_final_dashboard::show(parent, summary)) {
            MessageBoxW(
                parent,
                L"No se pudo abrir el resumen visual del partido.",
                L"Historial global",
                MB_OK | MB_ICONWARNING
            );
        }

        return;
    }

    static const wchar_t* className =
        L"FootballitoWorldReport1437";

    WNDCLASSW wc{};
    wc.lpfnWndProc = footballitoWorldReportProc1437;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground =
        reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = className;

    if (!RegisterClassW(&wc) &&
        GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        MessageBoxW(
            parent, L"No se pudo abrir el visor del informe.",
            L"Footballito", MB_OK | MB_ICONWARNING
        );
        return;
    }

    FootballitoWorldReportViewer1437 viewer{};
    viewer.content =
        footballitoWorldReportText1437(match, division);

    const int width = 1000;
    const int height = 710;

    HWND reportWindow = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        className,
        L"Footballito - Informe del partido",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
            WS_THICKFRAME | WS_CLIPCHILDREN,
        (GetSystemMetrics(SM_CXSCREEN) - width) / 2,
        (GetSystemMetrics(SM_CYSCREEN) - height) / 2,
        width, height,
        parent, nullptr,
        GetModuleHandleW(nullptr), &viewer
    );

    if (!reportWindow) {
        MessageBoxW(
            parent, L"No se pudo crear el visor del informe.",
            L"Footballito", MB_OK | MB_ICONWARNING
        );
        return;
    }

    const BOOL wasEnabled = IsWindowEnabled(parent);

    if (wasEnabled) {
        EnableWindow(parent, FALSE);
    }

    ShowWindow(reportWindow, SW_SHOW);
    UpdateWindow(reportWindow);
    SetForegroundWindow(reportWindow);

    MSG message{};

    while (IsWindow(reportWindow)) {
        const BOOL result =
            GetMessageW(&message, nullptr, 0, 0);

        if (result <= 0) {
            if (result == 0) {
                PostQuitMessage(
                    static_cast<int>(message.wParam)
                );
            }
            break;
        }

        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    if (wasEnabled && IsWindow(parent)) {
        EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
    }
}
static LRESULT CALLBACK footballitoWorldProc1425(
    HWND hwnd, UINT msg, WPARAM wp, LPARAM lp
) {
    if (msg == WM_NCCREATE) {
        const CREATESTRUCTW* cs =
            reinterpret_cast<const CREATESTRUCTW*>(lp);

        SetWindowLongPtrW(
            hwnd, GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(cs->lpCreateParams)
        );
        return TRUE;
    }

    FootballitoWorldPicker1425* picker =
        reinterpret_cast<FootballitoWorldPicker1425*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA)
        );

    switch (msg) {
        case WM_CREATE: {
            if (!picker || !picker->career) return -1;

            footballitoClassifyHistory1430(*picker);

            const HINSTANCE inst = GetModuleHandleW(nullptr);
            const DWORD comboStyle =
                WS_CHILD | WS_VISIBLE | WS_VSCROLL |
                CBS_DROPDOWNLIST;

            CreateWindowExW(
                0, L"STATIC",
                L"RESULTADOS DE TODAS LAS DIVISIONES",
                WS_CHILD | WS_VISIBLE,
                20, 10, 800, 22,
                hwnd, nullptr, inst, nullptr
            );

            CreateWindowExW(
                0, L"STATIC", L"Temporada",
                WS_CHILD | WS_VISIBLE,
                20, 40, 145, 20,
                hwnd, nullptr, inst, nullptr
            );

            CreateWindowExW(
                0, L"STATIC", L"Division y grupo",
                WS_CHILD | WS_VISIBLE,
                185, 40, 350, 20,
                hwnd, nullptr, inst, nullptr
            );

            CreateWindowExW(
                0, L"STATIC", L"Competicion",
                WS_CHILD | WS_VISIBLE,
                555, 40, 175, 20,
                hwnd, nullptr, inst, nullptr
            );

            CreateWindowExW(
                0, L"STATIC", L"Jornada",
                WS_CHILD | WS_VISIBLE,
                745, 40, 115, 20,
                hwnd, nullptr, inst, nullptr
            );

            CreateWindowExW(
                0, L"STATIC", L"Buscar club",
                WS_CHILD | WS_VISIBLE,
                20, 100, 450, 20,
                hwnd, nullptr, inst, nullptr
            );

            picker->season = CreateWindowExW(
                0, L"COMBOBOX", L"",
                comboStyle, 20, 60, 145, 260,
                hwnd, nullptr, inst, nullptr
            );

            picker->division = CreateWindowExW(
                0, L"COMBOBOX", L"",
                comboStyle, 185, 60, 350, 260,
                hwnd, nullptr, inst, nullptr
            );

            picker->competition = CreateWindowExW(
                0, L"COMBOBOX", L"",
                comboStyle, 555, 60, 175, 260,
                hwnd, nullptr, inst, nullptr
            );

            picker->week = CreateWindowExW(
                0, L"COMBOBOX", L"",
                comboStyle, 745, 60, 115, 260,
                hwnd, nullptr, inst, nullptr
            );

            picker->team = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                20, 120, 450, 25,
                hwnd, nullptr, inst, nullptr
            );

            HWND apply = CreateWindowExW(
                0, L"BUTTON", L"APLICAR FILTROS",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                485, 115, 160, 32,
                hwnd, reinterpret_cast<HMENU>(45121),
                inst, nullptr
            );

            picker->status = CreateWindowExW(
                0, L"STATIC", L"",
                WS_CHILD | WS_VISIBLE,
                665, 121, 390, 25,
                hwnd, nullptr, inst, nullptr
            );

            picker->list = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL |
                WS_HSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                20, 160, 1030, 335,
                hwnd, reinterpret_cast<HMENU>(45120),
                inst, nullptr
            );

            picker->details = CreateWindowExW(
                0, L"STATIC", L"",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                20, 505, 1030, 66,
                hwnd, nullptr, inst, nullptr
            );

            HWND reportButton = CreateWindowExW(
                0, L"BUTTON", L"VER INFORME DEL PARTIDO",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                300, 575, 285, 34,
                hwnd, reinterpret_cast<HMENU>(45123),
                inst, nullptr
            );

            HWND close = CreateWindowExW(
                0, L"BUTTON", L"VOLVER AL HISTORIAL",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                20, 575, 250, 34,
                hwnd, reinterpret_cast<HMENU>(45122),
                inst, nullptr
            );

            if (!picker->season || !picker->division ||
                !picker->competition || !picker->week ||
                !picker->team || !picker->status ||
                !picker->list || !picker->details ||
                !apply || !close || !reportButton) {
                return -1;
            }

            const HFONT font = reinterpret_cast<HFONT>(
                GetStockObject(DEFAULT_GUI_FONT)
            );

            for (HWND control : {
                picker->season, picker->division,
                picker->competition, picker->week,
                picker->team, picker->status,
                picker->list, picker->details,
                apply, close, reportButton
            }) {
                SendMessageW(
                    control, WM_SETFONT,
                    reinterpret_cast<WPARAM>(font), TRUE
                );
            }

            std::set<int> seasons;
            std::set<int> weeks;
            std::set<std::wstring> divisions;
            std::set<std::wstring> competitions;

            for (size_t i = 0;
                 i < picker->career->worldMatchHistory.size();
                 ++i) {
                const WorldMatchRecord& match =
                    picker->career->worldMatchHistory[i];

                seasons.insert(match.season);
                weeks.insert(match.week);

                const std::wstring& category =
                    picker->classifiedDivisions[i];

                if (category !=
                        L"Tercera División B (intergrupo histórico)" &&
                    category !=
                        L"Tercera División B (grupo no determinable)") {
                    divisions.insert(category);
                }

                competitions.insert(
                    footballito_final_dashboard::asWide(
                        match.competition
                    )
                );
            }

            SendMessageW(
                picker->season, CB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>(L"Todas")
            );

            int initialSeason = 0;
            int bestSeason = -1;

            for (auto it = seasons.rbegin();
                 it != seasons.rend(); ++it) {
                const std::wstring label = std::to_wstring(*it);

                const LRESULT row = SendMessageW(
                    picker->season, CB_ADDSTRING, 0,
                    reinterpret_cast<LPARAM>(label.c_str())
                );

                if (row >= 0) {
                    SendMessageW(
                        picker->season, CB_SETITEMDATA,
                        static_cast<WPARAM>(row),
                        static_cast<LPARAM>(*it)
                    );

                    if (*it == picker->career->currentSeason) {
                        initialSeason = static_cast<int>(row);
                    } else if (*it > bestSeason) {
                        bestSeason = *it;
                        if (initialSeason == 0) {
                            initialSeason = static_cast<int>(row);
                        }
                    }
                }

            }

            SendMessageW(
                picker->season, CB_SETCURSEL, initialSeason, 0
            );

            SendMessageW(
                picker->division, CB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>(L"Todas las divisiones")
            );

            std::vector<std::wstring> orderedDivisions(
                divisions.begin(), divisions.end()
            );

            std::sort(
                orderedDivisions.begin(),
                orderedDivisions.end(),
                [](const std::wstring& a, const std::wstring& b) {
                    const int rankA =
                        footballitoWorldDivisionRank1427F(a);
                    const int rankB =
                        footballitoWorldDivisionRank1427F(b);

                    if (rankA != rankB) {
                        return rankA < rankB;
                    }

                    return a < b;
                }
            );

            for (const auto& division : orderedDivisions) {
                SendMessageW(
                    picker->division, CB_ADDSTRING, 0,
                    reinterpret_cast<LPARAM>(division.c_str())
                );
            }

            SendMessageW(picker->division, CB_SETCURSEL, 0, 0);

            SendMessageW(
                picker->competition, CB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>(L"Todas")
            );

            for (const auto& competition : competitions) {
                SendMessageW(
                    picker->competition, CB_ADDSTRING, 0,
                    reinterpret_cast<LPARAM>(competition.c_str())
                );
            }

            SendMessageW(picker->competition, CB_SETCURSEL, 0, 0);

            SendMessageW(
                picker->week, CB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>(L"Todas")
            );

            for (int week : weeks) {
                const std::wstring label = std::to_wstring(week);

                const LRESULT row = SendMessageW(
                    picker->week, CB_ADDSTRING, 0,
                    reinterpret_cast<LPARAM>(label.c_str())
                );

                if (row >= 0) {
                    SendMessageW(
                        picker->week, CB_SETITEMDATA,
                        static_cast<WPARAM>(row),
                        static_cast<LPARAM>(week)
                    );
                }
            }

            SendMessageW(picker->week, CB_SETCURSEL, 0, 0);
            SendMessageW(picker->list, LB_SETHORIZONTALEXTENT, 2200, 0);

            footballitoWorldFilter1425(*picker);
            return 0;
        }

        case WM_COMMAND:
            if (!picker) return 0;

            if (LOWORD(wp) == 45123 ||
                (LOWORD(wp) == 45120 &&
                 HIWORD(wp) == LBN_DBLCLK)) {
                footballitoOpenWorldReport1437(hwnd, *picker);
                return 0;
            }

            if (LOWORD(wp) == 45121) {
                footballitoWorldFilter1425(*picker);
                return 0;
            }

            if (LOWORD(wp) == 45120 &&
                HIWORD(wp) == LBN_SELCHANGE) {
                footballitoWorldDetails1425(*picker);
                return 0;
            }

            if (LOWORD(wp) == 45122) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_NCDESTROY:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void footballitoOpenWorld1425(
    HWND parent, const Career& career
) {
    if (career.worldMatchHistory.empty()) {
        MessageBoxW(
            parent,
            L"Aun no existen partidos en el historial global.",
            L"Historial global", MB_OK | MB_ICONINFORMATION
        );
        return;
    }

    static const wchar_t* className =
        L"FootballitoWorldHistory1425";

    WNDCLASSW wc{};
    wc.lpfnWndProc = footballitoWorldProc1425;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = className;

    if (!RegisterClassW(&wc) &&
        GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        MessageBoxW(
            parent, L"No se pudo abrir el historial global.",
            L"Footballito", MB_OK | MB_ICONWARNING
        );
        return;
    }

    FootballitoWorldPicker1425 picker{};
    picker.career = &career;

    const int width = 1100;
    const int height = 670;

    HWND hwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        className,
        L"Footballito - Historial global de resultados",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
            WS_CLIPCHILDREN,
        (GetSystemMetrics(SM_CXSCREEN) - width) / 2,
        (GetSystemMetrics(SM_CYSCREEN) - height) / 2,
        width, height, parent, nullptr,
        GetModuleHandleW(nullptr), &picker
    );

    if (!hwnd) {
        MessageBoxW(
            parent, L"No se pudo crear la ventana.",
            L"Footballito", MB_OK | MB_ICONWARNING
        );
        return;
    }

    const BOOL enabled = IsWindowEnabled(parent);

    if (enabled) EnableWindow(parent, FALSE);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetForegroundWindow(hwnd);

    MSG message{};

    while (IsWindow(hwnd)) {
        const BOOL result =
            GetMessageW(&message, nullptr, 0, 0);

        if (result <= 0) {
            if (result == 0) {
                PostQuitMessage(
                    static_cast<int>(message.wParam)
                );
            }
            break;
        }

        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    if (enabled && IsWindow(parent)) {
        EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
    }
}
static LRESULT CALLBACK footballitoArchiveProc1411(
    HWND hwnd, UINT msg, WPARAM wp, LPARAM lp
) {
    if (msg == WM_NCCREATE) {
        const CREATESTRUCTW* cs =
            reinterpret_cast<const CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(
            hwnd, GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(cs->lpCreateParams)
        );
        return TRUE;
    }

    FootballitoArchivePicker1411* picker =
        reinterpret_cast<FootballitoArchivePicker1411*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
        case WM_CREATE: {
            if (!picker || !picker->career) return -1;

            const HINSTANCE instance = GetModuleHandleW(nullptr);

            CreateWindowExW(
                0, L"STATIC",
                L"Historial de encuentros - selecciona un partido",
                WS_CHILD | WS_VISIBLE,
                20, 15, 810, 24,
                hwnd, nullptr, instance, nullptr
            );

            picker->list = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL |
                    LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                20, 46, 810, 340,
                hwnd, reinterpret_cast<HMENU>(45111),
                instance, nullptr
            );

            picker->open = CreateWindowExW(
                0, L"BUTTON", L"VER INFORME DEL PARTIDO",
                WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                20, 404, 270, 34,
                hwnd, reinterpret_cast<HMENU>(45112),
                instance, nullptr
            );

            picker->close = CreateWindowExW(
                0, L"BUTTON", L"VOLVER AL CLUB",
                WS_CHILD | WS_VISIBLE,
                310, 404, 190, 34,
                hwnd, reinterpret_cast<HMENU>(45113),
                instance, nullptr
            );

            HWND worldButton = CreateWindowExW(
                0, L"BUTTON", L"HISTORIAL GLOBAL",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                525, 404, 280, 34,
                hwnd, reinterpret_cast<HMENU>(45114),
                instance, nullptr
            );

            if (!picker->list || !picker->open ||
                !picker->close || !worldButton) {
                return -1;
            }

            const HFONT font = reinterpret_cast<HFONT>(
                GetStockObject(DEFAULT_GUI_FONT));

            SendMessageW(picker->list, WM_SETFONT,
                         reinterpret_cast<WPARAM>(font), TRUE);
            SendMessageW(picker->open, WM_SETFONT,
                         reinterpret_cast<WPARAM>(font), TRUE);
            SendMessageW(picker->close, WM_SETFONT,
                         reinterpret_cast<WPARAM>(font), TRUE);

            const auto& archive = picker->career->matchArchive;

            for (size_t n = archive.size(); n > 0; --n) {
                const size_t i = n - 1;
                const MatchArchiveEntry& item = archive[i];

                std::wstring label =
                    footballitoArchiveDate1414(item, *picker->career);

                label += L"  |  ";
                label += footballito_final_dashboard::asWide(
                    item.report.competitionLabel);
                label += L"  |  ";

                label += footballitoArchiveClub1414(item, *picker->career);

                label += L"  ";
                label += std::to_wstring(item.report.myGoals);
                label += L" - ";
                label += std::to_wstring(item.report.oppGoals);
                label += L"  ";
                label += footballito_final_dashboard::asWide(
                    item.report.opponentName);

                label += L"  |  ";
                label += footballitoArchiveStadium1415(
                    item, *picker->career);

                label += L" (";
                label += footballito_final_dashboard::asWide(
                    item.report.venueLabel);
                label += L")";

                const LRESULT row = SendMessageW(
                    picker->list, LB_ADDSTRING, 0,
                    reinterpret_cast<LPARAM>(label.c_str()));

                if (row >= 0) {
                    SendMessageW(
                        picker->list, LB_SETITEMDATA,
                        static_cast<WPARAM>(row),
                        static_cast<LPARAM>(i));
                }
            }

            if (!archive.empty()) {
                SendMessageW(picker->list, LB_SETCURSEL, 0, 0);
            }

            return 0;
        }

        case WM_SIZE: {
            if (!picker || !picker->list) return 0;

            const int width = static_cast<int>(LOWORD(lp));
            const int height = static_cast<int>(HIWORD(lp));

            MoveWindow(picker->list, 20, 46,
                       (width > 40 ? width - 40 : 1),
                       (height > 138 ? height - 138 : 1), TRUE);

            MoveWindow(picker->open, 20, height - 66,
                       270, 34, TRUE);
            MoveWindow(picker->close, 310, height - 66,
                       190, 34, TRUE);

            HWND worldButton = GetDlgItem(hwnd, 45114);
            if (worldButton) {
                MoveWindow(worldButton, 525, height - 66,
                           280, 34, TRUE);
            }
            return 0;
        }

        case WM_COMMAND:
            if (!picker) return 0;

            if (LOWORD(wp) == 45114 &&
                HIWORD(wp) == BN_CLICKED) {
                if (picker->career) {
                    footballitoOpenWorld1425(
                        hwnd, *picker->career
                    );
                }
                return 0;
            }

            if (LOWORD(wp) == 45112 ||
                (LOWORD(wp) == 45111 &&
                 HIWORD(wp) == LBN_DBLCLK)) {
                footballitoShowArchivedMatch1411(hwnd, *picker);
                return 0;
            }

            if (LOWORD(wp) == 45113) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_NCDESTROY:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

void openMatchArchive(AppState& state) {
    // FOOTBALLITO_ARCHIVE_UI_1411
    if (state.career.matchArchive.empty()) {
        MessageBoxW(
            state.window, L"Todavia no hay partidos archivados.",
            L"Historial de partidos", MB_OK | MB_ICONINFORMATION);
        return;
    }

    static const wchar_t* className =
        L"FootballitoArchivePicker1411";

    WNDCLASSW wc{};
    wc.lpfnWndProc = footballitoArchiveProc1411;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = className;

    if (!RegisterClassW(&wc) &&
        GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        MessageBoxW(state.window, L"No se pudo iniciar el historial.",
                    L"Footballito", MB_OK | MB_ICONWARNING);
        return;
    }

    FootballitoArchivePicker1411 picker{};
    picker.career = &state.career;

    const int width = 880;
    const int height = 520;

    HWND hwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME, className,
        L"Footballito - Historial de partidos",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        (GetSystemMetrics(SM_CXSCREEN) - width) / 2,
        (GetSystemMetrics(SM_CYSCREEN) - height) / 2,
        width, height, state.window, nullptr,
        GetModuleHandleW(nullptr), &picker
    );

    if (!hwnd) {
        MessageBoxW(state.window, L"No se pudo abrir el historial.",
                    L"Footballito", MB_OK | MB_ICONWARNING);
        return;
    }

    const BOOL enabled = IsWindowEnabled(state.window);

    if (enabled) EnableWindow(state.window, FALSE);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetForegroundWindow(hwnd);

    MSG message{};
    while (IsWindow(hwnd)) {
        const BOOL result = GetMessageW(&message, nullptr, 0, 0);

        if (result <= 0) {
            if (result == 0) {
                PostQuitMessage(static_cast<int>(message.wParam));
            }
            break;
        }

        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    if (enabled && IsWindow(state.window)) {
        EnableWindow(state.window, TRUE);
        SetForegroundWindow(state.window);
    }
}
void openLastSavedMatchSummary(AppState& state) {
    // FOOTBALLITO_LAST_MATCH_ENTRY_1400
    if (!state.career.myTeam ||
        state.career.lastMatchCenter.opponentName.empty()) {
        MessageBoxW(
            state.window,
            L"No existe un ultimo partido guardado para consultar.",
            L"Footballito",
            MB_OK | MB_ICONINFORMATION
        );
        return;
    }

    const MatchCenterSnapshot& match = state.career.lastMatchCenter;
    const std::wstring club =
        footballito_final_dashboard::asWide(state.career.myTeam->name);
    const std::wstring rival =
        footballito_final_dashboard::asWide(match.opponentName);

    const bool local =
        match.venueLabel.find("Local") != std::string::npos ||
        match.venueLabel.find("local") != std::string::npos ||
        match.venueLabel.find("Casa") != std::string::npos;

    footballito_final_dashboard::Summary screen{};

    screen.managedTeam = club;
    screen.homeName = local ? club : rival;
    screen.awayName = local ? rival : club;
    screen.homeGoals = local ? match.myGoals : match.oppGoals;
    screen.awayGoals = local ? match.oppGoals : match.myGoals;

    screen.competition =
        footballito_final_dashboard::asWide(match.competitionLabel) +
        L"  |  " +
        footballito_final_dashboard::asWide(match.venueLabel);

    screen.figure = footballito_final_dashboard::asWide(
        state.career.lastMatchPlayerOfTheMatch
    );
    screen.analysis =
        footballito_final_dashboard::asWide(match.dominanceSummary);
    screen.tactics =
        footballito_final_dashboard::asWide(match.tacticalSummary);
    screen.fatigue =
        footballito_final_dashboard::asWide(match.fatigueSummary);
    screen.impact =
        footballito_final_dashboard::asWide(match.postMatchImpact);

    screen.myPossession = match.myPossession;
    screen.oppPossession = match.oppPossession;
    screen.myShots = match.myShots;
    screen.oppShots = match.oppShots;
    screen.myOnTarget = match.myShotsOnTarget;
    screen.oppOnTarget = match.oppShotsOnTarget;
    screen.myCorners = match.myCorners;
    screen.oppCorners = match.oppCorners;
    screen.myXgTenths = match.myExpectedGoalsTenths;
    screen.oppXgTenths = match.oppExpectedGoalsTenths;
    screen.mySubs = match.mySubstitutions;
    screen.oppSubs = match.oppSubstitutions;

    for (const std::string& event : match.timelineLines) {
        screen.timeline.push_back(
            footballito_final_dashboard::asWide(event)
        );
    }

    if (screen.timeline.empty()) {
        for (const std::string& event : state.career.lastMatchEvents) {
            screen.timeline.push_back(
                footballito_final_dashboard::asWide(event)
            );
        }
    }

    for (const std::string& rating : match.playerRatingLines) {
        screen.ratings.push_back(
            footballito_final_dashboard::asWide(rating)
        );
    }

    if (!footballito_final_dashboard::show(state.window, screen)) {
        MessageBoxW(
            state.window,
            L"No fue posible abrir el resumen guardado.",
            L"Footballito",
            MB_OK | MB_ICONWARNING
        );
    }
}
void completeSimulationWeek(AppState& state, LPARAM payload) {
    std::unique_ptr<SimulationJobResult> job(reinterpret_cast<SimulationJobResult*>(payload));
    if (!job) return;

    state.career = std::move(job->career);
    relinkCareerPointers(state.career, job->managedTeamName);
    syncCombosFromCareer(state);

    bool postSimulationSaveFailed = false;
    if (job->result.ok) {
        setSimulationProgress(state, "Autosave",
                              "Guardando el progreso despues de simular.", 96);
        UpdateWindow(state.window);
        postSimulationSaveFailed = !saveCareerService(state.career).ok;
    }

    setSimulationProgress(state, "Finalizando", "Refrescando paneles y estado de carrera.", 100);
    refreshAll(state);
    UpdateWindow(state.window);
    pumpGuiMessagesFor(550);

    state.actionInProgress = false;
    if (state.simulateButton) setWindowTextUtf8(state.simulateButton, "Simular");
    // FOOTBALLITO_MATCH_FINAL_SUMMARY_1388
    const bool showFinalMatchSummary =
        job->result.ok &&
        !state.matchCenter.homeTeam.empty() &&
        !state.matchCenter.awayTeam.empty() &&
        !state.career.lastMatchCenter.opponentName.empty();
    // FOOTBALLITO_FINAL_DASHBOARD_1390: conservar local/visita antes de limpiar la vista.
    const bool finalDashboardUserIsHome = state.matchCenter.userIsHome;
    const std::string finalDashboardHomeName = state.matchCenter.homeTeam;
    const std::string finalDashboardAwayName = state.matchCenter.awayTeam;
    state.matchCenter = MatchCenterUiState{};
    state.liveMatchDecisionBridge.reset();
    state.incomingOfferDecisionBridge.reset();
    state.managerJobDecisionBridge.reset();
    // FOOTBALLITO_1454Q14G6B_TRANSICION_CORREGIDA
    // Conservar la pantalla de progreso bajo el resumen modal.
    if (showFinalMatchSummary) {
        const MatchCenterSnapshot& snapshot = state.career.lastMatchCenter;

        const auto toWide = [](const std::string& value) -> std::wstring {
            if (value.empty()) return L"";
            const int length = MultiByteToWideChar(
                CP_UTF8, 0, value.c_str(),
                static_cast<int>(value.size()), nullptr, 0
            );
            if (length <= 0) return L"";
            std::wstring result(static_cast<size_t>(length), L'\0');
            MultiByteToWideChar(
                CP_UTF8, 0, value.c_str(),
                static_cast<int>(value.size()), &result[0], length
            );
            return result;
        };

        const auto formatXg = [](int tenths) -> std::wstring {
            return std::to_wstring(tenths / 10) + L"." +
                   std::to_wstring(tenths % 10);
        };

        const std::wstring club = state.career.myTeam
            ? toWide(state.career.myTeam->name)
            : L"Tu equipo";
        const std::wstring rival = toWide(snapshot.opponentName);

        std::wstring report = L"FINAL DEL PARTIDO\r\n\r\n";
        report += club + L" " + std::to_wstring(snapshot.myGoals);
        report += L" - " + std::to_wstring(snapshot.oppGoals);
        report += L" " + rival;

        report += L"\r\n\r\nESTADISTICAS (TU EQUIPO / RIVAL)";
        report += L"\r\nTiros: " + std::to_wstring(snapshot.myShots) +
                  L" / " + std::to_wstring(snapshot.oppShots);
        report += L"\r\nTiros al arco: " +
                  std::to_wstring(snapshot.myShotsOnTarget) +
                  L" / " + std::to_wstring(snapshot.oppShotsOnTarget);
        report += L"\r\nPosesion: " +
                  std::to_wstring(snapshot.myPossession) + L"% / " +
                  std::to_wstring(snapshot.oppPossession) + L"%";
        report += L"\r\nCorners: " +
                  std::to_wstring(snapshot.myCorners) + L" / " +
                  std::to_wstring(snapshot.oppCorners);
        report += L"\r\nxG: " +
                  formatXg(snapshot.myExpectedGoalsTenths) + L" / " +
                  formatXg(snapshot.oppExpectedGoalsTenths);
        report += L"\r\nSustituciones: " +
                  std::to_wstring(snapshot.mySubstitutions) + L" / " +
                  std::to_wstring(snapshot.oppSubstitutions);

        if (!state.career.lastMatchPlayerOfTheMatch.empty()) {
            report += L"\r\n\r\nFigura: " +
                      toWide(state.career.lastMatchPlayerOfTheMatch);
        }

        report += L"\r\n\r\nPresiona Aceptar para volver al club.";

        footballito_final_dashboard::Summary screen{};
        screen.managedTeam = club;
        screen.homeName = toWide(finalDashboardHomeName);
        screen.awayName = toWide(finalDashboardAwayName);
        if (screen.homeName.empty()) {
            screen.homeName = finalDashboardUserIsHome ? club : rival;
        }
        if (screen.awayName.empty()) {
            screen.awayName = finalDashboardUserIsHome ? rival : club;
        }
        screen.homeGoals = finalDashboardUserIsHome ? snapshot.myGoals : snapshot.oppGoals;
        screen.awayGoals = finalDashboardUserIsHome ? snapshot.oppGoals : snapshot.myGoals;
        screen.competition = toWide(snapshot.competitionLabel) + L"  |  " +
                             toWide(snapshot.venueLabel);
        screen.figure = toWide(state.career.lastMatchPlayerOfTheMatch);
        screen.analysis = toWide(snapshot.dominanceSummary);
        screen.tactics = toWide(snapshot.tacticalSummary);
        screen.fatigue = toWide(snapshot.fatigueSummary);
        screen.impact = toWide(snapshot.postMatchImpact);
        screen.myPossession = snapshot.myPossession;
        screen.oppPossession = snapshot.oppPossession;
        screen.myShots = snapshot.myShots;
        screen.oppShots = snapshot.oppShots;
        screen.myOnTarget = snapshot.myShotsOnTarget;
        screen.oppOnTarget = snapshot.oppShotsOnTarget;
        screen.myCorners = snapshot.myCorners;
        screen.oppCorners = snapshot.oppCorners;
        screen.myXgTenths = snapshot.myExpectedGoalsTenths;
        screen.oppXgTenths = snapshot.oppExpectedGoalsTenths;
        screen.mySubs = snapshot.mySubstitutions;
        screen.oppSubs = snapshot.oppSubstitutions;
        for (const auto& line : snapshot.timelineLines) {
            screen.timeline.push_back(toWide(line));
        }
        if (screen.timeline.empty()) {
            for (const auto& line : state.career.lastMatchEvents) {
                screen.timeline.push_back(toWide(line));
            }
        }
        for (const auto& line : snapshot.playerRatingLines) {
            screen.ratings.push_back(toWide(line));
        }
        if (!footballito_final_dashboard::show(state.window, screen)) {
            MessageBoxW(state.window, report.c_str(),
                        L"Footballito - Resumen final", MB_OK | MB_ICONINFORMATION);
        }
    }
    clearSimulationProgress(state);
    // Restore button states after the simulation is no longer busy.
    refreshAll(state);
    if (postSimulationSaveFailed) {
        setStatus(state, "La simulacion termino, pero no se pudo guardar el progreso.");
        MessageBoxW(
            state.window,
            L"La simulacion termino, pero no se pudo guardar automaticamente.\n"
            L"Usa Guardar antes de cerrar Footballito.",
            L"Error de guardado",
            MB_OK | MB_ICONWARNING
        );
    } else {
        const std::string status = job->result.messages.empty()
            ? "Simulacion finalizada."
            : job->result.messages.back();
        setStatus(state, job->result.ok
            ? status + " Progreso guardado."
            : status);
    }
}

void validateSystem(AppState& state) {
    setStatus(state, "Ejecutando auditoria de datos...");
    UpdateWindow(state.window);
    ValidationSuiteSummary summary = runValidationService();
    const std::wstring dialogText = buildValidationDialogText(summary);
    if (summary.ok) {
        MessageBoxW(state.window, dialogText.c_str(), L"Football Manager", MB_OK | MB_ICONINFORMATION);
        setStatus(state, "Auditoria completada sin fallas.");
    } else {
        career_events::EventNotificationSystem::recordEvent(
            career_events::EventType::ManagerAlert,
            "Auditoria con fallas",
            "La auditoria del sistema detecto errores o advertencias que requieren revision."
        );
        MessageBoxW(state.window, dialogText.c_str(), L"Football Manager", MB_OK | MB_ICONWARNING);
        setStatus(state, "Auditoria completada con fallas.");
    }
}

void runScoutingAction(AppState& state) {
    ServiceResult result = state.currentPage == GuiPage::News
        ? createScoutingAssignmentService(state.career, "", "", 3)
        : scoutPlayersService(state.career, "Todas", "");
    finalizeAction(state, result, "Scouting", true);
}

void runBuyAction(AppState& state) {
    if (state.currentPage != GuiPage::Transfers) return;
    std::string sellerTeamName;
    std::string playerName;
    if (!selectedTransferTarget(state, sellerTeamName, playerName)) {
        MessageBoxW(state.window, L"Selecciona un objetivo del mercado.", L"Mercado", MB_OK | MB_ICONINFORMATION);
        return;
    }
    Team* seller = state.career.findTeamByName(sellerTeamName);
    const Player* player = seller ? findPlayerInTeam(*seller, playerName) : nullptr;
    if (!state.career.myTeam || !seller || !player) {
        MessageBoxW(state.window, L"No se pudo leer el objetivo seleccionado.", L"Mercado", MB_OK | MB_ICONWARNING);
        return;
    }
    const NegotiationProfile profile = guiTransferProfileForTarget(state.career, *seller, *player);
    const NegotiationPromise promise = guiPromiseForTarget(*state.career.myTeam, *player);
    // Etapa 1: negociar el precio con el club vendedor.
    ClubTransferDialogResult clubDialog =
        showClubTransferDialog(
            state,
            *state.career.myTeam,
            *seller,
            *player
        );

    if (!clubDialog.accepted) {
        setStatus(
            state,
            "Fichaje cancelado: no hubo acuerdo con el vendedor."
        );
        return;
    }

    // Etapa 2: negociar las condiciones del futbolista.
    PlayerTransferDialogResult playerDialog =
        showPlayerTransferDialog(
            state,
            *state.career.myTeam,
            *seller,
            *player,
            clubDialog.session,
            profile,
            promise
        );

    if (!playerDialog.accepted) {
        setStatus(
            state,
            "Fichaje cancelado: no hubo acuerdo contractual."
        );
        return;
    }

    // Confirmacion final antes de completar la compra.
    // No modificar presupuestos ni plantillas si se elige No.
    const TransferOffer& finalTransfer =
        clubDialog.session.agreedTerms;
    const ContractOffer& finalContract =
        playerDialog.session.agreedTerms;

    std::wstring confirmation =
        L"Revisa las condiciones antes de formalizar el fichaje.\n\n";

    confirmation += L"Jugador: ";
    confirmation += utf8ToWide(playerName);
    confirmation += L"\nClub vendedor: ";
    confirmation += utf8ToWide(sellerTeamName);
    confirmation += L"\nClub comprador: ";
    confirmation += utf8ToWide(state.career.myTeam->name);

    confirmation += L"\n\nPrecio del traspaso: $";
    confirmation += std::to_wstring(finalTransfer.transferFee);
    confirmation += L"\nSalario semanal: $";
    confirmation += std::to_wstring(finalContract.wage);
    confirmation += L"\nDuracion: ";
    confirmation += std::to_wstring(finalContract.contractWeeks);
    confirmation += L" semanas";
    confirmation += L"\nPrima de fichaje: $";
    confirmation += std::to_wstring(finalContract.signingBonus);
    confirmation += L"\nHonorarios del agente: $";
    confirmation += std::to_wstring(finalContract.agentFee);
    confirmation += L"\nBono de fidelidad: $";
    confirmation += std::to_wstring(finalContract.loyaltyBonus);
    confirmation += L"\nBono por partido: $";
    confirmation += std::to_wstring(finalContract.appearanceBonus);
    confirmation += L"\nClausula de rescision: $";
    confirmation += std::to_wstring(finalContract.releaseClause);
    confirmation += L"\nRol prometido: ";
    confirmation += utf8ToWide(finalContract.promisedRole);

    confirmation +=
        L"\n\nSe verificaran nuevamente los acuerdos, "
        L"el mercado y el presupuesto.\n"
        L"Si eliges No, no se formalizara el fichaje.\n\n"
        L"Deseas confirmar esta compra?";

    const int confirmationAnswer = MessageBoxW(
        state.window,
        confirmation.c_str(),
        L"Confirmar fichaje",
        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2
    );

    if (confirmationAnswer != IDYES) {
        setStatus(
            state,
            "Fichaje cancelado antes de formalizar la compra."
        );
        return;
    }

    // Etapa 3: verificar los dos acuerdos y formalizar
    // la compra mediante el servicio transaccional.
    ServiceResult result =
        finalizeInteractiveTransferService(
            state.career,
            clubDialog.session,
            playerDialog.session,
            profile,
            promise
        );

    prependNegotiationPlan(
        result,
        profile,
        promise,
        "compra interactiva"
    );

    // FOOTBALLITO_SAVE_AFTER_INTERACTIVE_TRANSFER_1454Q14H110
    finalizeAction(state, result, "Fichaje");
    if (result.ok) {
        const ServiceResult saveResult = saveCareerService(state.career);
        if (saveResult.ok) {
            // FOOTBALLITO_TRANSFER_SAVE_FEEDBACK_1454Q14H177
            setStatus(state, "Fichaje completado y guardado correctamente.");
            MessageBoxW(
                state.window,
                L"El fichaje se completo y la carrera se guardo correctamente.",
                L"Fichaje guardado",
                MB_OK | MB_ICONINFORMATION
            );
        } else {
            const std::string detail = saveResult.messages.empty()
                ? "No se pudo guardar la carrera."
                : saveResult.messages.back();
            setStatus(state, "Fichaje completado, pero SIN GUARDAR. " + detail);
            MessageBoxW(
                state.window,
                L"El fichaje se completo, pero no pudo guardarse.\n"
                L"Usa Guardar (Ctrl+S) antes de salir.",
                L"Fichaje sin guardar",
                MB_OK | MB_ICONWARNING
            );
        }
    }
}

void runPreContractAction(AppState& state) {
    if (state.currentPage != GuiPage::Transfers) return;
    std::string sellerTeamName;
    std::string playerName;
    if (!selectedTransferTarget(state, sellerTeamName, playerName)) {
        MessageBoxW(state.window, L"Selecciona un objetivo del mercado.", L"Precontrato", MB_OK | MB_ICONINFORMATION);
        return;
    }
    Team* seller = state.career.findTeamByName(sellerTeamName);
    const Player* player = seller ? findPlayerInTeam(*seller, playerName) : nullptr;
    if (!state.career.myTeam || !seller || !player) {
        MessageBoxW(state.window, L"No se pudo leer el objetivo seleccionado.", L"Precontrato", MB_OK | MB_ICONWARNING);
        return;
    }
    const NegotiationPromise promise = guiPromiseForTarget(*state.career.myTeam, *player);
    const NegotiationProfile profile =
        (player->skill >= state.career.myTeam->getAverageSkill() + 5) ? NegotiationProfile::Safe
                                                                      : NegotiationProfile::Balanced;
    ServiceResult result = signPreContractService(state.career, sellerTeamName, playerName, profile, promise);
    prependNegotiationPlan(result, profile, promise, "precontrato contextual");
    finalizeAction(state, result, "Precontrato");
}

void runLoanAction(AppState& state) {
    constexpr int kDefaultLoanWeeks = 26;
    if (state.currentPage == GuiPage::Transfers) {
        std::string sellerTeamName;
        std::string playerName;
        if (!selectedTransferTarget(state, sellerTeamName, playerName)) {
            MessageBoxW(state.window, L"Selecciona un objetivo del mercado.", L"Cesion", MB_OK | MB_ICONINFORMATION);
            return;
        }
        ServiceResult result = loanInPlayerService(state.career, sellerTeamName, playerName, kDefaultLoanWeeks);
        finalizeAction(state, result, "Cesion entrante");
        return;
    }

    if (state.currentPage == GuiPage::Squad || state.currentPage == GuiPage::Youth) {
        std::string playerName;
        if (!selectedManagedPlayerName(state, playerName)) {
            MessageBoxW(state.window, L"Selecciona un jugador de tu plantilla.", L"Ceder jugador", MB_OK | MB_ICONINFORMATION);
            return;
        }
        const Player* player = findManagedPlayer(state.career, playerName);
        if (!player) {
            MessageBoxW(state.window, L"No se encontro el jugador seleccionado.", L"Ceder jugador", MB_OK | MB_ICONWARNING);
            return;
        }
        const std::string destination = recommendedLoanDestination(state.career, *player);
        if (destination.empty()) {
            MessageBoxW(state.window,
                        L"No hay un club destino con cupo para recibir la cesion.",
                        L"Ceder jugador",
                        MB_OK | MB_ICONINFORMATION);
            return;
        }
        ServiceResult result = loanOutPlayerService(state.career, playerName, destination, kDefaultLoanWeeks);
        finalizeAction(state, result, "Cesion saliente");
        return;
    }

    MessageBoxW(state.window, L"Abre Fichajes para pedir cesiones o Plantilla para ceder jugadores.", L"Cesion", MB_OK | MB_ICONINFORMATION);
}

void runRenewAction(AppState& state) {
    int row = selectedListViewRow(state.squadList);
    if (row < 0 || (state.currentPage != GuiPage::Squad && state.currentPage != GuiPage::Youth && state.currentPage != GuiPage::Finances)) {
        MessageBoxW(state.window, L"Selecciona un jugador.", L"Renovar", MB_OK | MB_ICONINFORMATION);
        return;
    }
    const std::string playerName = listViewText(state.squadList, row, 0);
    Team* team = state.career.myTeam;
    Player* player = team ? findMutablePlayer(*team, playerName) : nullptr;
    if (!team || !player) {
        MessageBoxW(state.window, L"No se pudo leer el jugador seleccionado.", L"Renovar", MB_OK | MB_ICONWARNING);
        return;
    }
    if (player->lastRenewedSeason ==
        state.career.currentSeason) {

        MessageBoxW(
            state.window,
            L"Este jugador ya ha renovado su contrato "
            L"esta temporada.\n\n"
            L"Podras negociar nuevamente en la "
            L"proxima temporada.",
            L"Jugador ya renovado",
            MB_OK | MB_ICONINFORMATION
        );

        return;
    }

    const NegotiationPromise promise =
        guiPromiseForTarget(*team, *player);

    const RenewalContractDialogResult dialog =
        showRenewalContractDialog(
            state,
            *team,
            *player,
            promise
        );

    if (dialog.signedContract) {
        finalizeAction(
            state,
            dialog.service,
            "Renovacion"
        );
    }
}

void runSellAction(AppState& state) {
    int row = selectedListViewRow(state.squadList);
    if (row < 0 || state.currentPage == GuiPage::Transfers) {
        MessageBoxW(state.window, L"Selecciona un jugador de tu plantilla.", L"Venta", MB_OK | MB_ICONINFORMATION);
        return;
    }
    ServiceResult result = sellPlayerService(state.career, listViewText(state.squadList, row, 0));
    finalizeAction(state, result, "Venta");
}

void runPlanAction(AppState& state) {
    int row = selectedListViewRow(state.squadList);
    if (row < 0 || (state.currentPage != GuiPage::Squad && state.currentPage != GuiPage::Youth)) {
        MessageBoxW(state.window, L"Selecciona un jugador.", L"Plan individual", MB_OK | MB_ICONINFORMATION);
        return;
    }
    ServiceResult result = state.currentPage == GuiPage::Squad
        ? cyclePlayerInstructionService(state.career, listViewText(state.squadList, row, 0))
        : cyclePlayerDevelopmentPlanService(state.career, listViewText(state.squadList, row, 0));
    finalizeAction(state, result, state.currentPage == GuiPage::Squad ? "Instruccion individual" : "Plan individual");
}

void runInstructionAction(AppState& state) {
    if (state.currentPage == GuiPage::Dashboard) {
        if (dashboardShowsPostWeekDigest(state)) {
            ServiceResult result = applyWeeklyDecisionService(state.career, WeeklyDecision::Auto);
            if (result.ok) consumeLatestWeeklyDigestService(state.career);
            finalizeAction(state, result, "Decision semanal", true);
            return;
        }
        finalizeAction(state, holdTeamMeetingService(state.career), "Reunion");
        return;
    }
    if (state.currentPage == GuiPage::News) {
        ServiceResult result = applyWeeklyDecisionService(state.career, WeeklyDecision::Auto);
        if (result.ok) consumeLatestWeeklyDigestService(state.career);
        finalizeAction(state, result, "Decision semanal", true);
        return;
    }
    if (state.currentPage == GuiPage::Board) {
        finalizeAction(state, reviewStaffStructureService(state.career), "Staff", true);
        return;
    }
    if (state.currentPage == GuiPage::Squad || state.currentPage == GuiPage::Youth) {
        int row = selectedListViewRow(state.squadList);
        if (row < 0) {
            MessageBoxW(state.window, L"Selecciona un jugador.", L"Charla", MB_OK | MB_ICONINFORMATION);
            return;
        }
        finalizeAction(state, talkToPlayerService(state.career, listViewText(state.squadList, row, 0)), "Charla");
        return;
    }
    if (state.currentPage == GuiPage::Tactics || state.currentPage == GuiPage::Calendar) {
        finalizeAction(state, applyMatchPreparationPlanService(state.career), "Plan de partido", true);
        return;
    }
    finalizeAction(state, cycleMatchInstructionService(state.career), "Instruccion");
}

void runShortlistAction(AppState& state) {
    if (state.currentPage != GuiPage::Transfers) return;
    int row = selectedListViewRow(state.tableList);
    if (row < 0) {
        MessageBoxW(state.window, L"Selecciona un objetivo del mercado.", L"Shortlist", MB_OK | MB_ICONINFORMATION);
        return;
    }
    ServiceResult result = shortlistPlayerService(state.career,
                                                  listViewText(state.tableList, row, 10),
                                                  listViewText(state.tableList, row, 0));
    finalizeAction(state, result, "Shortlist");
}

void runFollowShortlistAction(AppState& state) {
    ServiceResult result = followShortlistService(state.career);
    finalizeAction(state, result, "Seguimiento", true);
}

void runUpgradeAction(AppState& state, ClubUpgrade upgrade, const std::string& title) {
    ServiceResult result = upgradeClubService(state.career, upgrade);
    finalizeAction(state, result, title);
}

void openFrontendMenu(AppState& state) {
    pulseFrontendTiming(state);
    setCurrentPage(state, GuiPage::MainMenu);
    setStatus(state,
              state.career.myTeam
                  ? "Volviste al menu principal. Usa Continuar para retomar la carrera activa."
                  : "Menu principal listo. Entra a Jugar o revisa Configuraciones.");
    if (state.menuContinueButton && IsWindowEnabled(state.menuContinueButton)) SetFocus(state.menuContinueButton);
    else if (state.menuPlayButton) SetFocus(state.menuPlayButton);
}

void openSettingsMenu(AppState& state) {
    pulseFrontendTiming(state);
    setCurrentPage(state, GuiPage::Settings);
    setStatus(state, "Configuraciones abiertas. Ajusta frontend, accesibilidad y audio del menu.");
    if (state.menuVolumeButton) SetFocus(state.menuVolumeButton);
}

void openCreditsPage(AppState& state) {
    pulseFrontendTiming(state);
    setCurrentPage(state, GuiPage::Credits);
    setStatus(state, "Creditos abiertos. La portada mantiene la identidad del manager game.");
    if (state.menuBackButton) SetFocus(state.menuBackButton);
}

void openSavesPage(AppState& state) {
    pulseFrontendTiming(state);
    setCurrentPage(state, GuiPage::Saves);
    setStatus(state, "Guardados abiertos. Selecciona un save y usa Abrir o Borrar.");
    if (state.menuLoadButton && IsWindowEnabled(state.menuLoadButton)) SetFocus(state.menuLoadButton);
    else if (state.menuBackButton) SetFocus(state.menuBackButton);
}

void cycleFrontendVolume(AppState& state) {
    game_settings::cycleVolume(state.settings);
    refreshMenuMusicVolume(state);
    markSettingsDirty(state, "Volumen ajustado a " + game_settings::volumeLabel(state.settings.volume) + ".");
}

void cycleFrontendDifficulty(AppState& state) {
    game_settings::cycleDifficulty(state.settings);
    markSettingsDirty(state, "Dificultad actual: " + game_settings::difficultyLabel(state.settings.difficulty) + ".");
}

void cycleFrontendSimulationSpeed(AppState& state) {
    game_settings::cycleSimulationSpeed(state.settings);
    markSettingsDirty(state, "Velocidad actual: " + game_settings::simulationSpeedLabel(state.settings.simulationSpeed) + ".");
}

void cycleFrontendSimulationMode(AppState& state) {
    game_settings::cycleSimulationMode(state.settings);
    markSettingsDirty(state, "Modo de simulacion actual: " + game_settings::simulationModeLabel(state.settings.simulationMode) + ".");
}

void cycleFrontendLanguage(AppState& state) {
    game_settings::cycleLanguage(state.settings);
    markSettingsDirty(state, "Idioma actual: " + game_settings::languageLabel(state.settings.language) + ".");
}

void cycleFrontendTextSpeed(AppState& state) {
    game_settings::cycleTextSpeed(state.settings);
    markSettingsDirty(state, "Velocidad de texto: " + game_settings::textSpeedLabel(state.settings.textSpeed) + ".");
}

void cycleFrontendVisualProfile(AppState& state) {
    game_settings::cycleVisualProfile(state.settings);
    markSettingsDirty(state, "Perfil visual: " + game_settings::visualProfileLabel(state.settings.visualProfile) + ".");
}

void cycleFrontendMenuMusicMode(AppState& state) {
    game_settings::cycleMenuMusicMode(state.settings);
    markSettingsDirty(state, "Musica del frontend: " + game_settings::menuMusicModeLabel(state.settings.menuMusicMode) + ".");
}

void toggleFrontendAudioFade(AppState& state) {
    game_settings::toggleMenuAudioFade(state.settings);
    markSettingsDirty(state, "Audio del menu: " + game_settings::menuAudioFadeLabel(state.settings.menuAudioFade) + ".");
}

void applyFrontendSettings(AppState& state) {
    game_settings::sanitize(state.settings);
    const bool saved = game_settings::saveToDisk(state.settings);
    if (saved) {
        state.savedSettings = state.settings;
        state.settingsDirty = false;
    }
    refreshCurrentPage(state);
    if (!saved) {
        MessageBoxW(state.window,
                    L"No se pudieron guardar los ajustes en disco.",
                    L"Configuraciones",
                    MB_OK | MB_ICONWARNING);
        setStatus(state, "Ajustes aplicados en esta sesion, pero no se pudieron guardar.");
        return;
    }
    setStatus(state, "Ajustes aplicados y guardados: " + game_settings::settingsSummary(state.settings) + ".");
}

void restoreFrontendSettings(AppState& state) {
    state.settings = state.savedSettings;
    game_settings::sanitize(state.settings);
    state.settingsDirty = false;
    refreshCurrentPage(state);
    setStatus(state, "Ajustes restaurados al ultimo estado aplicado.");
}

}  // namespace gui_win32

#endif
