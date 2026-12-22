#include "career/league_fixture_dates.h"
#include "gui/gui_internal.h"
#include "gui/match_formation.h"

#include "gui/gui_audio.h"
#include "gui/gui_dialogs.h"
#include "gui/gui_view_builders.h"

#ifdef _WIN32

#include "utils/utils.h"

#include <algorithm>
#include <functional>
#include <sstream>

namespace gui_win32 {

GuiPageModel buildModel(AppState& state);

namespace {

std::vector<HWND> pageRefreshTargets(const AppState& state) {
    // El formulario ordena sus controles en una sola pasada. WM_SETREDRAW en
    // todas las tablas volveria a mostrar controles ocultos al terminar.
    if (state.currentPage == GuiPage::NewCareer) return {};
    // WM_SETREDRAW(TRUE) volveria a mostrar el filtro sobre el campo de busqueda.
    const bool searching = state.currentPage == GuiPage::Transfers && state.globalSearchActive;
    const bool youth = state.currentPage == GuiPage::Youth;
    const bool customPanel = youth || state.currentPage == GuiPage::Tactics;
    return {
        state.divisionLabel, state.teamLabel, state.managerLabel, state.managerHelpLabel,
        state.divisionCombo, state.teamCombo, state.managerEdit,
        state.newCareerButton, state.loadButton, state.saveButton, state.simulateButton, state.validateButton,
        state.displayModeButton, state.frontMenuButton,
        state.dashboardButton, state.squadButton, state.tacticsButton, state.calendarButton, state.leagueButton,
        state.transfersButton, state.financesButton, state.youthButton, state.boardButton, state.newsButton,
        state.pageTitleLabel, state.breadcrumbLabel, state.infoLabel,
        state.currentPage == GuiPage::Transfers ? nullptr : state.filterLabel, searching ? nullptr : state.filterCombo,
        youth ? nullptr : state.summaryLabel, youth ? nullptr : state.summaryEdit,
        // WM_SETREDRAW(TRUE) volvería a mostrar la tabla sobre la cancha o la ficha juvenil.
        customPanel ? nullptr : state.tableLabel, customPanel ? nullptr : state.tableList,
        state.squadLabel, state.squadList, state.transferLabel, state.transferList,
        state.detailLabel, state.detailEdit, state.newsLabel, state.newsList, state.statusLabel,
        state.scoutActionButton, state.shortlistButton, state.followShortlistButton, state.buyButton,
        state.preContractButton, state.loanButton, state.renewButton, state.sellButton,
        // WM_SETREDRAW(TRUE) volvería a activar el botón oculto al terminar enero.
        state.currentPage == GuiPage::Calendar ? nullptr : state.planButton, state.instructionButton,
        state.youthUpgradeButton, state.trainingUpgradeButton, state.scoutingUpgradeButton, state.stadiumUpgradeButton,
        state.menuContinueButton, state.menuPlayButton, state.menuSettingsButton, state.menuLoadButton,
        state.menuDeleteSaveButton,
        state.menuCreditsButton, state.menuExitButton, state.menuBackButton, state.menuVolumeButton,
        state.menuDifficultyButton, state.menuSpeedButton, state.menuSimulationButton, state.menuLanguageButton,
        state.menuTextSpeedButton, state.menuVisualButton, state.menuMusicModeButton,
        state.menuAudioFadeButton, state.menuApplySettingsButton, state.menuResetSettingsButton,
        state.emptyNewButton, state.emptyLoadButton, state.emptyValidateButton
    };
}

bool dashboardShowsPostWeekDigest(const AppState& state) {
    return state.currentPage == GuiPage::Dashboard &&
           (state.currentModel.summary.content.find("Cierre post-semana") != std::string::npos ||
            state.currentModel.detail.content.find("Cierre post-semana") != std::string::npos);
}

std::string pageCacheKey(const AppState& state, GuiPage page) {
    std::ostringstream out;
    out << static_cast<int>(page) << "|" << state.currentFilter;
    return out.str();
}

template <typename T>
void mixDigest(std::size_t& seed, const T& value) {
    std::hash<T> hasher;
    seed ^= hasher(value) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
}

std::size_t digestLines(const std::vector<std::string>& lines) {
    std::size_t seed = lines.size();
    for (const auto& line : lines) mixDigest(seed, line);
    return seed;
}

std::size_t digestPendingTransfers(const std::vector<PendingTransfer>& transfers) {
    std::size_t seed = transfers.size();
    for (const auto& transfer : transfers) {
        mixDigest(seed, transfer.playerName);
        mixDigest(seed, transfer.fromTeam);
        mixDigest(seed, transfer.toTeam);
        mixDigest(seed, transfer.fee);
        mixDigest(seed, transfer.wage);
        mixDigest(seed, transfer.contractWeeks);
        mixDigest(seed, transfer.effectiveSeason);
        mixDigest(seed, transfer.loanWeeks);
        mixDigest(seed, transfer.preContract);
        mixDigest(seed, transfer.loan);
        mixDigest(seed, transfer.promisedRole);
    }
    return seed;
}

std::size_t digestPlayers(const std::vector<Player>& players) {
    std::size_t seed = players.size();
    for (const auto& player : players) {
        mixDigest(seed, player.name);
        mixDigest(seed, player.position);
        mixDigest(seed, player.age);
        mixDigest(seed, player.skill);
        mixDigest(seed, player.value);
        mixDigest(seed, player.wage);
        mixDigest(seed, player.contractWeeks);
        mixDigest(seed, player.happiness);
        mixDigest(seed, player.currentForm);
        mixDigest(seed, player.fitness);
        mixDigest(seed, player.injured);
        mixDigest(seed, player.injuryWeeks);
        mixDigest(seed, player.matchesSuspended);
    }
    return seed;
}

std::string pageCacheSignature(const AppState& state, GuiPage page) {
    const Career& career = state.career;
    std::size_t digest = static_cast<std::size_t>(page);
    mixDigest(digest, state.currentFilter);
    mixDigest(digest, career.currentSeason);
    mixDigest(digest, career.currentWeek);
    mixDigest(digest, career.boardConfidence);
    mixDigest(digest, career.boardMonthlyObjective);
    mixDigest(digest, career.boardMonthlyProgress);
    mixDigest(digest, state.selectedPlayerName);
    if (page == GuiPage::Transfers) {
        mixDigest(digest, state.globalSearchActive);
        if (state.globalSearchActive) mixDigest(digest, state.globalSearchQuery);
        else if (state.currentFilter == kCombinedTransferFilter) {
            mixDigest(digest, digestLines(state.combinedTransferFilters.criteria));
            mixDigest(digest, state.combinedTransferFilters.query);
        }
    }
    mixDigest(digest, digestLines(career.newsFeed));
    mixDigest(digest, digestLines(career.managerInbox));
    mixDigest(digest, digestLines(career.scoutInbox));
    mixDigest(digest, digestLines(career.scoutingShortlist));
    mixDigest(digest, digestPendingTransfers(career.pendingTransfers));
    if (career.myTeam) {
        mixDigest(digest, career.myTeam->name);
        mixDigest(digest, career.myTeam->budget);
        mixDigest(digest, career.myTeam->debt);
        mixDigest(digest, career.myTeam->sponsorWeekly);
        mixDigest(digest, career.myTeam->morale);
        mixDigest(digest, career.myTeam->points);
        mixDigest(digest, career.myTeam->stadiumLevel);
        mixDigest(digest, career.myTeam->trainingFacilityLevel);
        mixDigest(digest, career.myTeam->youthFacilityLevel);
        mixDigest(digest, digestPlayers(career.myTeam->players));
    }
    return std::to_string(digest);
}

bool canUseCachedModel(const AppState& state) {
    return isHeavyPage(state.currentPage);
}

class ScopedRefreshRedrawLock {
public:
    explicit ScopedRefreshRedrawLock(AppState& state) : state_(state), targets_(pageRefreshTargets(state)) {
        for (HWND target : targets_) {
            if (target && IsWindow(target)) SendMessageW(target, WM_SETREDRAW, FALSE, 0);
        }
    }

