#include "io/save_manager.h"

#include "io/save_serialization.h"
#include "ai/team_ai.h"
#include "io/footballito_save_container.h"
#include "utils/utils.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <system_error>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

namespace save_manager {

namespace {

string normalizeSavePath(const string& path) {
    return trim(path.empty() ? string("saves/career_save.txt") : path);
}

string resolveSavePath(const string& path) {
    const string normalized = normalizeSavePath(path);
    return resolveProjectPath(normalized);
}

string parentDirectory(const string& path) {
    const string filename = pathFilename(path);
    if (filename == path) return string();
    return path.substr(0, path.size() - filename.size());
}

}  // namespace

#ifdef _WIN32
wstring utf8ToWidePath(const string& text) {
    if (text.empty()) return wstring();
    int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (length <= 0) return wstring(text.begin(), text.end());
    wstring wide(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], length);
    if (!wide.empty() && wide.back() == L'\0') wide.pop_back();
    replace(wide.begin(), wide.end(), L'/', L'\\');
    return wide;
}
#endif

bool replaceFileAtomically(const string& sourcePath, const string& targetPath) {
    // FOOTBALLITO_SAFE_SAVE_1453D
    // Nunca borrar ni truncar el destino como alternativa a un fallo.
#ifdef _WIN32
    const wstring wideSource = utf8ToWidePath(sourcePath);
    const wstring wideTarget = utf8ToWidePath(targetPath);
    if (wideSource.empty() || wideTarget.empty()) return false;

    return MoveFileExW(
               wideSource.c_str(),
               wideTarget.c_str(),
               MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return std::rename(sourcePath.c_str(), targetPath.c_str()) == 0;
#endif
}

bool overwriteFromTempFile(const string& sourcePath, const string& targetPath) {
#ifdef _WIN32
    const wstring wideSource = utf8ToWidePath(sourcePath);
    const wstring wideTarget = utf8ToWidePath(targetPath);
    if (!wideSource.empty() && !wideTarget.empty()) {
        if (CopyFileW(wideSource.c_str(), wideTarget.c_str(), FALSE) != 0) return true;
    }
#endif

    ifstream source(sourcePath, ios::binary);
    if (!source.is_open()) return false;

    ofstream target(targetPath, ios::binary | ios::trunc);
    if (!target.is_open()) return false;

    target << source.rdbuf();
    return (source.good() || source.eof()) ? target.good() : false;
}

bool copyExistingFile(const string& sourcePath, const string& targetPath) {
    if (!pathExists(sourcePath)) return true;

    // Preparar el nuevo respaldo sin tocar el respaldo anterior.
    const string stagedBackupPath = targetPath + ".tmp";

    if (!overwriteFromTempFile(sourcePath, stagedBackupPath)) {
        std::remove(stagedBackupPath.c_str());
        return false;
    }

    if (!replaceFileAtomically(stagedBackupPath, targetPath)) {
        std::remove(stagedBackupPath.c_str());
        return false;
    }

    return true;
}

bool saveCareer(Career& career) {
    career.syncActiveHumanManager();
    career.saveFile = normalizeSavePath(career.saveFile);
    const string savePath = resolveSavePath(career.saveFile);
    const string saveFolder = parentDirectory(savePath);
    if (!saveFolder.empty() && !ensureDirectory(saveFolder)) return false;

    const string tempPath = savePath + ".tmp";
    const string backupPath = savePath + ".bak";

    ofstream file(tempPath, ios::binary | ios::trunc);
    if (!file.is_open()) return false;

    // FOOTBALLITO_SAVE_CONTAINER_V1_1454Q14H79_WRITE
    bool serialized = false;
    if (footballito_save_container::isContainerPath(career.saveFile)) {
        std::ostringstream payload;
        serialized = save_serialization::serializeCareer(payload, career);
        if (serialized) serialized = footballito_save_container::write(file, payload.str());
    } else {
        serialized = save_serialization::serializeCareer(file, career);
    }
    file.flush();
    const bool flushed = file.good();
    file.close();
    const bool closed = file.good();

    if (!serialized || !flushed || !closed) {
        std::remove(tempPath.c_str());
        return false;
    }

    // Si existe un save, el backup debe estar listo ANTES del reemplazo.
    if (pathExists(savePath) &&
        !copyExistingFile(savePath, backupPath)) {
        std::remove(tempPath.c_str());
        return false;
    }

    if (!replaceFileAtomically(tempPath, savePath)) {
        std::remove(tempPath.c_str());
        return false;
    }

    return true;
}

bool loadCareer(Career& career) {
    const string requestedSave = normalizeSavePath(career.saveFile);
    string resolvedSave = resolveSavePath(requestedSave);
    if (!pathExists(resolvedSave) && requestedSave == "saves/career_save.txt") {
        resolvedSave = resolveProjectPath("career_save.txt");
    }

    ifstream file(resolvedSave, ios::binary);
    if (!file.is_open()) return false;

    Career loadedCareer;
    loadedCareer.saveFile = requestedSave;
    // FOOTBALLITO_SAVE_CONTAINER_V1_1454Q14H79_READ
    // Detectar por cabecera, incluido un posible archivo .bak.
    std::string firstLine;
    if (!std::getline(file, firstLine)) return false;
    file.clear();
    file.seekg(0, std::ios::beg);
    if (firstLine.rfind("FOOTBALLITO", 0) == 0) {
        std::string payload;
        if (!footballito_save_container::read(file, payload)) return false;
        std::istringstream decoded(payload);
        if (!save_serialization::deserializeCareer(decoded, loadedCareer)) return false;
    } else {
        // Una extension nueva sin cabecera real nunca se acepta como .txt.
        if (footballito_save_container::isContainerPath(requestedSave)) return false;
        if (!save_serialization::deserializeCareer(file, loadedCareer)) return false;
    }

    const string controlledTeam = loadedCareer.myTeam ? loadedCareer.myTeam->name : "";
    career = std::move(loadedCareer);
    career.saveFile = requestedSave;
    const string fallbackDivision = career.activeDivision.empty() && !career.allTeams.empty()
                                        ? career.allTeams.front().division
                                        : career.activeDivision;
    career.applyActiveHumanManager();
    const string relinkDivision = career.activeDivision.empty() ? fallbackDivision : career.activeDivision;
    if (!relinkDivision.empty()) {
        career.setActiveDivision(relinkDivision);
    }
    career.myTeam = controlledTeam.empty() ? nullptr : career.findTeamByName(controlledTeam);
    career.syncActiveHumanManager();
    team_ai::initializeFormations(career);
    return true;
}

bool recoverBackupCopy(const string& primaryPath,
                       const string& destinationDirectory,
                       string& recoveredPath) {
    // FOOTBALLITO_RECOVERY_COPY_1453I
    // Validar el respaldo y crear una copia nueva sin reemplazar archivos.
    recoveredPath.clear();
    if (trim(primaryPath).empty() || trim(destinationDirectory).empty()) {
        return false;
    }

    const string original = normalizeSavePath(primaryPath);
    const string backupPath = resolveSavePath(original) + ".bak";
    if (!pathExists(backupPath)) return false;

    Career verifiedBackup;
    verifiedBackup.saveFile = original + ".bak";
    if (!loadCareer(verifiedBackup)) return false;

    const string destinationRoot = resolveProjectPath(destinationDirectory);
    if (!ensureDirectory(destinationRoot)) return false;

    string stem = pathFilename(original);
    const size_t extension = stem.find_last_of('.');
    if (extension != string::npos) stem.resize(extension);

    string safeStem;
    for (unsigned char ch : stem) {
        if ((ch >= 'a' && ch <= 'z') ||
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '_' || ch == '-') {
            safeStem.push_back(static_cast<char>(ch));
        } else {
            safeStem.push_back('_');
        }
    }

    if (safeStem.empty()) safeStem = "career";
    if (safeStem.size() > 55) safeStem.resize(55);

#ifdef _WIN32
    const wstring sourceWide = utf8ToWidePath(backupPath);
    if (sourceWide.empty()) return false;
#endif

    for (int index = 1; index <= 1000; ++index) {
        const string candidate = joinPath(
            destinationDirectory,
            safeStem + "_recuperada_" + to_string(index) +
            (footballito_save_container::isContainerPath(original) ? ".footballito" : ".txt"));
        const string target = resolveProjectPath(candidate);

        if (pathExists(target) ||
            pathExists(target + ".bak") ||
            pathExists(target + ".tmp")) {
            continue;
        }

#ifdef _WIN32
        const wstring targetWide = utf8ToWidePath(target);
        if (targetWide.empty()) return false;

        if (CopyFileW(sourceWide.c_str(), targetWide.c_str(), TRUE) != 0) {
            recoveredPath = candidate;
            return true;
        }

        const DWORD error = GetLastError();
        if (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS) {
            continue;
        }
        return false;
#else
        std::error_code error;
        if (std::filesystem::copy_file(
                backupPath, target,
                std::filesystem::copy_options::none, error)) {
            recoveredPath = candidate;
            return true;
        }
        if (error == std::errc::file_exists) continue;
        return false;
#endif
    }

    return false;
}

}  // namespace save_manager

bool Career::saveCareer() {
    return save_manager::saveCareer(*this);
}

bool Career::loadCareer() {
    return save_manager::loadCareer(*this);
}

