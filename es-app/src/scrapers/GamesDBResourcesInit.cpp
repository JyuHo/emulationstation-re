#include "scrapers/GamesDBJSONScraperResources.h"

#ifdef GAMESDB_APIKEY

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::text;

TheGamesDBJSONRequestResources::TheGamesDBJSONRequestResources()
{
	for (size_t i = 0; i < mResources.size(); ++i)
	{
		EsGamesDbResource resource;
		if (!es_games_db_resource(i, &resource))
			continue;

		mResources[i].kind = static_cast<GamesDB::Kind>(resource.kind);
		mResources[i].file = text(resource.file);
		mResources[i].endpoint = text(resource.endpoint);
	}
}

#endif
