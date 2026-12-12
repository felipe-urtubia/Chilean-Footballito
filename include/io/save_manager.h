#pragma once

#include "engine/models.h"

namespace save_manager {

bool saveCareer(Career& career);
bool loadCareer(Career& career);
bool recoverBackupCopy(const std::string& primaryPath,
                       const std::string& destinationDirectory,
                       std::string& recoveredPath);

}  // namespace save_manager