    ~ScopedRefreshRedrawLock() {
        for (HWND target : targets_) {
            if (!target || !IsWindow(target)) continue;
            SendMessageW(target, WM_SETREDRAW, TRUE, 0);
            if (IsWindowVisible(target)) {
                RedrawWindow(target, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME);
            }
        }
        if (state_.window) {
            RedrawWindow(state_.window,
                         nullptr,
                         nullptr,
                         RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
        }
        state_.pageRefreshInProgress = false;
    }

private:
    AppState& state_;
    std::vector<HWND> targets_;
};

std::string friendlyPanelTitle(const std::string& title) {
    if (title == "FrontMenuOverview") return "Panorama de arranque";
    if (title == "FrontMenuProfile") return "Perfil del manager";
    if (title == "FrontMenuRoadmap") return "Hoja de ruta";
    if (title == "SaveBrowserOverview") return "Guardados disponibles";
    if (title == "SaveBrowserDetail") return "Detalle del guardado";
    if (title == "SaveBrowserList") return "Lista de guardados";
    if (title == "SettingsDesk") return "Cabina de ajustes";
    if (title == "SettingsImpact") return "Impacto";
    if (title == "SettingsReturn") return "Retorno y estado";
    if (title == "DashboardPanel") return "Centro del club";
    if (title == "LeagueTableView") return "Clasificacion";
    if (title == "MatchSummaryPanel") return "Proximo encuentro";
    if (title == "InjuryListWidget") return "Lesiones";
    if (title == "FixtureListView") return "Calendario";
    if (title == "UpcomingMatchWidget") return "Proximo encuentro";
    if (title == "LastResultPanel") return "Ultimo partido  |  Ver resumen completo >"; // FOOTBALLITO_LAST_MATCH_LINK_1402
    if (title == "TeamStatusPanel") return "Estado del plantel";
    if (title == "ActionCuePanel") return "Proximas acciones";
    if (title == "LeaguePositionWidget") return "Posicion competitiva";
    if (title == "TeamMoraleWidget") return "Estado del vestuario";
    if (title == "PlayerTableView") return "Plantilla";
    if (title == "YouthPlayerTableView") return "Cantera";
    if (title == "PlayerProfilePanel") return "Informe del jugador";
    if (title == "PlayerComparisonPanel") return "Comparador";
    if (title == "SquadSummaryPanel") return "Resumen de plantilla";
    if (title == "YouthSummaryPanel") return "Resumen de cantera";
    if (title == "PlayerDevelopmentPanel") return "Desarrollo";
    if (title == "SquadUnitOverview") return "Balance por lineas";
    if (title == "TacticalSummary") return "Resumen tactico";
    if (title == "TacticsBoard") return "Disposicion en el campo";
    if (title == "FormationSelector") return "Once titular";
    if (title == "LineupSelectionPanel") return "Convocatoria";
    if (title == "TacticalImpactSummary") return "Impacto tactico";
    if (title == "MatchAnalysisPanel") return "Informe tactico";
    if (title == "CalendarSummary") return "Resumen del calendario";
    if (title == "CupAndSeasonNotes") return "Competiciones";
    if (title == "SeasonHistory") return "Historial de temporada";
    if (title == "SeasonFlowController") return "Resumen semanal";
    if (title == "CompetitionSummary") return "Resumen competitivo";
    if (title == "RaceContext") return "Contexto de la tabla";
    if (title == "SeasonRecords") return "Historial reciente";
    if (title == "CompetitionReport") return "Informe de liga";
    if (title == "TransferOverview") return "Resumen del mercado";
    if (title == "TransferSearchPanel") return "Radar de mercado";
    if (title == "TransferMarketView") return "Mercado de fichajes";
    if (title == "TransferTargetCard") return "Objetivo observado";
    if (title == "TransferPipeline") return "Negociaciones y movimientos";
    if (title == "FinanceSummary") return "Resumen financiero";
    if (title == "FinanceBreakdown") return "Balance economico";
    if (title == "SalaryTable") return "Masa salarial";
    if (title == "Infrastructure") return "Infraestructura";
    if (title == "ClubFinancePanel") return "Panel financiero";
    if (title == "BoardObjectives") return "Objetivos de directiva";
    if (title == "BoardObjectiveTable") return "Seguimiento de objetivos";
    if (title == "ClubProfile") return "Perfil del club";
    if (title == "CoachHistory") return "Historial del entrenador";
    if (title == "BoardReport") return "Informe de directiva";
    if (title == "NewsFeedPanel") return "Titulares del mundo";
    if (title == "NewsCardList") return "Titulares";
    if (title == "ActionableInbox") return "Acciones pendientes";
    if (title == "ScoutingInbox") return "Centro del manager";
    if (title == "NewsDetail") return "Detalle";
    if (title == "AlertPanel") return "Alertas";
    if (title == "AlertPanel / NewsFeedPanel") return "Pulso del club";
    if (title == "LaunchChecklistPanel") return "Paso a paso";
    if (title == "GameSetupStatusPanel") return "Estado actual de la partida";
    if (title == "GameSetupChecklistPanel") return "Checklist dinamico";
    return title;
}

std::vector<std::string> filterOptionsForPage(GuiPage page) {
    switch (page) {
        case GuiPage::MainMenu:
        case GuiPage::Settings:
        case GuiPage::Credits:
        case GuiPage::Saves:
        case GuiPage::NewCareer:
            return {};
        case GuiPage::Dashboard: return {"Todo", "Alertas", "Lesiones", "Contratos"};
        case GuiPage::Squad: return {"Todos", "XI", "ARQ", "DEF", "MED", "DEL", "Lesionados"};
        case GuiPage::Tactics: return {"Balanceado", "Presion alta", "Bloque bajo"};
        case GuiPage::Calendar: return {"Proximos 5", "Proximos 10", "Toda la fase", "Esta jornada"};
        case GuiPage::League: return {"Grupo actual", "Tabla general"};
        case GuiPage::Transfers: return transferFilterOptions();
        case GuiPage::Finances: return {"Resumen", "Salarios", "Infraestructura"};
        case GuiPage::Youth: return {"Todos", "Sub-21", "Elite", "Cedidos", "Margen de 8 o más", "Sin partidos"};
        case GuiPage::Board: return {"Resumen", "Objetivos", "Historial"};
        case GuiPage::News: return {"Todo", "Alertas", "Mercado", "Resultados"};
    }
    return {"Todo"};
}

void renderFeed(HWND list, const std::vector<std::string>& lines) {
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    std::vector<std::string> safeLines = lines;
    if (safeLines.empty()) safeLines.push_back("No hay noticias recientes.");
    for (const auto& line : safeLines) {
        std::wstring wide = utf8ToWide(line);
        SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide.c_str()));
    }
}

void renderListPanel(AppState& state, HWND label, HWND list, const ListPanelModel& model) {
    const bool youth = model.title == "YouthPlayerTableView";
    const auto order = youth ? state.youthSort : state.currentModel.appliedTransferSort;
    const bool ordered = (youth || model.title == "TransferMarketView") && order.column >= 0 &&
                         static_cast<size_t>(order.column) < model.columns.size();
    std::string title = friendlyPanelTitle(model.title);
    std::wstring marker;
    if (ordered) {
        marker = order.ascending ? L"\u25b2 " : L"\u25bc ";
        title = (youth ? "Juveniles  " : "Mercado  ") + wideToUtf8(marker + model.columns[order.column].first);
        if (youth && model.rows.empty()) title = "Sin juveniles para este filtro";
    }
    updateDynamicStaticText(state, label, title);

    if (list && list == state.squadList) {
        ListView_SetExtendedListViewStyleEx(list, LVS_EX_GRIDLINES, youth ? 0 : LVS_EX_GRIDLINES);
    }
    if (list == state.transferList) {
        const bool actionPanel =
            state.currentPage == GuiPage::Dashboard &&
            model.title == "ActionCuePanel";

        HIMAGELIST desired = actionPanel && state.dashboardActionRowImageList
            ? state.dashboardActionRowImageList
            : state.teamLogoImageList;

        if (desired && ListView_GetImageList(list, LVSIL_SMALL) != desired) {
            ListView_SetImageList(list, desired, LVSIL_SMALL);
        }
    }
    resetListViewColumns(list, model.columns);
    if (ordered && !youth) {
        std::wstring heading = marker + model.columns[order.column].first;
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT;
        column.pszText = heading.data();
        SendMessageW(list, LVM_SETCOLUMNW, order.column, reinterpret_cast<LPARAM>(&column));
    }
    clearListView(list);
    for (const auto& row : model.rows) {
        addListViewRow(list, row);
    }
    int selectedRow = -1;
    if (state.currentPage == GuiPage::Transfers && list == state.tableList) {
        for (size_t i = 0; i < model.rows.size(); ++i) {
            const auto& row = model.rows[i];
            if (row.size() > 10 && row[0] == state.selectedTransferPlayer && row[10] == state.selectedTransferClub) {
                selectedRow = static_cast<int>(i);
                break;
            }
        }
    } else if ((state.currentPage == GuiPage::Squad ||
                state.currentPage == GuiPage::Youth ||
                state.currentPage == GuiPage::Tactics) &&
               list == state.squadList) {
        for (size_t i = 0; i < model.rows.size(); ++i) {
            const auto& row = model.rows[i];
            if (!row.empty() && row[0] == state.selectedPlayerName) {
                selectedRow = static_cast<int>(i);
                break;
            }
        }
    }
    if (selectedRow >= 0) {
        ListView_SetItemState(list, selectedRow, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list, selectedRow, FALSE);
    }
    applyTeamLogosToList(state, list, model);
    // FOOTBALLITO_1454Q14H63_CALENDAR_ONLY_SWITCH
    // Tras colocar los indices de escudos, asignar la lista estrecha
    // solo en Calendario. Las otras paginas recuperan la lista real.
    if (list == state.tableList) {
        const bool calendarFixture = state.currentPage == GuiPage::Calendar &&
                                     model.title == "FixtureListView";
                // FOOTBALLITO_TRANSFERS_NARROW_IMAGE_304ZR7
        // Usar lista estrecha en Fichajes solo si conserva altura.
        const bool transferMarketCandidate =
            state.currentPage == GuiPage::Transfers &&
            model.title == "TransferMarketView";

        int narrowWidth = 0;
        int narrowHeight = 0;
        int realWidth = 0;
        int realHeight = 0;

        const bool transferMarketNarrow =
            transferMarketCandidate &&
            state.calendarNarrowImageList &&
            state.teamLogoImageList &&
            ImageList_GetIconSize(
                state.calendarNarrowImageList,
                &narrowWidth, &narrowHeight) &&
            ImageList_GetIconSize(
                state.teamLogoImageList,
                &realWidth, &realHeight) &&
            narrowWidth < realWidth &&
            narrowHeight == realHeight;

        HIMAGELIST desired = (calendarFixture || transferMarketNarrow) && state.calendarNarrowImageList
            ? state.calendarNarrowImageList : state.teamLogoImageList;
        if (desired && ListView_GetImageList(list, LVSIL_SMALL) != desired) {
            ListView_SetImageList(list, desired, LVSIL_SMALL);
        }
    }
}

void syncTransferPlayerControls(AppState& state) {
    const auto& model = state.currentModel;
    const int index = model.selectedTransferIndex;
    if (state.transferPinButton) {
        const bool pinned = !state.comparisonPlayer.empty();
        setWindowTextUtf8(state.transferPinButton, pinned ? "Quitar" : "Fijar para comparar");
        EnableWindow(state.transferPinButton, (pinned || index >= 0) && !state.actionInProgress);
        EnableWindow(state.transferCompareButton, pinned && index >= 0 && !state.currentPlayerPinned() &&
                     !state.actionInProgress);
        setWindowTextUtf8(state.transferPinLabel, pinned ? "Fijo: " + state.comparisonPlayer.player : "");
    }
    if (state.shortlistButton) {
        const bool listed = model.selectedTransferOnShortlist();
        setWindowTextUtf8(state.shortlistButton, listed ? "En lista" : "Shortlist");
        EnableWindow(state.shortlistButton, index >= 0 && !listed && !state.actionInProgress);
    }
    if (!model.transferResults || index < 0 || !state.transferPrevPlayer) return;
    const int total = static_cast<int>(model.transferResults->size());
    EnableWindow(state.transferPrevPlayer, index > 0);
    EnableWindow(state.transferNextPlayer, index + 1 < total);
    // Dejar espacio para Ficha incluso al mostrar miles de resultados.
    updateDynamicStaticText(state, state.detailLabel,
                            "Jugador " + std::to_string(index + 1) + "/" + std::to_string(total));
}

void syncTransferPager(AppState& state) {
    syncTransferPlayerControls(state);
    const int count = state.currentModel.transferPageCount();
    if (!state.transferPageCombo || count == 0) return;
    const int page = state.activeTransferPage();
    if (SendMessageW(state.transferPageCombo, CB_GETCOUNT, 0, 0) != count) {
        SendMessageW(state.transferPageCombo, CB_RESETCONTENT, 0, 0);
        for (int i = 1; i <= count; ++i) {
            addComboItem(state.transferPageCombo, std::to_string(i) + " / " + std::to_string(count));
        }
    }
    SendMessageW(state.transferPageCombo, CB_SETCURSEL, page, 0);
    EnableWindow(state.transferPrevPage, page > 0);
    EnableWindow(state.transferPageCombo, count > 1);
    EnableWindow(state.transferNextPage, page + 1 < count);
}

void updateDashboardActionRowHeight(AppState& state) {
    if (!state.transferList ||
        state.currentPage != GuiPage::Dashboard ||
        state.currentModel.footer.title != "ActionCuePanel") {
        return;
    }

    HWND list = state.transferList;
    HWND header = ListView_GetHeader(list);
    if (!header || Header_GetItemCount(header) < 4) return;

    const int textWidth = std::max(
        scaleByDpi(state, 65),
        ListView_GetColumnWidth(list, 3) - scaleByDpi(state, 18));

    HDC hdc = GetDC(list);
    if (!hdc) return;

    HFONT font = state.font
        ? state.font
        : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

    HGDIOBJ oldFont = SelectObject(hdc, font);
    int requiredHeight = scaleByDpi(state, 48);

    for (const auto& row : state.currentModel.footer.rows) {
        if (row.size() < 4) continue;

        const std::wstring reason = utf8ToWide(row[3]);
        RECT measure{0, 0, textWidth, 0};

        DrawTextW(
            hdc,
            reason.c_str(),
            -1,
            &measure,
            DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT
        );

        requiredHeight = std::max(
            requiredHeight,
            static_cast<int>(measure.bottom - measure.top) + scaleByDpi(state, 14));
    }

    SelectObject(hdc, oldFont);
    ReleaseDC(list, hdc);

    const int height = std::min(
        scaleByDpi(state, 220),
        std::max(scaleByDpi(state, 52), requiredHeight));

    int oldWidth = 0;
    int oldHeight = 0;

    if (state.dashboardActionRowImageList) {
        ImageList_GetIconSize(
            state.dashboardActionRowImageList,
            &oldWidth,
            &oldHeight);
    }

    if (state.dashboardActionRowImageList && oldHeight == height) {
        if (ListView_GetImageList(list, LVSIL_SMALL) !=
            state.dashboardActionRowImageList) {
            ListView_SetImageList(
                list,
                state.dashboardActionRowImageList,
                LVSIL_SMALL);
        }
        return;
    }

    HIMAGELIST replacement = ImageList_Create(
        1, height, ILC_COLOR32 | ILC_MASK, 1, 1);

    if (!replacement) return;

    HIMAGELIST previous = state.dashboardActionRowImageList;
    state.dashboardActionRowImageList = replacement;

    ListView_SetImageList(list, replacement, LVSIL_SMALL);

    if (previous) {
        ImageList_Destroy(previous);
    }
}
void autosizeVisibleLists(AppState& state) {
    if (state.tableList && IsWindowVisible(state.tableList)) {
        autosizeListViewColumns(state, state.tableList, state.currentModel.primary.columns);
    }
    if (state.squadList && IsWindowVisible(state.squadList)) {
        autosizeListViewColumns(state, state.squadList, state.currentModel.secondary.columns);
    }
    if (state.transferList && IsWindowVisible(state.transferList)) {
        autosizeListViewColumns(state, state.transferList, state.currentModel.footer.columns);
        updateDashboardActionRowHeight(state);
    }
}

void refreshFilterComboOptions(AppState& state) {
    if (!state.filterCombo) return;
    std::vector<std::string> options = filterOptionsForPage(state.currentPage);
    if (state.currentPage == GuiPage::Transfers && state.currentFilter == kCombinedTransferFilter) {
        options.emplace_back(kCombinedTransferFilter);
    }
    if (std::find(options.begin(), options.end(), state.currentFilter) == options.end()) {
        state.currentFilter = options.empty() ? std::string() : options.front();
    }
    state.suppressFilterEvents = true;
    SendMessageW(state.filterCombo, CB_RESETCONTENT, 0, 0);
    int selected = 0;
    for (size_t i = 0; i < options.size(); ++i) {
        addComboItem(state.filterCombo, options[i]);
        if (options[i] == state.currentFilter) selected = static_cast<int>(i);
    }
    if (!options.empty()) SendMessageW(state.filterCombo, CB_SETCURSEL, selected, 0);
    state.suppressFilterEvents = false;
}

void refreshTacticsEditorControls(AppState& state) {
    std::vector<std::string> formations;
    for (const auto& scheme : match_formation::schemes) formations.emplace_back(scheme.name);

    const std::vector<std::string> mentalities = {
        "Defensiva",
        "Equilibrada",
        "Ofensiva",
        "Presion intensa",
        "Contraataque"
    };

    const std::vector<std::string> levels = {
        "1 Muy baja",
        "2 Baja",
        "3 Media",
        "4 Alta",
        "5 Muy alta"
    };

    const std::vector<std::string> markings = {
        "Zonal",
        "Al hombre"
    };

    const std::vector<std::string> instructions = {
        "Equilibrado",
        "Laterales altos",
        "Bloque bajo",
        "Balon parado",
        "Presion final",
        "Por bandas",
        "Juego directo",
        "Contra-presion",
        "Pausar juego"
    };

    auto fillCombo =
        [&](HWND combo,
            const std::vector<std::string>& options,
            int selected) {

            if (!combo) return;

            SendMessageW(combo, CB_RESETCONTENT, 0, 0);

            for (const auto& option : options) {
                addComboItem(combo, option);
            }

            if (!options.empty()) {
                selected =
                    std::max(
                        0,
                        std::min(
                            selected,
                            static_cast<int>(options.size()) - 1));

                SendMessageW(
                    combo,
                    CB_SETCURSEL,
                    selected,
                    0);
            }
        };

    Team* team = state.career.myTeam;

    int formationIndex = 0;
    int mentalityIndex = 1;
    int pressingIndex = 2;
    int tempoIndex = 2;
    int widthIndex = 2;
    int lineIndex = 2;
    int markingIndex = 0;
    int instructionIndex = 0;

    if (team) {
        const auto formationIt =
            std::find(
                formations.begin(),
                formations.end(),
                tacticsFormation(state));

        if (formationIt != formations.end()) {
            formationIndex =
                static_cast<int>(
                    formationIt - formations.begin());
        }

        if (team->tactics == "Defensive") mentalityIndex = 0;
        else if (team->tactics == "Offensive") mentalityIndex = 2;
        else if (team->tactics == "Pressing") mentalityIndex = 3;
        else if (team->tactics == "Counter") mentalityIndex = 4;

        pressingIndex = std::max(0, std::min(4, team->pressingIntensity - 1));
        tempoIndex = std::max(0, std::min(4, team->tempo - 1));
        widthIndex = std::max(0, std::min(4, team->width - 1));
        lineIndex = std::max(0, std::min(4, team->defensiveLine - 1));

        markingIndex = team->markingStyle == "Hombre" ? 1 : 0;

        const auto instructionIt =
            std::find(
                instructions.begin(),
                instructions.end(),
                team->matchInstruction);

        if (instructionIt != instructions.end()) {
            instructionIndex =
                static_cast<int>(
                    instructionIt - instructions.begin());
        }
    }

    state.suppressTacticEditorEvents = true;

    fillCombo(state.tacticFormationCombo, formations, formationIndex);
    fillCombo(state.tacticMentalityCombo, mentalities, mentalityIndex);
    fillCombo(state.tacticPressingCombo, levels, pressingIndex);
    fillCombo(state.tacticTempoCombo, levels, tempoIndex);
    fillCombo(state.tacticWidthCombo, levels, widthIndex);
    fillCombo(state.tacticLineCombo, levels, lineIndex);
    fillCombo(state.tacticMarkingCombo, markings, markingIndex);
    fillCombo(state.tacticInstructionCombo, instructions, instructionIndex);

    state.suppressTacticEditorEvents = false;
}

bool isKnownDivision(const AppState& state, const std::string& divisionId) {
    const Career& catalog = state.currentPage == GuiPage::NewCareer
        ? state.newCareerCatalog : state.career;
    for (const auto& division : catalog.divisions) {
        if (division.id == divisionId) return true;
    }
    return false;
}

std::string resolveKnownDivisionId(const AppState& state, const std::string& rawValue) {
    const std::string normalized = toLower(trim(rawValue));
    if (normalized.empty()) return std::string();
    const Career& catalog = state.currentPage == GuiPage::NewCareer
        ? state.newCareerCatalog : state.career;
    for (const auto& division : catalog.divisions) {
        if (division.id == normalized || toLower(trim(division.display)) == normalized) {
            return division.id;
        }
    }
    return std::string();
}

std::string inferHeaderDivisionId(const AppState& state) {
    std::vector<std::string> candidates;
    if (!state.gameSetup.division.empty()) candidates.push_back(state.gameSetup.division);
    if (!state.career.activeDivision.empty()) candidates.push_back(state.career.activeDivision);
    if (state.career.myTeam) {
        candidates.push_back(state.career.myTeam->division);
        candidates.push_back(state.career.myTeam->name);
    }
    if (!state.gameSetup.club.empty()) candidates.push_back(state.gameSetup.club);

    for (const auto& candidate : candidates) {
        const std::string resolved = resolveKnownDivisionId(state, candidate);
        if (!resolved.empty()) return resolved;

        for (const auto& team : state.career.allTeams) {
            if (toLower(trim(team.name)) != toLower(trim(candidate))) continue;
            const std::string teamDivision = resolveKnownDivisionId(state, team.division);
            if (!teamDivision.empty()) return teamDivision;
        }
    }
    return std::string();
}

bool clubBelongsToDivision(const AppState& state, const std::string& divisionId, const std::string& clubName) {
    if (divisionId.empty() || clubName.empty()) return false;
    const Career& catalog = state.currentPage == GuiPage::NewCareer
        ? state.newCareerCatalog : state.career;
    return std::any_of(catalog.allTeams.begin(), catalog.allTeams.end(), [&](const Team& team) {
        return team.division == divisionId && team.name == clubName;
    });
}

bool hasAvailableTeams(const AppState& state, const std::string& divisionId) {
    if (divisionId.empty()) return false;
    const Career& catalog = state.currentPage == GuiPage::NewCareer
        ? state.newCareerCatalog : state.career;
    return std::any_of(catalog.allTeams.begin(), catalog.allTeams.end(), [&](const Team& team) {
        return team.division == divisionId;
    });
}

bool hasPersistedCareer(const AppState& state) {
    const std::string savePath = state.career.saveFile.empty() ? std::string("saves/career_save.txt") : state.career.saveFile;
    return pathExists(savePath) || (savePath == "saves/career_save.txt" && pathExists("career_save.txt"));
}

bool isDashboardActionCueList(const AppState& state, int controlId) {
    return state.currentPage == GuiPage::Dashboard &&
           controlId == IDC_TRANSFER_LIST &&
           state.currentModel.footer.title == "ActionCuePanel";
}

GuiPage dashboardActionDestinationPage(const std::string& destination) {
    const std::string normalized = toLower(trim(destination));
    if (normalized == "plantilla") return GuiPage::Squad;
    if (normalized == "fichajes" || normalized == "mercado") return GuiPage::Transfers;
    if (normalized == "finanzas") return GuiPage::Finances;
    if (normalized == "directiva") return GuiPage::Board;
    if (normalized == "tacticas" || normalized == "tactica") return GuiPage::Tactics;
    if (normalized == "liga") return GuiPage::League;
    if (normalized == "calendario") return GuiPage::Calendar;
    if (normalized == "noticias" || normalized == "inbox") return GuiPage::News;
    return GuiPage::Dashboard;
}

bool isApplyDecisionCommand(const std::string& action) {
    return toLower(trim(action)) == "aplicar decision";
}

void syncSaveBrowserSelection(AppState& state) {
    if (state.currentPage != GuiPage::Saves || !state.newsList) return;
    int selectedIndex = -1;
    for (size_t i = 0; i < state.saveSlotPaths.size(); ++i) {
        if (state.saveSlotPaths[i] == state.selectedSavePath) {
            selectedIndex = static_cast<int>(i);
            break;
        }
    }
    SendMessageW(state.newsList, LB_SETCURSEL, selectedIndex, 0);
}

constexpr wchar_t kPlayerContextMenuClass[] = L"ChileanFootballitoPlayerContextMenu";

int playerContextMenuHeaderHeight(const AppState& state) {
    return scaleByDpi(state, 38);
}

int playerContextMenuOuterPadding(const AppState& state) {
    return scaleByDpi(state, 8);
}

int playerContextMenuItemHeight(const AppState& state) {
    return scaleByDpi(state, 38);
}

int playerContextMenuSeparatorHeight(const AppState& state) {
    return scaleByDpi(state, 12);
}

RECT playerContextMenuItemRect(const AppState& state, int index, int width) {
    int top = playerContextMenuHeaderHeight(state) + playerContextMenuOuterPadding(state);
    for (int i = 0; i < index; ++i) {
        top += state.playerContextMenu.entries[static_cast<size_t>(i)].separator
            ? playerContextMenuSeparatorHeight(state)
            : playerContextMenuItemHeight(state);
    }

    const int height = state.playerContextMenu.entries[static_cast<size_t>(index)].separator
        ? playerContextMenuSeparatorHeight(state)
        : playerContextMenuItemHeight(state);

    return RECT{
        playerContextMenuOuterPadding(state),
        top,
        width - playerContextMenuOuterPadding(state),
        top + height
    };
}

int playerContextMenuHeight(const AppState& state) {
    int height = playerContextMenuHeaderHeight(state) + playerContextMenuOuterPadding(state) * 2;
    for (const auto& entry : state.playerContextMenu.entries) {
        height += entry.separator
            ? playerContextMenuSeparatorHeight(state)
            : playerContextMenuItemHeight(state);
    }
    return height;
}

int playerContextMenuHitTest(const AppState& state, POINT point) {
    if (!state.playerContextMenu.window) return -1;

    RECT client{};
    GetClientRect(state.playerContextMenu.window, &client);
    const int width = client.right - client.left;

    for (int i = 0; i < static_cast<int>(state.playerContextMenu.entries.size()); ++i) {
        const auto& entry = state.playerContextMenu.entries[static_cast<size_t>(i)];
        if (entry.separator || !entry.enabled) continue;
        RECT item = playerContextMenuItemRect(state, i, width);
        if (PtInRect(&item, point)) return i;
    }
    return -1;
}

void executePlayerContextCommand(AppState& state, int commandId) {
    switch (commandId) {
        case IDC_PLAYER_SHEET:
            openPlayerSheet(state);
            break;
        case IDC_INDIVIDUAL_TRAINING:
            runIndividualTrainingAction(state);
            break;
        case IDC_SHORTLIST_BUTTON:
            runShortlistAction(state);
            break;
        case IDC_BUY_BUTTON:
            runBuyAction(state);
            break;
        case IDC_PRECONTRACT_BUTTON:
            runPreContractAction(state);
            break;
        case IDC_LOAN_BUTTON:
            runLoanAction(state);
            break;
        case IDC_RENEW_BUTTON:
            runRenewAction(state);
            break;
        case IDC_SELL_BUTTON:
            runSellAction(state);
            break;
        case IDC_PLAN_BUTTON:
            runPlanAction(state);
            break;
        case IDC_INSTRUCTION_BUTTON:
            runInstructionAction(state);
            break;
        default:
            break;
    }
}

LRESULT CALLBACK playerContextMenuProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    AppState* state = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        state = reinterpret_cast<AppState*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }

    switch (message) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            if (state) {
                PAINTSTRUCT paint{};
                HDC hdc = BeginPaint(hwnd, &paint);

                RECT client{};
                GetClientRect(hwnd, &client);
                const auto s = [&](int value) { return scaleByDpi(*state, value); };

                drawRoundedPanel(hdc,
                                 client,
                                 RGB(7, 20, 28),
                                 RGB(54, 96, 119),
                                 s(18));

                RECT accent{
                    client.left + s(14),
                    client.top + s(10),
                    client.left + s(72),
                    client.top + s(14)
                };
                HBRUSH accentBrush = CreateSolidBrush(kThemeAccent);
                FillRect(hdc, &accent, accentBrush);
                DeleteObject(accentBrush);

                RECT heading{
                    client.left + s(14),
                    client.top + s(14),
                    client.right - s(14),
                    client.top + playerContextMenuHeaderHeight(*state)
                };
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, RGB(193, 207, 216));
                HGDIOBJ oldFont = SelectObject(hdc,
                    state->sectionFont ? state->sectionFont :
                    (state->font ? state->font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT))));
                DrawTextW(hdc,
                          L"ACCIONES DEL JUGADOR",
                          -1,
                          &heading,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE);

                SelectObject(hdc,
                    state->font ? state->font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT)));

                const int width = client.right - client.left;
                for (int i = 0; i < static_cast<int>(state->playerContextMenu.entries.size()); ++i) {
                    const auto& entry = state->playerContextMenu.entries[static_cast<size_t>(i)];
                    RECT item = playerContextMenuItemRect(*state, i, width);

                    if (entry.separator) {
                        const int y = (item.top + item.bottom) / 2;
                        HPEN pen = CreatePen(PS_SOLID, 1, RGB(40, 63, 77));
                        HGDIOBJ oldPen = SelectObject(hdc, pen);
                        MoveToEx(hdc, item.left + s(8), y, nullptr);
                        LineTo(hdc, item.right - s(8), y);
                        SelectObject(hdc, oldPen);
                        DeleteObject(pen);
                        continue;
                    }

                    const bool hovered = i == state->playerContextMenu.hoveredIndex;
                    if (hovered) {
                        drawRoundedPanel(hdc,
                                         item,
                                         RGB(22, 58, 75),
                                         RGB(68, 124, 153),
                                         s(10));
                    }

                    RECT marker{
                        item.left + s(9),
                        item.top + s(13),
                        item.left + s(14),
                        item.bottom - s(13)
                    };
                    HBRUSH markerBrush = CreateSolidBrush(
                        entry.commandId == IDC_SELL_BUTTON ? RGB(198, 96, 102) :
                        (hovered ? kThemeAccent : RGB(71, 126, 161)));
                    FillRect(hdc, &marker, markerBrush);
                    DeleteObject(markerBrush);

                    RECT textRect = item;
                    textRect.left += s(26);
                    textRect.right -= s(10);
                    SetTextColor(hdc,
                                 entry.enabled
                                     ? (hovered ? RGB(255, 247, 219) : kThemeText)
                                     : RGB(102, 117, 126));
                    DrawTextW(hdc,
                              entry.text.c_str(),
                              -1,
                              &textRect,
                              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                }

                SelectObject(hdc, oldFont);
                EndPaint(hwnd, &paint);
                return 0;
            }
            break;

        case WM_MOUSEMOVE:
            if (state) {
                POINT point{
                    static_cast<LONG>(static_cast<short>(LOWORD(lParam))),
                    static_cast<LONG>(static_cast<short>(HIWORD(lParam)))
                };
                const int hovered = playerContextMenuHitTest(*state, point);
                if (hovered != state->playerContextMenu.hoveredIndex) {
                    state->playerContextMenu.hoveredIndex = hovered;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                SetCursor(LoadCursorW(nullptr, hovered >= 0 ? MAKEINTRESOURCEW(32649) : MAKEINTRESOURCEW(32512)));
                return 0;
            }
            break;

        case WM_LBUTTONUP:
            if (state) {
                POINT point{
                    static_cast<LONG>(static_cast<short>(LOWORD(lParam))),
                    static_cast<LONG>(static_cast<short>(HIWORD(lParam)))
                };
                const int index = playerContextMenuHitTest(*state, point);
                int commandId = 0;
                if (index >= 0) {
                    commandId = state->playerContextMenu.entries[static_cast<size_t>(index)].commandId;
                }

                if (GetCapture() == hwnd) ReleaseCapture();
                DestroyWindow(hwnd);

                if (commandId != 0) {
                    executePlayerContextCommand(*state, commandId);
                }
                return 0;
            }
            break;

        case WM_RBUTTONUP:
            if (GetCapture() == hwnd) ReleaseCapture();
            DestroyWindow(hwnd);
            return 0;

        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                if (GetCapture() == hwnd) ReleaseCapture();
                DestroyWindow(hwnd);
                return 0;
            }
            break;

        case WM_KILLFOCUS:
            if (state && state->playerContextMenu.window == hwnd) {
                if (GetCapture() == hwnd) ReleaseCapture();
                DestroyWindow(hwnd);
                return 0;
            }
            break;

        case WM_NCDESTROY:
            if (state && state->playerContextMenu.window == hwnd) {
                state->playerContextMenu.window = nullptr;
                state->playerContextMenu.hoveredIndex = -1;
            }
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            break;
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

