#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>

struct Career;
struct Player;

namespace gui_win32 {
struct TransferFilters;
struct TransferPreviewItem;
struct PlayerSheet;
struct AppState;
const std::wstring& gameWindowTitle();
}

namespace gui_win32::dialogs {

enum class Panel {
    Main, Edit, Notice, Question, Warning, Error, Sale, Job, Incoming, Renewal, Club, Player,
    Archive, World, Report, Summary, TransferFilters, Comparison, PlayerSheet, LineupPresets,
    Opponent, IndividualTraining, TeamDuties, PlayerProfile, Cups, Ceremony
};

int message(HWND owner, const wchar_t* body, const wchar_t* title, UINT flags);
INT_PTR form(HWND owner, Panel panel, DLGPROC proc, LPARAM data);
std::string pickSalePlayer(HWND owner, const Career& career);
bool editMarketFilters(HWND owner, TransferFilters& filters);
void showComparison(HWND owner, const TransferPreviewItem& first, const TransferPreviewItem& second);
enum class SheetAction { Close, Training, Profile };
SheetAction showPlayerSheet(HWND owner, const PlayerSheet& player);
void showTeamDuties(AppState& state);
void showPlayerProfile(AppState& state);
void showCups(AppState& state);
void showCeremony(AppState& state,int index);
std::string chooseIndividualTraining(HWND owner, const Player& player);
void showLineupPresets(AppState& state);
bool confirmOpponentPlan(HWND owner, const Career& career);
void styleMain(HWND window);
void styleInput(HWND control);
void styleWindow(HWND window, Panel panel);
bool routeKey(HWND window, MSG& message);
void styleScrollbar(HWND control);

}  // namespace gui_win32::dialogs
#endif
