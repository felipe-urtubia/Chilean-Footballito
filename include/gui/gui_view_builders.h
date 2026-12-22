#pragma once

#ifdef _WIN32

#include "ai/ai_transfer_manager.h"
#include "career/transfer_briefing.h"
#include "career/career_support.h"
#include "gui/gui_internal.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace gui_win32 {

std::string pageTitleFor(GuiPage page);
std::string breadcrumbFor(GuiPage page);
bool isCongestedWeek(const Career& career);
std::string trainingSchedulePreview(const Team& team, bool congestedWeek, std::size_t limit = 3);
std::string boardStatusLabel(int confidence);
std::vector<DashboardMetric> buildMetrics(const AppState& state, const std::vector<std::string>& alerts);
LeagueTable selectedLeagueTable(const AppState& state);
std::string findNextMatchLine(const Career& career);
std::vector<std::vector<std::string> > buildFixtureRows(const Career& career, int limit, bool currentRound = false);
std::vector<std::string> buildAlertLines(const Career& career);
std::string teamConditionLabel(int averageFitness);
std::string teamMoraleLabel(int morale);
std::string severityLabel(int value, int high, int medium);
bool newsMatchesFilter(const std::string& line, const std::string& filter);
std::string lastMatchPanelText(const Career& career, std::size_t maxReportLines, std::size_t maxEvents);
std::string dressingRoomPanelText(const Career& career, std::size_t maxAlerts);
std::vector<std::string> buildFeedLines(const Career& career, const std::string& filter, std::size_t limit = 18);
std::string playerStatus(const Player& player);
int playerSortMetric(const Player& player, int column);
bool playerMatchesFilter(const Team& team, const Player& player, const std::string& filter);
bool youthMatchesFilter(const Player& player, const std::string& filter);
YouthOverview buildYouthOverview(const AppState& state, const Player* selected);
std::string expectedRoleLabel(const Team& team, const Player& player);
std::string playerInterestLabel(const Career& career, const Team& seller, const Player& player);
std::string sellerInterestLabel(const Team& seller, const Player& player);
std::string transferRadarLabel(const TransferTarget& target);
std::string transferMarketLabel(const TransferTarget& target);
std::string scoutingRiskLabel(int confidence);
std::string scoutingNextStepLabel(const TransferPreviewItem& target);
const Player* findPlayerByName(const Team& team, const std::string& name);
std::string buildPlayerProfile(const Team& team, const Player* player, int currentWeek = 1);
struct PlayerSheet {
    using Rating = transfer_briefing::AttributeRange;
    struct Sample {
        int week;
        Rating skill;
        Rating form;
    };
    struct Season {
        int season, matches, starts, goals, assists, yellowCards, redCards;
        Rating skill;
    };
    std::string name, club, position, role;
    int shirtNumber = 0;
    std::string nationality, specificPosition, alternatives, clubs;
    std::string trainingPlan;
    int age = 0;
    int confidence = -1; // -1 para el plantel propio.
    Rating potential{};
    std::vector<std::pair<std::wstring, Rating>> attributes;
    std::vector<Sample> progress;
    std::vector<Season> seasons; // La temporada en curso va primero.
};
std::optional<PlayerSheet> selectedPlayerSheet(const AppState& state);
ListPanelModel buildTeamStatusModel(const Career& career);
ListPanelModel buildLeagueTableModel(const Career& career, const std::string& filter);
ListPanelModel buildInjuryModel(const Career& career);
ListPanelModel buildFixtureModel(const Career& career, int limit, bool currentRound = false);
ListPanelModel buildSquadUnitModel(const Team& team);
ListPanelModel buildPlayerTableModel(AppState& state, bool youthOnly);
ListPanelModel buildComparisonModel(const Career& career, const Player* selected);
ListPanelModel buildTransferPipelineModel(const Career& career);
const std::vector<std::string>& transferFilterOptions();
TransferFilters activeTransferFilters(const AppState& state);
std::vector<TransferPreviewItem> buildTransferTargets(const Career& career,
                                                      const ClubTransferStrategy& strategy,
                                                      const TransferFilters& filters);
std::optional<TransferPreviewItem> transferPreviewFor(const Career& career, const TransferReference& ref);

GuiPageModel buildDashboardModel(AppState& state);
GuiPageModel buildMainMenuModel(AppState& state);
GuiPageModel buildSettingsPageModel(AppState& state);
GuiPageModel buildCreditsPageModel(AppState& state);
GuiPageModel buildSavesPageModel(AppState& state);
GuiPageModel buildSquadModel(AppState& state, bool youthOnly);
struct TacticsCard {
    const Player* player = nullptr;
    std::string slot;
    bool available = false;
    bool tired = false;
    bool misplaced = false;
};

// Se calcula al dibujar. Las referencias solo son válidas para la plantilla actual.
struct TacticsAdvice {
    std::array<TacticsCard, 18> cards{};
    int starters = 0;
    int averageSkill = 0;
    int averageFitness = 0;
    int tired = 0;
    int misplaced = 0;
    int unavailable = 0;
    int suggested = -1;
    bool swapMisplaced = false;
};
TacticsAdvice buildTacticsAdvice(const AppState& state, int source, int target);
struct LineupMetrics {
    bool saved = false;
    bool ready = false;
    int skill = 0;
    int fitness = 0;
    int attack = 0;
    int defense = 0;
    int tired = 0;
    int misplaced = 0;
    int injured = 0;
    int otherAbsences = 0;
};
struct LineupComparison {
    std::array<LineupMetrics, 2> sides{};
    int recommended = -1;
    std::string opponent;
    std::string reason;
};
LineupComparison compareLineups(const Career& career);
struct OpponentPreview {
    std::string name, venue, date, formation, mentality;
    int risk = 0;
    std::string riskLabel;
    int pressing = 0, defensiveLine = 0, width = 0;
    std::array<std::optional<int>, 3> strengths{}; // Defensa, mediocampo y ataque.
    std::string keyPlayer, keyPosition;
    int keySkill = 0;
    MatchPreparationPlan plan;
    std::string currentInstruction, currentTraining;
    int energy = 0;
    int heavyLegs = 0;
    LineupComparison lineups;
};
OpponentPreview buildOpponentPreview(const Career& career);
GuiPageModel buildTacticsModel(AppState& state);
GuiPageModel buildCalendarModel(AppState& state);
GuiPageModel buildLeagueModel(AppState& state);
GuiPageModel buildTransfersModel(AppState& state);
void updateTransferPage(AppState& state, GuiPageModel& model);
void updateTransferDetail(AppState& state, GuiPageModel& model);
GuiPageModel buildFinancesModel(AppState& state);
GuiPageModel buildBoardModel(AppState& state);
GuiPageModel buildNewsModel(AppState& state);
GuiPageModel buildModel(AppState& state);

}  // namespace gui_win32

#endif