bool ensurePlayerContextMenuClass(AppState& state) {
    static bool registered = false;
    if (registered) return true;

    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.style = CS_HREDRAW | CS_VREDRAW;
    cls.lpfnWndProc = playerContextMenuProc;
    cls.hInstance = state.instance;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.hbrBackground = nullptr;
    cls.lpszClassName = kPlayerContextMenuClass;

    if (!RegisterClassExW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    registered = true;
    return true;
}

void showPlayerContextMenuPopup(AppState& state, POINT cursor) {
    if (state.playerContextMenu.window) {
        DestroyWindow(state.playerContextMenu.window);
        state.playerContextMenu.window = nullptr;
    }
    if (!ensurePlayerContextMenuClass(state) || state.playerContextMenu.entries.empty()) return;

    const int width = scaleByDpi(state, 278);
    const int height = playerContextMenuHeight(state);

    HMONITOR monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO monitorInfo{};
    monitorInfo.cbSize = sizeof(monitorInfo);
    GetMonitorInfoW(monitor, &monitorInfo);

    int x = cursor.x + scaleByDpi(state, 8);
    int y = cursor.y + scaleByDpi(state, 6);
    x = std::max(static_cast<int>(monitorInfo.rcWork.left) + scaleByDpi(state, 6),
                 std::min(x, static_cast<int>(monitorInfo.rcWork.right) - width - scaleByDpi(state, 6)));
    y = std::max(static_cast<int>(monitorInfo.rcWork.top) + scaleByDpi(state, 6),
                 std::min(y, static_cast<int>(monitorInfo.rcWork.bottom) - height - scaleByDpi(state, 6)));

    HWND popup = CreateWindowExW(
        WS_EX_TOOLWINDOW,
        kPlayerContextMenuClass,
        L"",
        WS_POPUP,
        x,
        y,
        width,
        height,
        state.window,
        nullptr,
        state.instance,
        &state);

    if (!popup) return;

    state.playerContextMenu.window = popup;
    state.playerContextMenu.hoveredIndex = -1;

    HRGN region = CreateRoundRectRgn(0,
                                     0,
                                     width + 1,
                                     height + 1,
                                     scaleByDpi(state, 18),
                                     scaleByDpi(state, 18));
    if (region && SetWindowRgn(popup, region, FALSE) == 0) {
        DeleteObject(region);
    }

    SetWindowPos(popup,
                 HWND_TOP,
                 x,
                 y,
                 width,
                 height,
                 SWP_SHOWWINDOW);
    SetForegroundWindow(popup);
    SetFocus(popup);
    SetCapture(popup);
}
}  // namespace

