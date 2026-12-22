#pragma once

#ifdef _WIN32

#include "gui/gui_internal.h"

namespace gui_win32 {

void syncMenuMusicForPage(AppState& state);
void refreshMenuMusicVolume(AppState& state);
void shutdownMenuMusic(AppState& state);
enum class StadiumCue { Crowd, Whistle, Chance, Goal };
void syncStadiumAudio(const AppState& state, StadiumCue cue = StadiumCue::Crowd, int key = -1);
void stopStadiumAudio();

}  // namespace gui_win32

#endif
