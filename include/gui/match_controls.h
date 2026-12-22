#pragma once
#ifdef _WIN32
#include "simulation/match_day.h"
#include "simulation/match_orders.h"
#include "gui/match_action.h"
#include <windows.h>
#include <array>
#include <memory>

namespace gui_win32 {

struct MatchControls {
    std::shared_ptr<const match_day::Round> round;
    std::vector<match_orders::Order> orders;
    std::vector<int> ignored;
    int suggestedOut = -1, suggestedIn = -1;
    int marking = -1;
    bool choosingOrder = false;
    int tab = 0, page = 0, pages = 1;
    RECT orderButton{}, suggestButton{}, ignoreButton{}, prev{}, next{};
    std::array<RECT,4> choices{};
    std::array<RECT,3> tabs{};
    std::vector<std::pair<int,int>> batch;
    std::array<RECT,3> talks{};
    RECT replayButton{}, audioButton{};
    int talk = 0, addedMinute = 0, addedTotal = 0;
    std::string weather;
    bool muted = false, replaying = false, resumeAfterReplay = false;
    int replayFrame = 0;
    VisualMatchAction2D replayClip{};
    bool finalWhistle(int minute) const { return minute >= 90 && addedMinute == addedTotal; }

    void clearButtons() {
        orderButton = suggestButton = ignoreButton = prev = next = {};
        choices = {};
        tabs = {};
        suggestedOut = suggestedIn = -1;
    }
    bool hit(POINT p) const {
        for (auto& r : talks) if (PtInRect(&r,p)) return true;
        if (PtInRect(&replayButton,p) || PtInRect(&audioButton,p)) return true;
        for (auto& r : tabs) if (PtInRect(&r,p)) return true;
        for (auto& r : choices) if (PtInRect(&r,p)) return true;
        return PtInRect(&orderButton,p) || PtInRect(&suggestButton,p) || PtInRect(&ignoreButton,p) ||
               PtInRect(&prev,p) || PtInRect(&next,p);
    }
};

}
#endif