bool isFrontMenuPage(GuiPage page) {
    return page == GuiPage::MainMenu || page == GuiPage::Settings || page == GuiPage::Credits || page == GuiPage::Saves;
}

bool isHeavyPage(GuiPage page) {
    return page == GuiPage::Transfers || page == GuiPage::Finances || page == GuiPage::News;
}

namespace {

void syncSetupButtonsAndHints(AppState& state) {
    const Career& career = state.career;
    const bool unemployedCareer =
        !career.myTeam &&
        career.activeHumanManagerIndex >= 0 &&
        career.activeHumanManagerIndex <
            static_cast<int>(career.humanManagers.size()) &&
        career.humanManagers[
            static_cast<size_t>(career.activeHumanManagerIndex)
        ].teamName.empty() &&
        career.getActiveTeamCount() > 0 &&
        !career.schedule.empty();

    const bool hasCareer = career.myTeam != nullptr || unemployedCareer;
    const bool newCareerPage = state.currentPage == GuiPage::NewCareer;
    const bool setupBlockedByCareer = hasCareer && !newCareerPage;
    const bool hasSavedCareer = hasPersistedCareer(state);
    const bool busy = state.actionInProgress;
    EnableWindow(state.divisionCombo, !busy && !setupBlockedByCareer);
    EnableWindow(state.teamCombo, !busy && !setupBlockedByCareer && hasAvailableTeams(state, state.gameSetup.division));
    EnableWindow(state.managerEdit, !busy);
    EnableWindow(state.newCareerButton, !busy && !setupBlockedByCareer && state.gameSetup.ready);
    EnableWindow(state.emptyNewButton, !busy && state.gameSetup.ready);
    EnableWindow(state.loadButton, !busy);
    EnableWindow(state.saveButton, !busy && hasCareer);
    setWindowTextUtf8(
        state.simulateButton,
        busy
            ? "Procesando..."
            : (hasCareer ? footballito_calendar::advanceButtonLabel(state.career) : "Avanzar día")
    );

    // Una carrera desempleada valida tambien puede avanzar dias.
    EnableWindow(state.simulateButton, !busy && hasCareer);
    EnableWindow(state.validateButton, !busy);
    EnableWindow(state.displayModeButton, !busy);
    EnableWindow(state.frontMenuButton, !busy);
    EnableWindow(state.menuContinueButton, !busy && (hasCareer || hasSavedCareer));
    EnableWindow(state.menuLoadButton, state.currentPage == GuiPage::MainMenu
                                           ? !busy
                                           : (!busy && (state.currentPage == GuiPage::Saves ? !state.selectedSavePath.empty() : hasSavedCareer)));
    EnableWindow(state.menuDeleteSaveButton, state.currentPage == GuiPage::MainMenu
                                                ? !busy
                                                : (!busy && (state.currentPage == GuiPage::Saves ? (!state.selectedSavePath.empty() && !hasCareer) : hasSavedCareer)));
    EnableWindow(state.menuApplySettingsButton, !busy && state.settingsDirty);
    EnableWindow(state.menuResetSettingsButton, !busy && state.settingsDirty);

    if (state.divisionLabel) {
        std::string badge = "Division";
        const std::string resolved = resolveKnownDivisionId(state, state.gameSetup.division.empty() ? state.career.activeDivision : state.gameSetup.division);
        if (hasCareer && !newCareerPage && !resolved.empty()) {
            badge += " [" + divisionDisplay(resolved) + "]";
        }
        setWindowTextUtf8(state.divisionLabel, badge);
    }

    if (state.managerHelpLabel) {
        std::string helper;
        if (hasCareer && !newCareerPage) {
            const std::string resolved = resolveKnownDivisionId(state, state.career.activeDivision);
            helper = "Carrera activa.";
            if (!resolved.empty()) helper += " Division resuelta: " + divisionDisplay(resolved) + ".";
            helper += " Guardar y simular ya estan disponibles.";
        } else {
            helper = state.gameSetup.managerError;
            if (helper.empty()) {
                helper = state.gameSetup.manager.empty()
                    ? "Completa el nombre del manager."
                    : (state.gameSetup.ready ? "Manager valido. Puedes iniciar la partida."
                                             : "Manager listo. Completa los pasos pendientes.");
            }
        }
        updateDynamicStaticText(state, state.managerHelpLabel, helper);
    }
    if (state.newCareerButton) InvalidateRect(state.newCareerButton, nullptr, TRUE);
    if (state.emptyNewButton) InvalidateRect(state.emptyNewButton, nullptr, TRUE);
}

}  // namespace

std::string selectedDivisionId(const AppState& state) {
    if (!state.gameSetup.division.empty()) return state.gameSetup.division;
    int index = comboIndex(state.divisionCombo);
    const auto& divisions = state.currentPage == GuiPage::NewCareer
        ? state.newCareerCatalog.divisions : state.career.divisions;
    if (index < 0 || index >= static_cast<int>(divisions.size())) return std::string();
    return divisions[static_cast<size_t>(index)].id;
}

void fillDivisionCombo(AppState& state, const std::string& selectedId) {
    state.suppressComboEvents = true;
    SendMessageW(state.divisionCombo, CB_RESETCONTENT, 0, 0);
    int selectedIndex = -1;
    const auto& divisions = state.currentPage == GuiPage::NewCareer
        ? state.newCareerCatalog.divisions : state.career.divisions;
    for (size_t i = 0; i < divisions.size(); ++i) {
        addComboItem(state.divisionCombo, divisions[i].display);
        if (!selectedId.empty() && divisions[i].id == selectedId) selectedIndex = static_cast<int>(i);
    }
    SendMessageW(state.divisionCombo, CB_SETCURSEL, selectedIndex, 0);
    state.suppressComboEvents = false;
}

void fillTeamCombo(AppState& state, const std::string& divisionId, const std::string& selectedTeam) {
    state.suppressComboEvents = true;
    SendMessageW(state.teamCombo, CB_RESETCONTENT, 0, 0);
    Career& catalog = state.currentPage == GuiPage::NewCareer
        ? state.newCareerCatalog : state.career;
    std::vector<Team*> teams = catalog.getDivisionTeams(divisionId);
    int selectedIndex = -1;
    for (size_t i = 0; i < teams.size(); ++i) {
        addComboItem(state.teamCombo, teams[i]->name);
        if (!selectedTeam.empty() && teams[i]->name == selectedTeam) selectedIndex = static_cast<int>(i);
    }
    SendMessageW(state.teamCombo, CB_SETCURSEL, selectedIndex, 0);
    state.suppressComboEvents = false;
    EnableWindow(state.teamCombo,
                 (!state.career.myTeam || state.currentPage == GuiPage::NewCareer) &&
                 !divisionId.empty() &&
                 !teams.empty());
}

void syncManagerNameFromUi(AppState& state) {
    std::string name = getWindowTextUtf8(state.managerEdit);
    state.gameSetup.manager = trim(name);
    if (state.career.myTeam && state.currentPage != GuiPage::NewCareer) {
        state.career.managerName = state.gameSetup.manager.empty() ? "Manager" : state.gameSetup.manager;
    }
}

void syncCombosFromCareer(AppState& state) {
    const std::string resolvedDivision = inferHeaderDivisionId(state);

    if (!resolvedDivision.empty() && state.career.activeDivision != resolvedDivision) {
        state.career.setActiveDivision(resolvedDivision);
    }
    if (state.career.myTeam) {
        state.gameSetup.division = !resolvedDivision.empty() ? resolvedDivision : state.career.myTeam->division;
        state.gameSetup.club = state.career.myTeam->name;
        state.gameSetup.manager = trim(state.career.managerName);
    } else if (!resolvedDivision.empty()) {
        state.gameSetup.division = resolvedDivision;
    }
    fillDivisionCombo(state, state.gameSetup.division);
    fillTeamCombo(state, state.gameSetup.division, state.gameSetup.club);
    if (state.managerEdit && trim(getWindowTextUtf8(state.managerEdit)) != state.gameSetup.manager) {
        setWindowTextUtf8(state.managerEdit, state.gameSetup.manager);
    }
    check_game_ready(state);
}

namespace {

void updateNewCareerPreview(AppState& state) {
    state.currentModel = buildModel(state);
    updateDynamicStaticText(state, state.infoLabel, state.currentModel.infoLine);
    setWindowTextUtf8(state.summaryEdit, state.currentModel.summary.content);
}

void refreshSetupSelection(AppState& state) {
    if (state.currentPage == GuiPage::NewCareer) {
        updateNewCareerPreview(state);
    } else {
        refreshCurrentPage(state);
    }
}

}  // namespace

void set_division(AppState& state, const std::string& divisionId) {
    state.gameSetup.division = isKnownDivision(state, divisionId) ? divisionId : std::string();
    if (!clubBelongsToDivision(state, state.gameSetup.division, state.gameSetup.club)) {
        state.gameSetup.club.clear();
    }
    fillDivisionCombo(state, state.gameSetup.division);
    fillTeamCombo(state, state.gameSetup.division, state.gameSetup.club);
    check_game_ready(state);
    setStatus(state, state.gameSetup.inlineMessage);
    refreshSetupSelection(state);
}

void set_club(AppState& state, const std::string& clubName) {
    state.gameSetup.club = clubBelongsToDivision(state, state.gameSetup.division, clubName) ? clubName : std::string();
    fillTeamCombo(state, state.gameSetup.division, state.gameSetup.club);
    check_game_ready(state);
    setStatus(state, state.gameSetup.inlineMessage);
    refreshSetupSelection(state);
}

void set_manager(AppState& state, const std::string& managerName) {
    const std::string trimmed = trim(managerName);
    if (state.currentPage == GuiPage::NewCareer && state.gameSetup.manager == trimmed) return;
    state.gameSetup.manager = trimmed;
    check_game_ready(state);
    setStatus(state, state.gameSetup.ready ? "Checklist completa. Nueva partida habilitada." : state.gameSetup.inlineMessage);
    refreshSetupSelection(state);
}

bool check_game_ready(AppState& state) {
    state.gameSetup.manager = trim(state.gameSetup.manager);
    state.gameSetup.ready = false;
    state.gameSetup.managerError.clear();
    state.gameSetup.inlineMessage.clear();

    if (state.gameSetup.division.empty()) {
        state.gameSetup.currentStep = 1;
        state.gameSetup.inlineMessage = "Paso 1 pendiente: elige una division para cargar clubes.";
    } else if (!hasAvailableTeams(state, state.gameSetup.division)) {
        state.gameSetup.currentStep = 2;
        state.gameSetup.inlineMessage = "Paso 2 bloqueado: esta division no tiene clubes disponibles.";
    } else if (state.gameSetup.club.empty()) {
        state.gameSetup.currentStep = 2;
        state.gameSetup.inlineMessage = "Paso 2 pendiente: selecciona el club que quieres dirigir.";
    } else if (state.gameSetup.manager.empty()) {
        state.gameSetup.currentStep = 3;
        state.gameSetup.managerError = "Ingresa nombre del manager.";
        state.gameSetup.inlineMessage = "Paso 3 pendiente: escribe el nombre del manager para iniciar.";
    } else {
        state.gameSetup.currentStep = 3;
        state.gameSetup.ready = true;
        state.gameSetup.inlineMessage = "Checklist completa. La partida esta lista para empezar.";
    }

    syncSetupButtonsAndHints(state);
    return state.gameSetup.ready;
}

void setStatus(AppState& state, const std::string& text) {
    updateDynamicStaticText(state, state.statusLabel, text);
}

