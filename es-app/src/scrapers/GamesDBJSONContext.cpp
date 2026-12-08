#include "scrapers/GamesDBJSONContext.h"

#ifdef GAMESDB_APIKEY

TheGamesDBJSONRequestResources& gamesDBResources()
{
	static TheGamesDBJSONRequestResources resources;
	return resources;
}

#endif
