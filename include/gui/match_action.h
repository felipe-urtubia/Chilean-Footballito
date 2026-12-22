#pragma once

#include <string>

namespace gui_win32 {

// El visor conserva los protagonistas aunque el motor publique el siguiente tramo.
struct VisualMatchAction2D {
    int minute = 0;
    int type = 0;
    int zone = 0;
    bool away = false;
    int playerOutIndex = -1;
    int playerInIndex = -1;
    int shooterIndex = -1;
    int assisterIndex = -1;
    std::string scorer{};
    std::string newFormation{};
    int addedMinute = 0;
    std::string keeper{};
};

} // namespace gui_win32
