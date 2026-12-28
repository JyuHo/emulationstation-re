#pragma once

#include "updates/SelfUpdater.h"

#include <string>

// The updates of Windows: they only work when the Windows installer installed ES (platform()).
std::string updatePlatform();
bool updateCanInstall(const std::string& platform);
SelfUpdater::Result installUpdate(const SelfUpdater::Progress& progress);
