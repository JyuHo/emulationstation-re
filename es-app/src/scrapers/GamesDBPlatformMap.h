#pragma once

#include "ApiKeys.h"
#include "PlatformId.h"

#include <map>
#include <string>

#ifdef GAMESDB_APIKEY

// EmulationStation platform to TheGamesDB platform identifier.
const std::map<PlatformIds::PlatformId, std::string>& gamesDBPlatformMap();

#endif
