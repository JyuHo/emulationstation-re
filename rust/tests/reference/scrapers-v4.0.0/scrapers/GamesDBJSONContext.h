#pragma once

#include "scrapers/GamesDBJSONScraperResources.h"

#ifdef GAMESDB_APIKEY

// Shared GamesDB resource table (API key and the developer/publisher/genre
// maps). The helpers and request objects all use the same instance.
TheGamesDBJSONRequestResources& gamesDBResources();

#endif
