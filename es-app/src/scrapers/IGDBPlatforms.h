#pragma once

#include "PlatformId.h"

#include <map>
#include <string>

// EmulationStation platform to IGDB platform identifiers, separated by commas.
const std::map<PlatformIds::PlatformId, std::string>& igdbPlatformIds();
