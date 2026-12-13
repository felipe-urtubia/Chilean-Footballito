#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>

struct Career;

namespace gui_win32::dialogs {

enum class Panel {
    Main, Edit, Notice, Question, Warning, Error, Sale, Job, Incoming, Renewal, Club, Player,
    Archive, World, Report, Summary
};

int message(HWND owner, const wchar_t* body, const wchar_t* title, UINT flags);
INT_PTR form(HWND owner, Panel panel, DLGPROC proc, LPARAM data);
std::string pickSalePlayer(HWND owner, const Career& career);
void styleMain(HWND window);
void styleInput(HWND control);
void styleWindow(HWND window, Panel panel);
bool routeKey(HWND window, MSG& message);
void styleScrollbar(HWND control);

}  // namespace gui_win32::dialogs
#endif
