#pragma once

#include "ApiKeys.h"
#include "PlatformId.h"

#include <map>

#if defined(SCREENSCRAPER_DEV_LOGIN)

// EmulationStation platform to ScreenScraper system identifier.
const std::map<PlatformIds::PlatformId, unsigned short>& screenScraperPlatformMap();

#endif
