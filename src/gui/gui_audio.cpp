#include "gui/gui_audio.h"

#ifdef _WIN32

#include "utils/utils.h"

#include <mmsystem.h>
#include <array>
#include <cmath>
#include <algorithm>

#include <sstream>
#include <vector>

namespace gui_win32 {

namespace {

constexpr wchar_t kMenuMusicAlias[] = L"cf_menu_music";
constexpr wchar_t kLegacyMenuMusicFileName[] = L"Los Miserables - El Crack  Video Oficial (HD Remastered).mp3";
constexpr char kThemeManifestPath[] = "assets/audio/menu_themes.csv";

struct MenuThemeAsset {
    std::string id;
    std::string fileName;
    std::string title;
    std::string license;
    std::string usage;
    std::string notes;
};

bool fileExists(const std::wstring& path) {
    DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::wstring canonicalPath(const std::wstring& path) {
    wchar_t buffer[MAX_PATH]{};
    DWORD length = GetFullPathNameW(path.c_str(), MAX_PATH, buffer, nullptr);
    if (length == 0 || length >= MAX_PATH) return path;
    return std::wstring(buffer, buffer + length);
}

std::wstring directoryOf(const std::wstring& path) {
    size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    return path.substr(0, slash);
}

std::wstring joinWidePath(const std::wstring& base, const std::wstring& child) {
    if (base.empty()) return child;
    if (base.back() == L'\\' || base.back() == L'/') return base + child;
    return base + L"\\" + child;
}

std::wstring executableDirectory() {
    wchar_t buffer[MAX_PATH]{};
    DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return std::wstring();
    return directoryOf(std::wstring(buffer, buffer + length));
}

std::wstring currentDirectoryPath() {
    wchar_t buffer[MAX_PATH]{};
    DWORD length = GetCurrentDirectoryW(MAX_PATH, buffer);
    if (length == 0 || length >= MAX_PATH) return std::wstring();
    return std::wstring(buffer, buffer + length);
}

bool sendMci(const std::wstring& command) {
    return mciSendStringW(command.c_str(), nullptr, 0, nullptr) == 0;
}

std::vector<std::string> manifestCandidates() {
    return {
        kThemeManifestPath,
        joinPath("..", kThemeManifestPath),
        joinPath("..", joinPath("..", kThemeManifestPath))
    };
}

std::vector<MenuThemeAsset> loadThemeManifest() {
    std::vector<MenuThemeAsset> themes;
    std::vector<std::string> lines;
    std::string manifestPath;
    for (const auto& candidate : manifestCandidates()) {
        if (readTextFileLines(candidate, lines)) {
            manifestPath = candidate;
            break;
        }
    }

    if (manifestPath.empty()) {
        themes.push_back({"el-crack",
                          "assets/audio/Los Miserables - El Crack  Video Oficial (HD Remastered).mp3",
                          "El Crack",
                          "Dominio publico (segun confirmacion del usuario)",
                          "Frontend principal",
                          "Fallback integrado cuando no aparece el manifiesto."});
        return themes;
    }

    for (size_t i = 1; i < lines.size(); ++i) {
        const std::string line = trim(lines[i]);
        if (line.empty()) continue;
        const std::vector<std::string> cols = splitCsvLine(line);
        if (cols.size() < 6) continue;
        MenuThemeAsset asset;
        asset.id = toLower(trim(cols[0]));
        asset.fileName = trim(cols[1]);
        asset.title = trim(cols[2]);
        asset.license = trim(cols[3]);
        asset.usage = trim(cols[4]);
        asset.notes = trim(cols[5]);
        if (!asset.id.empty() && !asset.fileName.empty()) themes.push_back(asset);
    }

    if (themes.empty()) {
        themes.push_back({"el-crack",
                          "assets/audio/Los Miserables - El Crack  Video Oficial (HD Remastered).mp3",
                          "El Crack",
                          "Dominio publico (segun confirmacion del usuario)",
                          "Frontend principal",
                          "Fallback integrado cuando el manifiesto queda vacio."});
    }
    return themes;
}

const MenuThemeAsset* themeForSettings(const AppState& state, const std::vector<MenuThemeAsset>& themes) {
    const std::string desired = toLower(trim(state.settings.menuThemeId));
    for (const auto& theme : themes) {
        if (theme.id == desired) return &theme;
    }
    return themes.empty() ? nullptr : &themes.front();
}

std::wstring resolveThemePath(const AppState& state) {
    const std::vector<MenuThemeAsset> themes = loadThemeManifest();
    const MenuThemeAsset* theme = themeForSettings(state, themes);
    if (!theme) return std::wstring();

    const std::wstring exeDir = executableDirectory();
    const std::wstring cwd = currentDirectoryPath();
    const std::wstring wideFile = utf8ToWide(theme->fileName);
    const std::wstring projectFile = utf8ToWide(resolveProjectPath(theme->fileName));
    const std::wstring projectLegacy =
        utf8ToWide(resolveProjectPath("Los Miserables - El Crack  Video Oficial (HD Remastered).mp3"));
    const std::vector<std::wstring> candidates = {
        canonicalPath(utf8ToWide(theme->fileName)),
        canonicalPath(projectFile),
        canonicalPath(joinWidePath(cwd, wideFile)),
        canonicalPath(joinWidePath(exeDir, wideFile)),
        canonicalPath(joinWidePath(exeDir, utf8ToWide(std::string("..\\") + theme->fileName))),
        canonicalPath(joinWidePath(exeDir, utf8ToWide(std::string("..\\..\\") + theme->fileName))),
        canonicalPath(projectLegacy),
        joinWidePath(cwd, kLegacyMenuMusicFileName),
        joinWidePath(exeDir, kLegacyMenuMusicFileName),
        canonicalPath(joinWidePath(exeDir, std::wstring(L"..\\") + kLegacyMenuMusicFileName)),
        canonicalPath(joinWidePath(exeDir, std::wstring(L"..\\..\\") + kLegacyMenuMusicFileName))
    };

    for (const auto& candidate : candidates) {
        if (candidate.empty()) continue;
        const std::wstring normalized = canonicalPath(candidate);
        if (fileExists(normalized)) return normalized;
    }
    return std::wstring();
}

int volumeToMciScale(const AppState&, int volume) {
    const int clamped = game_settings::clampVolume(volume);
    return (clamped * 1000) / 100;
}

void setDeviceVolume(AppState& state, int volume) {
    if (!state.menuMusicOpened) return;
    std::wostringstream command;
    command << L"setaudio " << kMenuMusicAlias << L" volume to " << volumeToMciScale(state, volume);
    if (sendMci(command.str())) {
        state.menuMusicAppliedVolume = game_settings::clampVolume(volume);
    }
}

void fadeDeviceVolume(AppState& state, int targetVolume) {
    if (!state.menuMusicOpened) return;
    const int clampedTarget = game_settings::clampVolume(targetVolume);
    // Sleeping in this path freezes the Win32 message loop while settings or pages refresh.
    setDeviceVolume(state, clampedTarget);
}

void closeMenuMusicDevice(AppState& state) {
    if (state.menuMusicOpened) {
        sendMci(L"close " + std::wstring(kMenuMusicAlias));
    }
    state.menuMusicOpened = false;
    state.menuMusicPlaying = false;
    state.menuMusicAppliedVolume = -1;
}

void stopMenuMusic(AppState& state) {
    if (!state.menuMusicOpened || !state.menuMusicPlaying) return;
    if (state.settings.menuAudioFade) fadeDeviceVolume(state, 0);
    sendMci(L"stop " + std::wstring(kMenuMusicAlias));
    sendMci(L"seek " + std::wstring(kMenuMusicAlias) + L" to start");
    state.menuMusicPlaying = false;
}

void ensureMenuMusicOpened(AppState& state) {
    const std::wstring desiredPath = resolveThemePath(state);
    if (desiredPath.empty()) {
        state.menuMusicMissingReported = true;
        return;
    }

    if (state.menuMusicOpened && canonicalPath(state.menuMusicPath) != canonicalPath(desiredPath)) {
        closeMenuMusicDevice(state);
    }

    if (state.menuMusicOpened) return;

    state.menuMusicPath = desiredPath;
    std::wstring openCommand = L"open \"" + state.menuMusicPath + L"\" type mpegvideo alias " + std::wstring(kMenuMusicAlias);
    if (!sendMci(openCommand)) {
        state.menuMusicMissingReported = true;
        state.menuMusicPath.clear();
        return;
    }

    state.menuMusicOpened = true;
    state.menuMusicAppliedVolume = -1;
    setDeviceVolume(state, state.settings.menuAudioFade ? 0 : state.settings.volume);
}

}  // namespace

void syncMenuMusicForPage(AppState& state) {
    const bool onMainMenu = state.currentPage == GuiPage::MainMenu;
    const bool onFrontendPage =
        isFrontMenuPage(state.currentPage) || state.currentPage == GuiPage::NewCareer;
    const bool shouldPlay = game_settings::shouldPlayMenuMusic(state.settings, onMainMenu, onFrontendPage);
    if (!shouldPlay) {
        stopMenuMusic(state);
        return;
    }

    ensureMenuMusicOpened(state);
    if (!state.menuMusicOpened) return;
    if (!state.menuMusicPlaying) {
        if (state.settings.menuAudioFade) setDeviceVolume(state, 0);
        if (sendMci(L"play " + std::wstring(kMenuMusicAlias) + L" repeat")) {
            state.menuMusicPlaying = true;
        }
    }
    fadeDeviceVolume(state, state.settings.volume);
}

void refreshMenuMusicVolume(AppState& state) {
    if (!state.menuMusicOpened) return;
    fadeDeviceVolume(state, state.settings.volume);
}

namespace {
// PCM mono de 16 bits. El búfer permanece vivo mientras WinMM lo reproduce.
struct StadiumAudio {
    std::vector<unsigned char> wave;
    std::array<int,4> last{{-1,-1,-1,-1}};
    DWORD started = 0, duration = 0;
    bool playing = false;
};
StadiumAudio stadium;

std::vector<unsigned char> stadiumWave(StadiumCue cue, int volume, DWORD duration) {
    constexpr int rate = 16000;
    const int count = rate * duration / 1000;
    std::vector<unsigned char> wav;
    wav.reserve(44+count*2);
    const auto word = [&](unsigned n) {
        wav.push_back(static_cast<unsigned char>(n));
        wav.push_back(static_cast<unsigned char>(n>>8));
    };
    const auto number = [&](unsigned n) {word(n); word(n>>16);};
    const auto tag = [&](const char* text) {wav.insert(wav.end(),text,text+4);};
    tag("RIFF"); number(36+count*2); tag("WAVE"); tag("fmt "); number(16);
    word(1); word(1); number(rate); number(2*rate); word(2); word(16);
    tag("data"); number(count*2);
    // Ruido de tribuna filtrado y pulsos de canto sin usar el azar del partido.
    unsigned seed = 23571;
    double low = 0., mid = 0., tone = 0.;
    constexpr double tau = 6.283185307179586;
    for (int i=0; i<count; ++i) {
        const double t = double(i)/rate;
        seed = 1664525u*seed+1013904223u;
        const double noise = double(seed>>16)/32768.0-1;
        low += .032*(noise-low);
        mid += .27*(noise-mid);
        const double beat = .5+.5*std::sin(tau*.75*t);
        double sound = (mid-low)*(.16+.05*beat) + low*.14;
        if (cue == StadiumCue::Goal || cue == StadiumCue::Chance) {
            const double peak = cue == StadiumCue::Goal ? 1.0 : .53;
            const double swell = peak*std::min(1.,t*12.)*std::exp(-t*.78);
            sound += swell*(mid*1.1+.12*std::sin(tau*347*t+4*low)+.08*std::sin(tau*261*t+6*low));
        } else if (cue == StadiumCue::Whistle && (t < .16 || (t > .24 && t < .55))) {
            tone += tau*(2300+65*std::sin(tau*24*t)+50*noise)/rate;
            const double edge = t<.16 ? .16-t : std::min(t-.24,.55-t);
            sound += std::min(1.,edge*90.)*(.155*std::sin(tone)+.07*std::sin(1.07*tone));
        } else {
            sound += .018*beat*(std::sin(tau*167*t+6*low)+std::sin(tau*199*t+4*low));
        }
        const double fade = std::min(1.,std::min(i,count-i)/240.);
        word(static_cast<int>(std::clamp(sound*fade*volume*280.,-32760.,32760.)));
    }
    return wav;
}
}

void stopStadiumAudio() {
    if (stadium.playing) PlaySoundW(nullptr,nullptr,0);
    stadium = {};
}

void syncStadiumAudio(const AppState& state, StadiumCue cue, int key) {
    const auto& match = state.matchCenter;
    const int volume = game_settings::clampVolume(state.settings.volume);
    const bool muted = !volume || match.controls.muted || !match.live;
    if (muted && stadium.playing) {
        PlaySoundW(nullptr,nullptr,0);
        stadium.playing = false;
        stadium.duration = 0;
    }
    const auto now = GetTickCount();
    if (cue != StadiumCue::Crowd) {
        auto& previous = stadium.last[static_cast<size_t>(cue)];
        if (previous == key) return;
        previous = key;
    } else if ((stadium.playing && !stadium.duration) ||
               (stadium.duration && now-stadium.started < stadium.duration)) return;
    if (muted) return;
    if (stadium.playing) PlaySoundW(nullptr,nullptr,0);
    const bool loop = cue == StadiumCue::Crowd;
    stadium.duration = loop ? 0 : cue == StadiumCue::Whistle ? 680 : cue == StadiumCue::Goal ? 2200 : 950;
    stadium.wave = stadiumWave(cue,volume,loop ? 4000 : stadium.duration);
    stadium.started = now;
    stadium.playing = PlaySoundW(reinterpret_cast<LPCWSTR>(stadium.wave.data()),nullptr,
        SND_MEMORY | SND_ASYNC | SND_NODEFAULT | (loop ? SND_LOOP : 0)) != FALSE;
    if (!stadium.playing) stadium.duration = 2000;
}

void shutdownMenuMusic(AppState& state) {
    stopStadiumAudio();
    stopMenuMusic(state);
    closeMenuMusicDevice(state);
}

}  // namespace gui_win32

#endif