void refreshCurrentPage(AppState& state) {
    // Los paneles del club se reconstruyen al cerrar la vista del partido.
    if (state.pageRefreshInProgress || state.simulationProgressActive) return;
    cancelTacticsSelection(state);
    state.pageRefreshInProgress = true;
    ScopedRefreshRedrawLock redrawLock(state);
    const DWORD refreshStart = GetTickCount();

    if (state.currentPage == GuiPage::NewCareer) {
        check_game_ready(state);
        syncMenuMusicForPage(state);
        state.insightHotspots.clear();
        updateNewCareerPreview(state);
        updateDynamicStaticText(state, state.pageTitleLabel, state.currentModel.title);
        updateDynamicStaticText(state, state.breadcrumbLabel, state.currentModel.breadcrumb);
        layoutWindow(state);
        return;
    }

    if (state.career.myTeam || (state.gameSetup.division.empty() && !state.gameSetup.club.empty())) {
        syncCombosFromCareer(state);
    }
    check_game_ready(state);
    refreshFilterComboOptions(state);
    if (state.currentPage == GuiPage::Tactics && state.tacticLineupDraftDirty) ensureTacticsLineupDraft(state);
    refreshTacticsEditorControls(state);
    refreshTacticsLineupSlotControl(state);
    const std::string cacheKey = pageCacheKey(state, state.currentPage);
    const std::string cacheSignature = pageCacheSignature(state, state.currentPage);
    if (canUseCachedModel(state) &&
        state.modelCacheSignatures.count(cacheKey) &&
        state.modelCacheSignatures[cacheKey] == cacheSignature &&
        state.modelCache.count(cacheKey)) {
        state.currentModel = state.modelCache[cacheKey];
        if (state.currentPage == GuiPage::Transfers) updateTransferPage(state, state.currentModel);
    } else {
        state.currentModel = buildModel(state);
        if (canUseCachedModel(state)) {
            state.modelCache[cacheKey] = state.currentModel;
            state.modelCacheSignatures[cacheKey] = cacheSignature;
        }
    }
    syncSetupButtonsAndHints(state);
    syncMenuMusicForPage(state);
    state.insightHotspots.clear();
    bool dashboardEmptyState = state.currentPage == GuiPage::Dashboard && !state.career.myTeam;
    const bool frontMenuPage = isFrontMenuPage(state.currentPage);

    if (state.infoLabel) {
        const LONG_PTR style = GetWindowLongPtrW(state.infoLabel, GWL_STYLE);
        const LONG_PTR align = state.currentPage == GuiPage::Transfers ? SS_CENTER : SS_LEFT;
        if ((style & SS_TYPEMASK) != align) {
            SetWindowLongPtrW(state.infoLabel, GWL_STYLE, (style & ~SS_TYPEMASK) | align);
        }
    }
    if (frontMenuPage) {
        updateDynamicStaticText(state, state.pageTitleLabel, "");
        updateDynamicStaticText(state, state.breadcrumbLabel, "");
        updateDynamicStaticText(state, state.infoLabel, "");
    } else {
        updateDynamicStaticText(state, state.pageTitleLabel, state.currentModel.title);
        updateDynamicStaticText(state, state.breadcrumbLabel, state.currentModel.breadcrumb);
        updateDynamicStaticText(state, state.infoLabel, state.currentModel.infoLine);
    }
    updateDynamicStaticText(state, state.summaryLabel, friendlyPanelTitle(state.currentModel.summary.title));
    setWindowTextUtf8(state.summaryEdit, state.currentModel.summary.content);
    updateDynamicStaticText(state, state.detailLabel, friendlyPanelTitle(state.currentModel.detail.title));
    setWindowTextUtf8(state.detailEdit, state.currentModel.detail.content);
    updateDynamicStaticText(state, state.newsLabel, friendlyPanelTitle(state.currentModel.feed.title));
    if (state.instructionButton) {
        std::string actionLabel = "Instruccion";
        if (state.currentPage == GuiPage::Dashboard) {
            actionLabel = dashboardShowsPostWeekDigest(state) ? "Decidir" : "Reunion";
        }
        else if (state.currentPage == GuiPage::Squad || state.currentPage == GuiPage::Youth) actionLabel = "Hablar";
        else if (state.currentPage == GuiPage::Board) actionLabel = "Gestión";
        else if (state.currentPage == GuiPage::News) actionLabel = "Decidir";
        else if (state.currentPage == GuiPage::Tactics || state.currentPage == GuiPage::Calendar) actionLabel = "Plan rival";
        setWindowTextUtf8(state.instructionButton, actionLabel);
    }
    if (state.planButton) {
        std::string planLabel = "Plan";
        if (state.currentPage == GuiPage::Tactics) planLabel = "Auto convocatoria";
        else if (state.currentPage == GuiPage::Calendar) planLabel = "Entrenamiento";
        else if (state.currentPage == GuiPage::Squad) planLabel = "Instrucc.";
        setWindowTextUtf8(state.planButton, planLabel);
    }
    if (state.scoutActionButton) {
        setWindowTextUtf8(state.scoutActionButton, state.currentPage == GuiPage::News ? "Asignar" : "Otear");
    }
    if (state.loanButton) {
        setWindowTextUtf8(
            state.loanButton,
            state.currentPage == GuiPage::Tactics
                ? "Titular"
                : (state.currentPage == GuiPage::Transfers ? "Pedir cesion" : "Ceder"));
    }

    if (state.renewButton) {
        setWindowTextUtf8(
            state.renewButton,
            state.currentPage==GuiPage::Calendar || state.currentPage==GuiPage::League ? "Copas" :
            state.currentPage == GuiPage::Tactics ? "Suplente" : "Renovar");
    }

    if (state.sellButton) {
        setWindowTextUtf8(
            state.sellButton,
            state.currentPage == GuiPage::Tactics ? "Fuera" : "Vender");
    }

    if (state.buyButton) {
        setWindowTextUtf8(
            state.buyButton,
            state.currentPage == GuiPage::Tactics ? "Aplicar convocatoria" : "Comprar");
    }

    if (state.currentPage == GuiPage::Transfers) syncTransferPager(state);
    renderListPanel(state, state.tableLabel, state.tableList, state.currentModel.primary);
    renderListPanel(state, state.squadLabel, state.squadList, state.currentModel.secondary);
    renderListPanel(state, state.transferLabel, state.transferList, state.currentModel.footer);
    SendMessageW(state.newsList, LB_SETITEMHEIGHT, 0, scaleByDpi(state, state.currentPage == GuiPage::Saves ? 162 : 23));
    renderFeed(state.newsList, state.currentModel.feed.lines);
    syncSaveBrowserSelection(state);

    const bool youth = state.currentPage == GuiPage::Youth;
    if (youth) {
        setControlVisibility(state, state.summaryLabel, false);
        setControlVisibility(state, state.summaryEdit, false);
    }
    bool showTable = !frontMenuPage && state.currentPage != GuiPage::Tactics && !youth && !dashboardEmptyState;
    bool showTableLabel = showTable;
    bool showSquad = !frontMenuPage && !dashboardEmptyState;
    bool showSquadLabel = showSquad;
    bool showFooter = !frontMenuPage && !dashboardEmptyState;
    bool showFooterLabel = showFooter;
    bool showFilter = !frontMenuPage && !dashboardEmptyState && state.currentPage != GuiPage::Dashboard && !(state.currentPage == GuiPage::Transfers && state.globalSearchActive);
    bool showGlobalSearch = !frontMenuPage && state.currentPage == GuiPage::Transfers && state.globalSearchActive;
    const bool showTacticsEditor =
        !frontMenuPage &&
        !dashboardEmptyState &&
        state.currentPage == GuiPage::Tactics;
    setControlVisibility(state, state.tableList, showTable);
    setControlVisibility(state, state.tableLabel, showTableLabel);
    setControlVisibility(state, state.squadList, showSquad);
    setControlVisibility(state, state.squadLabel, showSquadLabel);
    setControlVisibility(state, state.transferList, showFooter);
    setControlVisibility(state, state.transferLabel, showFooterLabel);
    setControlVisibility(state, state.filterLabel, showFilter && state.currentPage != GuiPage::Transfers);
    setControlVisibility(state, state.filterCombo, showFilter);
    setControlVisibility(state, state.globalSearchEdit, showGlobalSearch);
    if (state.currentPage == GuiPage::Squad || state.currentPage == GuiPage::Youth) {
        // Reservar la cabecera que comparte el informe con el botón Ficha.
        setControlVisibility(state, state.detailLabel, true);
    }
    if (state.currentPage == GuiPage::Transfers) {
        // WM_SETREDRAW oculta los titulos. El layout necesita reservar su altura al buscar.
        setControlVisibility(state, state.summaryLabel, true);
        setControlVisibility(state, state.detailLabel, true);
        if (state.transferSearchToggle) {
            setWindowTextUtf8(state.transferSearchToggle, showGlobalSearch ? "Volver a filtros" : "Buscar");
        }
    }

    if (state.filterLabel) {
        setWindowTextUtf8(
            state.filterLabel,
            state.currentPage == GuiPage::Tactics
                ? "Vista"
                : "Filtro");
    }

    const std::array<HWND, 18> tacticsEditorControls = {{
        state.tacticFormationLabel,
        state.tacticFormationCombo,
        state.tacticMentalityLabel,
        state.tacticMentalityCombo,
        state.tacticPressingLabel,
        state.tacticPressingCombo,
        state.tacticTempoLabel,
        state.tacticTempoCombo,
        state.tacticWidthLabel,
        state.tacticWidthCombo,
        state.tacticLineLabel,
        state.tacticLineCombo,
        state.tacticMarkingLabel,
        state.tacticMarkingCombo,
        state.tacticInstructionLabel,
        state.tacticInstructionCombo,
        state.tacticLineupSlotLabel,
        state.tacticLineupSlotCombo
    }};

    for (HWND control : tacticsEditorControls) {
        setControlVisibility(
            state,
            control,
            showTacticsEditor);
    }

    const std::array<HWND, 8> tacticsEditorCombos = {{
        state.tacticFormationCombo,
        state.tacticMentalityCombo,
        state.tacticPressingCombo,
        state.tacticTempoCombo,
        state.tacticWidthCombo,
        state.tacticLineCombo,
        state.tacticMarkingCombo,
        state.tacticInstructionCombo
    }};

    for (HWND combo : tacticsEditorCombos) {
        if (combo) {
            EnableWindow(
                combo,
                showTacticsEditor &&
                state.career.myTeam &&
                !state.actionInProgress);
        }
    }

    layoutWindow(state);
    autosizeVisibleLists(state);
    const long long elapsed = static_cast<long long>(GetTickCount() - refreshStart);
    state.pageTraceMs[static_cast<int>(state.currentPage)] = elapsed;
    state.lastPageTrace = pageTitleFor(state.currentPage) + " render " + std::to_string(elapsed) + " ms";
#ifndef NDEBUG
    if (isHeavyPage(state.currentPage) && state.infoLabel) {
        setWindowTextUtf8(state.infoLabel, state.currentModel.infoLine + " | " + state.lastPageTrace);
    }
#endif
}

void autosizeCurrentLists(AppState& state) {
    autosizeVisibleLists(state);
}

void refreshAll(AppState& state) {
    check_game_ready(state);
    refreshCurrentPage(state);
}

namespace {

POINT readListPosition(HWND list) {
    if (!list || !ListView_GetItemCount(list)) return {};
    return {GetScrollPos(list, SB_HORZ), ListView_GetTopIndex(list)};
}

void restoreListPosition(HWND list, const POINT& position) {
    if (!list) return;
    const int count = ListView_GetItemCount(list);
    RECT row{};
    if (count <= 0 || !ListView_GetItemRect(list, 0, &row, LVIR_BOUNDS)) return;
    const int top = std::clamp(static_cast<int>(position.y), 0, count - 1);
    const int dy = (top - ListView_GetTopIndex(list)) * (row.bottom - row.top);
    const int dx = position.x - GetScrollPos(list, SB_HORZ);
    if (dx || dy) ListView_Scroll(list, dx, dy);
}

PagePosition readPagePosition(const AppState& state) {
    PagePosition pos;
    pos.filter = state.currentFilter;
    pos.scrollY = state.pageScrollY;
    pos.primary = readListPosition(state.tableList);
    pos.secondary = readListPosition(state.squadList);
    pos.footer = readListPosition(state.transferList);
    pos.summaryLine = static_cast<int>(SendMessageW(state.summaryEdit, EM_GETFIRSTVISIBLELINE, 0, 0));
    pos.detailLine = static_cast<int>(SendMessageW(state.detailEdit, EM_GETFIRSTVISIBLELINE, 0, 0));
    pos.newsTop = static_cast<int>(SendMessageW(state.newsList, LB_GETTOPINDEX, 0, 0));
    return pos;
}

void restorePanelPositions(const AppState& state, const PagePosition& pos) {
    restoreListPosition(state.tableList, pos.primary);
    restoreListPosition(state.squadList, pos.secondary);
    restoreListPosition(state.transferList, pos.footer);
    auto restoreText = [](HWND edit, int line) {
        if (!edit) return;
        const auto current = SendMessageW(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
        if (line != current) SendMessageW(edit, EM_LINESCROLL, 0, line - current);
    };
    restoreText(state.summaryEdit, pos.summaryLine);
    restoreText(state.detailEdit, pos.detailLine);
    if (state.newsList && pos.newsTop >= 0) {
        SendMessageW(state.newsList, LB_SETTOPINDEX, pos.newsTop, 0);
    }
}

}  // namespace

void resetCareerNavigation(AppState& state) {
    stopWheelScroll(state);
    cancelTacticsSelection(state);
    state.tacticLineupDraftXI.clear();
    state.tacticLineupDraftBench.clear();
    state.tacticLineupTeamKey.clear();
    state.lineupDraftFormation.clear();
    state.tacticLineupDraftDirty = false;
    state.pagePositions.clear();
    state.transferPage = 0;
    state.transferSearchPage = 0;
    state.transferSort = state.transferSearchSort = {-1, true};
    state.combinedTransferFilters = {};
    state.comparisonPlayer = {};
    state.selectedTransferPlayer.clear();
    state.selectedTransferClub.clear();
    state.modelCache.clear();
    state.modelCacheSignatures.clear();
    state.currentPage = GuiPage::Dashboard;
    state.pageScrollY = 0;
    state.currentFilter = "Todo";
    state.globalSearchActive = false;
    state.playerBeforeSearch.clear();
    state.clubBeforeSearch.clear();
    state.globalSearchQuery.clear();
    if (state.globalSearchEdit) SetWindowTextW(state.globalSearchEdit, L"");
}

void setCurrentPage(AppState& state, GuiPage page, const std::string& requestedFilter) {
    stopWheelScroll(state);
    if (state.currentPage == page && requestedFilter.empty()) {
        refreshCurrentPage(state);
        return;
    }
    if (isCareerPage(state.currentPage) && state.currentPage != page) {
        state.pagePositions[state.currentPage] = readPagePosition(state);
    }

    PagePosition position;
    const auto options = filterOptionsForPage(page);
    const auto saved = state.pagePositions.find(page);
    const bool restore = requestedFilter.empty() && saved != state.pagePositions.end();
    if (restore) position = saved->second;
    else position.filter = requestedFilter;
    const bool restoreCombined = restore && page == GuiPage::Transfers && position.filter == kCombinedTransferFilter;
    if (!restoreCombined && std::find(options.begin(), options.end(), position.filter) == options.end()) {
        position.filter = options.empty() ? std::string() : options.front();
    }
    state.currentPage = page;
    state.pageScrollY = position.scrollY;
    state.currentFilter = position.filter;
    if (page == GuiPage::Transfers && !requestedFilter.empty()) state.transferPage = 0;
    if (page == GuiPage::NewCareer) {
        // Preparar los campos mientras aun estan ocultos. El catalogo de esta
        // pantalla es independiente de la partida que pueda estar abierta.
        state.gameSetup = {};
        fillDivisionCombo(state, "");
        fillTeamCombo(state, "", "");
        if (state.managerEdit && GetWindowTextLengthW(state.managerEdit)) {
            setWindowTextUtf8(state.managerEdit, "");
        }
    }
    refreshCurrentPage(state);
    if (restore) restorePanelPositions(state, position);
}

void queuePageTransition(AppState& state, GuiPage page) {
    if (!state.window || !IsWindow(state.window)) {
        setCurrentPage(state, page);
        return;
    }
    if (state.pageChangeQueued && state.queuedPage == page) return;
    state.queuedPage = page;
    state.pageChangeQueued = true;
    setCurrentPage(state, page); // cambiar ahora para evitar que el menu principal quede mostrado momentáneamente
    PostMessageW(state.window, kGuiPageTransitionMessage, static_cast<WPARAM>(static_cast<int>(page)), 0);
}

const std::string& tacticsFormation(const AppState& state) {
    if (state.tacticLineupDraftDirty && !state.lineupDraftFormation.empty()) return state.lineupDraftFormation;
    return state.career.myTeam->formation;
}

std::vector<std::string> tacticLineupSlots(const std::string& formation) {
    const auto scheme = match_formation::schemeFor(formation);

    std::vector<std::string> slots;
    slots.reserve(11);

    slots.push_back("ARQ");

    auto appendLine =
        [&](const std::string& line, int count) {
            for (int i = 1; i <= count; ++i) {
                slots.push_back(
                    line + " " +
                    std::to_string(i));
            }
        };

    appendLine("DEF", scheme.defenders);
    appendLine("MED", scheme.midfielders);
    appendLine("DEL", scheme.forwards);

    return slots;
}

void refreshTacticsLineupSlotControl(AppState& state) {
    if (!state.tacticLineupSlotCombo ||
        !state.tacticLineupSlotLabel) {
        return;
    }

    const bool oldSuppress =
        state.suppressTacticEditorEvents;

    state.suppressTacticEditorEvents = true;

    SendMessageW(
        state.tacticLineupSlotCombo,
        CB_RESETCONTENT,
        0,
        0);

    setWindowTextUtf8(
        state.tacticLineupSlotLabel,
        "Destino");

    if (state.currentPage != GuiPage::Tactics ||
        !state.career.myTeam) {

        EnableWindow(
            state.tacticLineupSlotCombo,
            FALSE);

        state.suppressTacticEditorEvents =
            oldSuppress;

        return;
    }

    ensureTacticsLineupDraft(state);

    Team& team =
        *state.career.myTeam;

    const auto playerIt =
        std::find_if(
            team.players.begin(),
            team.players.end(),
            [&](const Player& player) {
                return player.name ==
                       state.selectedPlayerName;
            });

    if (playerIt == team.players.end()) {
        const std::wstring placeholder =
            L"Selecciona un jugador";

        SendMessageW(
            state.tacticLineupSlotCombo,
            CB_ADDSTRING,
            0,
            reinterpret_cast<LPARAM>(
                placeholder.c_str()));

        SendMessageW(
            state.tacticLineupSlotCombo,
            CB_SETCURSEL,
            0,
            0);

        EnableWindow(
            state.tacticLineupSlotCombo,
            FALSE);

        state.suppressTacticEditorEvents =
            oldSuppress;

        return;
    }

    const std::vector<std::string> starterSlots =
        tacticLineupSlots(tacticsFormation(state));

    std::vector<std::string> destinations =
        starterSlots;

    for (int i = 1; i <= 7; ++i) {
        destinations.push_back(
            "SUPLENTE " +
            std::to_string(i));
    }

    destinations.push_back("FUERA");

    for (const std::string& destination :
         destinations) {

        const std::wstring wide =
            utf8ToWide(destination);

        SendMessageW(
            state.tacticLineupSlotCombo,
            CB_ADDSTRING,
            0,
            reinterpret_cast<LPARAM>(
                wide.c_str()));
    }

    int selectedDestination =
        static_cast<int>(
            destinations.size()) - 1;

    const auto starterIt =
        std::find(
            state.tacticLineupDraftXI.begin(),
            state.tacticLineupDraftXI.end(),
            state.selectedPlayerName);

    if (starterIt !=
        state.tacticLineupDraftXI.end()) {

        selectedDestination =
            static_cast<int>(
                std::distance(
                    state.tacticLineupDraftXI.begin(),
                    starterIt));

    } else {
        const auto benchIt =
            std::find(
                state.tacticLineupDraftBench.begin(),
                state.tacticLineupDraftBench.end(),
                state.selectedPlayerName);

        if (benchIt !=
            state.tacticLineupDraftBench.end()) {

            selectedDestination =
                static_cast<int>(
                    starterSlots.size()) +
                static_cast<int>(
                    std::distance(
                        state.tacticLineupDraftBench.begin(),
                        benchIt));
        }
    }

    SendMessageW(
        state.tacticLineupSlotCombo,
        CB_SETCURSEL,
        selectedDestination,
        0);

    EnableWindow(
        state.tacticLineupSlotCombo,
        !state.actionInProgress);

    state.suppressTacticEditorEvents =
        oldSuppress;
}

std::string tacticsPlayerAt(const AppState& state, int slot) {
    if (slot < 0 || slot >= 18) return {};
    const auto& group = slot < 11 ? state.tacticLineupDraftXI : state.tacticLineupDraftBench;
    const size_t index = static_cast<size_t>(slot < 11 ? slot : slot - 11);
    return index < group.size() ? group[index] : std::string{};
}

void cancelTacticsSelection(AppState& state) {
    const auto& pointer = state.tacticsPointer;
    if (pointer.pressed < 0 && pointer.selected < 0) return;
    const bool release = pointer.pressed >= 0 && state.window && GetCapture() == state.window;
    state.tacticsPointer = {};
    if (release) ReleaseCapture();
    if (state.window) InvalidateRect(state.window, &state.layout.primaryPanel.body, FALSE);
}

void discardTacticsLineup(AppState& state) {
    if (!state.tacticLineupDraftDirty || state.currentPage != GuiPage::Tactics || !state.career.myTeam) return;
    state.tacticLineupDraftDirty = false;
    state.modelCache.clear();
    state.modelCacheSignatures.clear();
    ensureTacticsLineupDraft(state);
    refreshCurrentPage(state);
    setStatus(state, "Se descartaron los cambios pendientes de la convocatoria.");
}

void assignSelectedTacticLineupSlot(AppState& state) {
    const int target = static_cast<int>(SendMessageW(state.tacticLineupSlotCombo, CB_GETCURSEL, 0, 0));
    assignTacticLineupSlot(state, target);
}

void assignTacticLineupSlot(AppState& state, int target) {
    if (state.currentPage != GuiPage::Tactics || !state.career.myTeam || state.actionInProgress ||
        state.pageRefreshInProgress || state.simulationProgressActive || state.matchCenter.live) return;

    ensureTacticsLineupDraft(state);

    Team& team =
        *state.career.myTeam;

    const auto playerIt =
        std::find_if(
            team.players.begin(),
            team.players.end(),
            [&](const Player& player) {
                return player.name ==
                       state.selectedPlayerName;
            });

    if (playerIt == team.players.end()) {
        setStatus(
            state,
            "Selecciona un jugador de la convocatoria.");
        return;
    }

    const std::vector<std::string> starterSlots =
        tacticLineupSlots(tacticsFormation(state));

    const int starterSlotCount =
        static_cast<int>(
            starterSlots.size());

    constexpr int benchSlotCount = 7;

    const int outsideDestination =
        starterSlotCount +
        benchSlotCount;

    if (target < 0 ||
        target > outsideDestination) {
        return;
    }

    const bool targetStarter =
        target < starterSlotCount;

    const bool targetBench =
        target >= starterSlotCount &&
        target < outsideDestination;

    if ((targetStarter ||
         targetBench) &&
        (playerIt->injured ||
         playerIt->matchesSuspended > 0)) {

        setStatus(
            state,
            state.selectedPlayerName +
                " no esta disponible para jugar.");
        refreshTacticsLineupSlotControl(state);
        return;
    }

    auto starterIt =
        std::find(
            state.tacticLineupDraftXI.begin(),
            state.tacticLineupDraftXI.end(),
            state.selectedPlayerName);

    auto benchIt =
        std::find(
            state.tacticLineupDraftBench.begin(),
            state.tacticLineupDraftBench.end(),
            state.selectedPlayerName);

    int currentStarter = -1;
    int currentBench = -1;

    if (starterIt !=
        state.tacticLineupDraftXI.end()) {

        currentStarter =
            static_cast<int>(
                std::distance(
                    state.tacticLineupDraftXI.begin(),
                    starterIt));
    }

    if (benchIt !=
        state.tacticLineupDraftBench.end()) {

        currentBench =
            static_cast<int>(
                std::distance(
                    state.tacticLineupDraftBench.begin(),
                    benchIt));
    }

    std::string destinationName;

    if (targetStarter) {
        destinationName =
            starterSlots[
                static_cast<size_t>(
                    target)];

        if (currentStarter == target) {
            return;
        }

        if (target <
            static_cast<int>(
                state.tacticLineupDraftXI.size())) {

            const std::string displaced =
                state.tacticLineupDraftXI[
                    static_cast<size_t>(
                        target)];

            if (currentStarter >= 0) {
                std::swap(
                    state.tacticLineupDraftXI[
                        static_cast<size_t>(
                            currentStarter)],
                    state.tacticLineupDraftXI[
                        static_cast<size_t>(
                            target)]);

            } else {
                state.tacticLineupDraftXI[
                    static_cast<size_t>(
                        target)] =
                    state.selectedPlayerName;

                if (currentBench >= 0) {
                    state.tacticLineupDraftBench[
                        static_cast<size_t>(
                            currentBench)] =
                        displaced;
                }
            }

        } else {
            if (currentStarter >= 0) {
                state.tacticLineupDraftXI.erase(
                    state.tacticLineupDraftXI.begin() +
                    currentStarter);

                currentBench = -1;
            }

            if (currentBench >= 0) {
                state.tacticLineupDraftBench.erase(
                    state.tacticLineupDraftBench.begin() +
                    currentBench);
            }

            const int insertIndex =
                std::min(
                    target,
                    static_cast<int>(
                        state.tacticLineupDraftXI.size()));

            state.tacticLineupDraftXI.insert(
                state.tacticLineupDraftXI.begin() +
                    insertIndex,
                state.selectedPlayerName);
        }

    } else if (targetBench) {
        const int benchTarget =
            target -
            starterSlotCount;

        destinationName =
            "SUPLENTE " +
            std::to_string(
                benchTarget + 1);

        if (currentBench ==
            benchTarget) {
            return;
        }

        if (benchTarget <
            static_cast<int>(
                state.tacticLineupDraftBench.size())) {

            const std::string displaced =
                state.tacticLineupDraftBench[
                    static_cast<size_t>(
                        benchTarget)];

            if (currentBench >= 0) {
                std::swap(
                    state.tacticLineupDraftBench[
                        static_cast<size_t>(
                            currentBench)],
                    state.tacticLineupDraftBench[
                        static_cast<size_t>(
                            benchTarget)]);

            } else {
                state.tacticLineupDraftBench[
                    static_cast<size_t>(
                        benchTarget)] =
                    state.selectedPlayerName;

                if (currentStarter >= 0) {
                    state.tacticLineupDraftXI[
                        static_cast<size_t>(
                            currentStarter)] =
                        displaced;
                }
            }

        } else {
            if (currentStarter >= 0) {
                state.tacticLineupDraftXI.erase(
                    state.tacticLineupDraftXI.begin() +
                    currentStarter);

                currentBench = -1;
            }

            if (currentBench >= 0) {
                state.tacticLineupDraftBench.erase(
                    state.tacticLineupDraftBench.begin() +
                    currentBench);
            }

            const int insertIndex =
                std::min(
                    benchTarget,
                    static_cast<int>(
                        state.tacticLineupDraftBench.size()));

            state.tacticLineupDraftBench.insert(
                state.tacticLineupDraftBench.begin() +
                    insertIndex,
                state.selectedPlayerName);
        }

    } else {
        destinationName = "FUERA";

        if (currentStarter >= 0) {
            state.tacticLineupDraftXI.erase(
                state.tacticLineupDraftXI.begin() +
                currentStarter);
        }

        if (currentBench >= 0) {
            state.tacticLineupDraftBench.erase(
                state.tacticLineupDraftBench.begin() +
                currentBench);
        }
    }

    state.tacticLineupDraftDirty = true;
    state.modelCache.clear();
    state.modelCacheSignatures.clear();

    const std::string selectedName =
        state.selectedPlayerName;

    refreshCurrentPage(state);

    state.selectedPlayerName =
        selectedName;

    setStatus(
        state,
        selectedName +
            " -> " +
            destinationName +
            ". Pulsa Aplicar convocatoria para confirmar.");
}

void ensureTacticsLineupDraft(AppState& state) {
    if (!state.career.myTeam) {
        state.tacticLineupDraftXI.clear();
        state.tacticLineupDraftBench.clear();
        state.tacticLineupTeamKey.clear();
        state.lineupDraftFormation.clear();
        state.tacticLineupDraftDirty = false;
        return;
    }

    Team& team = *state.career.myTeam;

    const std::string teamKey =
        team.division + "|" +
        team.name + "|" +
        std::to_string(team.players.size());

    if (state.tacticLineupDraftDirty &&
        state.tacticLineupTeamKey == teamKey) {
        return;
    }

    state.lineupDraftFormation.clear();
    state.tacticLineupDraftXI.clear();
    state.tacticLineupDraftBench.clear();

    const std::vector<int> xi = team.getStartingXIIndices();

    for (int index : xi) {
        if (index < 0 ||
            index >= static_cast<int>(team.players.size())) {
            continue;
        }

        state.tacticLineupDraftXI.push_back(
            team.players[static_cast<size_t>(index)].name);
    }

    const std::vector<int> bench = team.getBenchIndices(7);

    for (int index : bench) {
        if (index < 0 ||
            index >= static_cast<int>(team.players.size())) {
            continue;
        }

        const std::string& name =
            team.players[static_cast<size_t>(index)].name;

        if (std::find(
                state.tacticLineupDraftXI.begin(),
                state.tacticLineupDraftXI.end(),
                name) == state.tacticLineupDraftXI.end()) {
            state.tacticLineupDraftBench.push_back(name);
        }
    }

    state.tacticLineupTeamKey = teamKey;
    state.tacticLineupDraftDirty = false;
}

void setSelectedTacticPlayerRole(
    AppState& state,
    const std::string& role) {

    if (!state.career.myTeam) {
        setStatus(state, "No hay equipo activo.");
        return;
    }

    ensureTacticsLineupDraft(state);

    if (state.selectedPlayerName.empty()) {
        setStatus(state, "Selecciona primero un jugador de la convocatoria.");
        return;
    }

    Team& team = *state.career.myTeam;

    auto playerIt =
        std::find_if(
            team.players.begin(),
            team.players.end(),
            [&](const Player& player) {
                return player.name == state.selectedPlayerName;
            });

    if (playerIt == team.players.end()) {
        setStatus(state, "No se encontro el jugador seleccionado.");
        return;
    }

    if (role != "Fuera" &&
        (playerIt->injured || playerIt->matchesSuspended > 0)) {
        setStatus(
            state,
            playerIt->name +
                " no esta disponible por lesion o suspension.");
        return;
    }

    const std::string playerName = playerIt->name;

    const bool alreadyStarter =
        std::find(
            state.tacticLineupDraftXI.begin(),
            state.tacticLineupDraftXI.end(),
            playerName) != state.tacticLineupDraftXI.end();

    const bool alreadyBench =
        std::find(
            state.tacticLineupDraftBench.begin(),
            state.tacticLineupDraftBench.end(),
            playerName) != state.tacticLineupDraftBench.end();

    if (role == "Titular" &&
        !alreadyStarter &&
        state.tacticLineupDraftXI.size() >= 11) {
        setStatus(
            state,
            "El XI ya tiene 11 jugadores. Saca o mueve un titular primero.");
        return;
    }

    if (role == "Suplente" &&
        !alreadyBench &&
        state.tacticLineupDraftBench.size() >= 7) {
        setStatus(
            state,
            "La banca ya tiene 7 jugadores. Saca o mueve un suplente primero.");
        return;
    }

    auto eraseName =
        [&](std::vector<std::string>& values) {
            values.erase(
                std::remove(
                    values.begin(),
                    values.end(),
                    playerName),
                values.end());
        };

    eraseName(state.tacticLineupDraftXI);
    eraseName(state.tacticLineupDraftBench);

    if (role == "Titular") {
        state.tacticLineupDraftXI.push_back(playerName);
    } else if (role == "Suplente") {
        state.tacticLineupDraftBench.push_back(playerName);
    } else if (role != "Fuera") {
        setStatus(state, "Rol de convocatoria desconocido.");
        return;
    }

    state.tacticLineupDraftDirty = true;
    state.modelCache.clear();
    state.modelCacheSignatures.clear();

    refreshCurrentPage(state);

    setStatus(
        state,
        playerName + " -> " + role +
            ". Pulsa Aplicar convocatoria para confirmar.");
}

void autoSelectTacticsLineup(AppState& state) {
    if (!state.career.myTeam) {
        setStatus(state, "No hay equipo activo.");
        return;
    }

    Team automaticTeam = *state.career.myTeam;
    automaticTeam.formation = tacticsFormation(state);

    automaticTeam.preferredXI.clear();
    automaticTeam.preferredBench.clear();

    state.tacticLineupDraftXI.clear();
    state.tacticLineupDraftBench.clear();

    const std::vector<int> xi =
        automaticTeam.getStartingXIIndices();

    for (int index : xi) {
        if (index < 0 ||
            index >= static_cast<int>(automaticTeam.players.size())) {
            continue;
        }

        state.tacticLineupDraftXI.push_back(
            automaticTeam.players[static_cast<size_t>(index)].name);
    }

    const std::vector<int> bench =
        automaticTeam.getBenchIndices(7);

    for (int index : bench) {
        if (index < 0 ||
            index >= static_cast<int>(automaticTeam.players.size())) {
            continue;
        }

        const std::string& name =
            automaticTeam.players[static_cast<size_t>(index)].name;

        if (std::find(
                state.tacticLineupDraftXI.begin(),
                state.tacticLineupDraftXI.end(),
                name) == state.tacticLineupDraftXI.end()) {
            state.tacticLineupDraftBench.push_back(name);
        }
    }

    Team& team = *state.career.myTeam;

    state.tacticLineupTeamKey =
        team.division + "|" +
        team.name + "|" +
        std::to_string(team.players.size());

    state.tacticLineupDraftDirty = true;
    state.modelCache.clear();
    state.modelCacheSignatures.clear();

    refreshCurrentPage(state);

    setStatus(
        state,
        "Convocatoria automatica preparada. Revisa y pulsa Aplicar convocatoria.");
}

static bool validTacticsDraft(AppState& state) {
    if (!state.career.myTeam) {
        setStatus(state, "No hay equipo activo.");
        return false;
    }

    ensureTacticsLineupDraft(state);

    if (state.tacticLineupDraftXI.size() != 11) {
        setStatus(
            state,
            "La convocatoria necesita exactamente 11 titulares.");
        return false;
    }

    if (state.tacticLineupDraftBench.size() != 7) {
        setStatus(
            state,
            "La convocatoria necesita exactamente 7 suplentes.");
        return false;
    }

    Team& team = *state.career.myTeam;

    std::vector<std::string> selectedNames;

    auto validateGroup =
        [&](const std::vector<std::string>& group) {
            for (const std::string& name : group) {
                if (std::find(
                        selectedNames.begin(),
                        selectedNames.end(),
                        name) != selectedNames.end()) {
                    setStatus(
                        state,
                        "Un jugador aparece mas de una vez en la convocatoria.");
                    return false;
                }

                auto playerIt =
                    std::find_if(
                        team.players.begin(),
                        team.players.end(),
                        [&](const Player& player) {
                            return player.name == name;
                        });

                if (playerIt == team.players.end()) {
                    setStatus(
                        state,
                        "La convocatoria contiene un jugador que ya no esta en el plantel.");
                    return false;
                }

                if (playerIt->injured ||
                    playerIt->matchesSuspended > 0) {
                    setStatus(
                        state,
                        playerIt->name +
                            " no esta disponible por lesion o suspension.");
                    return false;
                }

                selectedNames.push_back(name);
            }

            return true;
        };

    return validateGroup(state.tacticLineupDraftXI) && validateGroup(state.tacticLineupDraftBench);
}

static bool canEditPresets(const AppState& state) {
    return state.currentPage == GuiPage::Tactics && state.career.myTeam &&
           !state.actionInProgress && !state.pageRefreshInProgress &&
           !state.simulationProgressActive && !state.matchCenter.live;
}

bool saveLineupPreset(AppState& state, size_t index) {
    if (!canEditPresets(state) || index >= state.career.myTeam->lineupPresets.size() ||
        !validTacticsDraft(state)) return false;
    LineupPreset preset{tacticsFormation(state), state.tacticLineupDraftXI, state.tacticLineupDraftBench};
    if (!preset.valid()) return false;
    state.career.myTeam->lineupPresets[index] = std::move(preset);
    setStatus(state, "Alineación guardada en el club. Guarda la partida para conservarla.");
    return true;
}

bool loadLineupPreset(AppState& state, size_t index) {
    if (!canEditPresets(state)) return false;
    auto plan = state.career.myTeam->prepareLineupPreset(index);
    if (!plan.valid()) return false;
    ensureTacticsLineupDraft(state);
    state.lineupDraftFormation = std::move(plan.formation);
    state.tacticLineupDraftXI = std::move(plan.starters);
    state.tacticLineupDraftBench = std::move(plan.bench);
    state.tacticLineupDraftDirty = true;
    state.modelCache.clear();
    state.modelCacheSignatures.clear();
    refreshCurrentPage(state);
    setStatus(state, "Revisa la formación y pulsa Aplicar convocatoria para confirmar.");
    return true;
}

void openLineupPresets(AppState& state) {
    if (!canEditPresets(state)) return;
    cancelTacticsSelection(state);
    ensureTacticsLineupDraft(state);
    dialogs::showLineupPresets(state);
}

void applyTacticsLineup(AppState& state) {
    if (!validTacticsDraft(state)) return;
    Team& team = *state.career.myTeam;
    if (!state.lineupDraftFormation.empty()) team.formation = state.lineupDraftFormation;
    state.lineupDraftFormation.clear();

    team.preferredXI = state.tacticLineupDraftXI;
    team.preferredBench = state.tacticLineupDraftBench;

    state.tacticLineupDraftDirty = false;
    state.modelCache.clear();
    state.modelCacheSignatures.clear();

    refreshCurrentPage(state);

    setStatus(
        state,
        "Convocatoria aplicada: 11 titulares, 7 suplentes y el resto fuera.");
}

void setTransferSearchActive(AppState& state, bool active) {
    if (!state.career.myTeam || state.actionInProgress || state.pageRefreshInProgress ||
        state.simulationProgressActive || (!active && !state.globalSearchActive)) return;

    if (active && !state.globalSearchActive) {
        state.transferSearchSort = {-1, true};
        state.playerBeforeSearch = state.selectedTransferPlayer;
        state.clubBeforeSearch = state.selectedTransferClub;
    } else if (!active) {
        state.selectedTransferPlayer = state.playerBeforeSearch;
        state.selectedTransferClub = state.clubBeforeSearch;
        state.playerBeforeSearch.clear();
        state.clubBeforeSearch.clear();
    }

    // Limpiar el campo sin que EN_CHANGE reconstruya el mercado por segunda vez.
    state.globalSearchActive = false;
    state.globalSearchQuery.clear();
    state.transferSearchPage = 0;
    if (state.globalSearchEdit) SetWindowTextW(state.globalSearchEdit, L"");
    state.globalSearchActive = active;
    setCurrentPage(state, GuiPage::Transfers);
    if (state.window) SetFocus(active ? state.globalSearchEdit : state.window);
    setStatus(state, active ? "Busqueda global activa. Escribe un jugador o club."
                            : "Busqueda global cerrada. Filtros de mercado restaurados.");
}

static bool canEditMarket(const AppState& state) {
    return state.currentPage == GuiPage::Transfers && state.career.myTeam && !state.pageRefreshInProgress &&
           !state.actionInProgress && !state.simulationProgressActive;
}

void applyTransferFilters(AppState& state, const TransferFilters& filters) {
    if (!canEditMarket(state) || state.globalSearchActive) return;
    state.combinedTransferFilters = filters;
    state.combinedTransferFilters.query = trim(filters.query);
    const auto& active = state.combinedTransferFilters;
    if (active.query.empty() && active.criteria.size() <= 1) {
        state.currentFilter = active.criteria.empty() ? "Todos" : active.criteria.front();
    } else {
        state.currentFilter = kCombinedTransferFilter;
    }
    state.transferPage = 0;
    refreshCurrentPage(state);
}

void editTransferFilters(AppState& state) {
    if (!canEditMarket(state) || state.globalSearchActive) return;
    auto filters = activeTransferFilters(state);
    if (dialogs::editMarketFilters(state.window, filters)) applyTransferFilters(state, filters);
}

void toggleTransferReference(AppState& state) {
    if (!canEditMarket(state)) return;
    if (!state.comparisonPlayer.empty()) {
        state.comparisonPlayer = {};
    } else if (state.currentModel.selectedTransferIndex >= 0) {
        state.comparisonPlayer = {state.selectedTransferClub, state.selectedTransferPlayer};
    } else {
        return;
    }
    syncTransferPlayerControls(state);
    if (state.window) layoutWindow(state);
}

void compareTransferPlayers(AppState& state) {
    if (!canEditMarket(state) || state.comparisonPlayer.empty() || state.currentPlayerPinned() ||
        state.currentModel.selectedTransferIndex < 0) return;
    const auto first = transferPreviewFor(state.career, state.comparisonPlayer);
    const auto second = transferPreviewFor(state.career, {state.selectedTransferClub, state.selectedTransferPlayer});
    if (!first || !second) {
        if (!first) state.comparisonPlayer = {};
        state.modelCache.erase(pageCacheKey(state, GuiPage::Transfers));
        refreshCurrentPage(state);
        dialogs::message(state.window, L"Uno de los jugadores ya no est\u00e1 disponible en el mercado.",
                         L"Comparar jugadores", MB_OK | MB_ICONINFORMATION);
        return;
    }
    dialogs::showComparison(state.window, *first, *second);
}

static void renderTransferPage(AppState& state) {
    // Reutilizar el mercado al ordenar o cambiar de página.
    updateTransferPage(state, state.currentModel);
    if (!state.tableList) return;

    state.pageRefreshInProgress = true;
    const int horizontal = GetScrollPos(state.tableList, SB_HORZ);
    SendMessageW(state.tableList, WM_SETREDRAW, FALSE, 0);
    renderListPanel(state, state.tableLabel, state.tableList, state.currentModel.primary);
    autosizeListViewColumns(state, state.tableList, state.currentModel.primary.columns);
    // ListView recalcula las barras al reactivar el dibujo de las columnas.
    SendMessageW(state.tableList, WM_SETREDRAW, TRUE, 0);
    const int dx = horizontal - GetScrollPos(state.tableList, SB_HORZ);
    if (dx) ListView_Scroll(state.tableList, dx, 0);
    RedrawWindow(state.tableList, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
    setWindowTextUtf8(state.detailEdit, state.currentModel.detail.content);
    updateDynamicStaticText(state, state.infoLabel, state.currentModel.infoLine);
    syncTransferPager(state);
    state.pageRefreshInProgress = false;
}

void changeTransferPage(AppState& state, int page) {
    if (!canEditMarket(state) || page < 0 || page >= state.currentModel.transferPageCount() ||
        page == state.activeTransferPage()) return;
    state.activeTransferPage() = page;
    renderTransferPage(state);
}

void handleFilterChange(AppState& state) {
    if (state.currentPage == GuiPage::Transfers) state.transferPage = 0;
    state.currentFilter = comboText(state.filterCombo);
    refreshCurrentPage(state);
}

static bool selectTransferRow(AppState& state, int row) {
    const auto& targets = state.currentModel.transferTargets;
    if (row < 0 || static_cast<size_t>(row) >= targets.size()) return false;
    const auto& target = targets[static_cast<size_t>(row)];
    if (target.player != state.selectedTransferPlayer || target.club != state.selectedTransferClub) {
        state.selectedTransferPlayer = target.player;
        state.selectedTransferClub = target.club;
        updateTransferDetail(state, state.currentModel);
        setWindowTextUtf8(state.detailEdit, state.currentModel.detail.content);
        syncTransferPlayerControls(state);
    }
    return true;
}

void stepTransferPlayer(AppState& state, int direction) {
    const auto& model = state.currentModel;
    if (state.currentPage != GuiPage::Transfers || state.pageRefreshInProgress ||
        state.actionInProgress || state.simulationProgressActive ||
        !model.transferResults || model.selectedTransferIndex < 0 ||
        (direction != -1 && direction != 1)) return;

    const int index = model.selectedTransferIndex + direction;
    if (index < 0 || index >= static_cast<int>(model.transferResults->size())) return;
    const int page = index / GuiPageModel::transferPageSize;
    if (page != state.activeTransferPage()) {
        // Al retroceder desde la primera fila, mostrar la ultima de la pagina anterior.
        const auto& target = model.transferResults->at(index);
        state.selectedTransferPlayer = target.player;
        state.selectedTransferClub = target.club;
        changeTransferPage(state, page);
        return;
    }

    const int row = index % GuiPageModel::transferPageSize;
    if (!selectTransferRow(state, row) || !state.tableList) return;
    const UINT flags = LVIS_SELECTED | LVIS_FOCUSED;
    ListView_SetItemState(state.tableList, -1, 0, flags);
    ListView_SetItemState(state.tableList, row, flags, flags);
    ListView_SetSelectionMark(state.tableList, row);
    ListView_EnsureVisible(state.tableList, row, FALSE);
}

void showNewsDetail(AppState& state, const std::string& line) {
    if (line.empty()) return;

    // La lista conserva una linea compacta. El panel de detalle separa sus
    // metadatos para leerla completa sin perder xG, tiros, clima o figura.
    std::string detail = "Noticia seleccionada\r\n\r\n" + line;
    const std::string separatorText = " \xC2\xB7 ";
    size_t separator = 0;
    while ((separator = detail.find(separatorText, separator)) != std::string::npos) {
        detail.replace(separator, separatorText.size(), "\r\n- ");
        separator += 4;
    }
    detail += "\r\n\r\nUsa el filtro superior para consultar otras entradas.";
    setWindowTextUtf8(state.detailEdit, detail);
    setStatus(state, "Noticia abierta en el panel de detalle.");
}

void handleListSelectionChange(AppState& state, int controlId) {
    if (state.pageRefreshInProgress) return;
    int row = -1;
    if (controlId == IDC_SQUAD_LIST) row = selectedListViewRow(state.squadList);
    if (controlId == IDC_TRANSFER_LIST) row = selectedListViewRow(state.transferList);
    if (controlId == IDC_TABLE_LIST) row = selectedListViewRow(state.tableList);
    if (row < 0) return;

    if (isDashboardActionCueList(state, controlId)) {
        const std::string destination = listViewText(state.transferList, row, 1);
        const std::string action = listViewText(state.transferList, row, 2);
        setStatus(state, "Doble click o Enter: " + action + " -> " + destination + ".");
        return;
    }

    if (state.currentPage == GuiPage::News && controlId == IDC_TABLE_LIST) {
        const std::string headline = listViewText(state.tableList, row, 1);
        if (!headline.empty()) showNewsDetail(state, headline);
        return;
    }

    if ((state.currentPage == GuiPage::Squad ||
         state.currentPage == GuiPage::Youth ||
         state.currentPage == GuiPage::Tactics) &&
        controlId == IDC_SQUAD_LIST) {
        const std::string playerName = listViewText(state.squadList, row, 0);
        if (playerName.empty() || playerName == state.selectedPlayerName) return;
        state.selectedPlayerName = playerName;
        refreshCurrentPage(state);
        return;
    }
    if (state.currentPage == GuiPage::Transfers && controlId == IDC_TABLE_LIST) {
        selectTransferRow(state, row);
        return;
    }
    if ((state.currentPage == GuiPage::League || state.currentPage == GuiPage::Calendar) && controlId == IDC_TABLE_LIST) {
        InvalidateRect(state.window, nullptr, TRUE);
    }
}

void handleFeedSelectionChange(AppState& state, int controlId) {
    if (state.pageRefreshInProgress || controlId != IDC_NEWS_LIST) return;
    const LRESULT row = SendMessageW(state.newsList, LB_GETCURSEL, 0, 0);
    if (row == LB_ERR || row < 0) return;

    if (state.currentPage == GuiPage::Saves) {
        if (row >= static_cast<LRESULT>(state.saveSlotPaths.size())) return;
        state.selectedSavePath = state.saveSlotPaths[static_cast<size_t>(row)];
        refreshCurrentPage(state);
        setStatus(state, "Guardado seleccionado: " + state.selectedSavePath + ".");
        return;
    }

    if (state.currentPage != GuiPage::News ||
        row >= static_cast<LRESULT>(state.currentModel.feed.lines.size())) return;

    showNewsDetail(state, state.currentModel.feed.lines[static_cast<size_t>(row)]);
}

void openPlayerSheet(AppState& state) {
    if (state.pageRefreshInProgress || !state.window) return;
    const auto sheet = selectedPlayerSheet(state);
    if (!sheet) return;
    const auto action=dialogs::showPlayerSheet(state.window,*sheet);
    if (action==dialogs::SheetAction::Training) runIndividualTrainingAction(state);
    if (action==dialogs::SheetAction::Profile) {
        if (sheet->confidence>=0) {
            dialogs::message(state.window, utf8ToWide(sheet->clubs).c_str(), L"Trayectoria", MB_OK);
        } else {
            dialogs::showPlayerProfile(state);
        }
    }
}

void activateListAction(AppState& state, int controlId) {
    if (state.pageRefreshInProgress) return;
    int row = -1;
    if (controlId == IDC_SQUAD_LIST) row = selectedListViewRow(state.squadList);
    if (controlId == IDC_TRANSFER_LIST) row = selectedListViewRow(state.transferList);
    if (controlId == IDC_TABLE_LIST) row = selectedListViewRow(state.tableList);
    if (row < 0) return;

    if ((controlId == IDC_SQUAD_LIST && (state.currentPage == GuiPage::Squad || state.currentPage == GuiPage::Youth)) ||
        (controlId == IDC_TABLE_LIST && state.currentPage == GuiPage::Transfers)) {
        openPlayerSheet(state);
        return;
    }

    if (isDashboardActionCueList(state, controlId)) {
        const std::string destination = listViewText(state.transferList, row, 1);
        const std::string action = listViewText(state.transferList, row, 2);
        if (isApplyDecisionCommand(action)) {
            if (state.actionInProgress) {
                setStatus(state, "Accion bloqueada: espera a que termine la simulacion semanal.");
                return;
            }
            ServiceResult result = applyWeeklyDecisionService(state.career, WeeklyDecision::Auto);
            if (result.ok) {
                consumeLatestWeeklyDigestService(state.career);
                syncCombosFromCareer(state);
                refreshAll(state);
            }
            setStatus(state, result.messages.empty()
                                 ? (result.ok ? "Decision semanal aplicada." : "No se pudo aplicar la decision semanal.")
                                 : result.messages.back());
            return;
        }
        const GuiPage targetPage = dashboardActionDestinationPage(destination);
        if (targetPage == GuiPage::Dashboard && toLower(trim(action)) == "simular") {
            if (state.actionInProgress) {
                setStatus(state, "Simulacion en progreso: la accion de simular ya esta corriendo.");
                return;
            }
            simulateWeek(state);
            return;
        }
        setCurrentPage(state, targetPage);
        setStatus(state, "Accion abierta: " + action + " -> " + pageTitleFor(targetPage) + ".");
    }
}

void handlePlayerContextMenu(AppState& state, int controlId, const NMITEMACTIVATE& activation) {
    if (state.pageRefreshInProgress || activation.iItem < 0) return;

    const bool managedPlayer =
        (state.currentPage == GuiPage::Squad || state.currentPage == GuiPage::Youth) &&
        controlId == IDC_SQUAD_LIST;
    const bool transferTarget =
        state.currentPage == GuiPage::Transfers &&
        controlId == IDC_TABLE_LIST;

    if (!managedPlayer && !transferTarget) return;

    HWND list = managedPlayer ? state.squadList : state.tableList;
    if (!list) return;

    POINT cursor{};
    GetCursorPos(&cursor);

    ListView_SetItemState(list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemState(list,
                          activation.iItem,
                          LVIS_SELECTED | LVIS_FOCUSED,
                          LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(list, activation.iItem, FALSE);

    if (managedPlayer) {
        const std::string playerName = listViewText(list, activation.iItem, 0);
        if (!state.career.myTeam || !findPlayerByName(*state.career.myTeam, playerName)) return;
        state.selectedPlayerName = playerName;
        refreshCurrentPage(state);
    } else if (!selectTransferRow(state, activation.iItem)) {
        return;
    }

    state.playerContextMenu.entries.clear();
    state.playerContextMenu.entries.push_back({IDC_PLAYER_SHEET, L"Ver ficha del jugador", false, !state.actionInProgress});
    state.playerContextMenu.entries.push_back({0, L"", true, false});
    if (transferTarget) {
        const bool listed = state.currentModel.selectedTransferOnShortlist();
        state.playerContextMenu.entries.push_back({IDC_SHORTLIST_BUTTON,
            listed ? L"Ya en la shortlist" : L"Agregar a shortlist", false, !listed && !state.actionInProgress});
        state.playerContextMenu.entries.push_back({0, L"", true, false});
        state.playerContextMenu.entries.push_back({IDC_BUY_BUTTON, L"Comprar", false, !state.actionInProgress});
        state.playerContextMenu.entries.push_back({IDC_PRECONTRACT_BUTTON, L"Precontrato", false, !state.actionInProgress});
        state.playerContextMenu.entries.push_back({IDC_LOAN_BUTTON, L"Pedir cesion", false, !state.actionInProgress});
    } else {
        state.playerContextMenu.entries.push_back({IDC_LOAN_BUTTON, L"Ceder", false, !state.actionInProgress});
        state.playerContextMenu.entries.push_back({IDC_RENEW_BUTTON, L"Renovar contrato", false, !state.actionInProgress});
        state.playerContextMenu.entries.push_back({IDC_SELL_BUTTON, L"Vender", false, !state.actionInProgress});
        state.playerContextMenu.entries.push_back({0, L"", true, false});
        state.playerContextMenu.entries.push_back({IDC_INDIVIDUAL_TRAINING, L"Entrenamiento individual", false, !state.actionInProgress});
        if (state.currentPage == GuiPage::Squad) {
            state.playerContextMenu.entries.push_back({IDC_PLAN_BUTTON, L"Cambiar instrucción individual", false, !state.actionInProgress});
        }
        state.playerContextMenu.entries.push_back({IDC_INSTRUCTION_BUTTON, L"Hablar con jugador", false, !state.actionInProgress});
    }

    showPlayerContextMenuPopup(state, cursor);
}
void handleListColumnClick(AppState& state, const NMLISTVIEW& view) {
    if (state.pageRefreshInProgress) return;
    if (canEditMarket(state) && view.hdr.idFrom == IDC_TABLE_LIST) {
        if (view.iSubItem < 0 || static_cast<size_t>(view.iSubItem) >= state.currentModel.primary.columns.size() ||
            !state.currentModel.transferPageCount()) return;
        auto& order = state.activeTransferSort();
        if (order.column != view.iSubItem) order = {view.iSubItem, true};
        else if (order.ascending) order.ascending = false;
        else order = {-1, true};
        state.activeTransferPage() = 0;
        renderTransferPage(state);
        return;
    }
    if ((state.currentPage == GuiPage::Squad || state.currentPage == GuiPage::Youth) && view.hdr.idFrom == IDC_SQUAD_LIST) {
        if (view.iSubItem < 0 || static_cast<size_t>(view.iSubItem) >= state.currentModel.secondary.columns.size()) return;
        auto& order = state.currentPage == GuiPage::Youth ? state.youthSort : state.squadSort;
        if (order.column == view.iSubItem) {
            order.ascending = !order.ascending;
        } else {
            order.column = view.iSubItem;
            order.ascending = state.currentPage != GuiPage::Youth || view.iSubItem < 3;
        }
        refreshCurrentPage(state);
    }
}

}  // namespace gui_win32

#endif
