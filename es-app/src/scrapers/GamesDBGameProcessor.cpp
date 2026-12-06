#include "scrapers/GamesDBGameProcessorInternal.h"
#include "scrapers/GamesDBJSONScraper.h"

#ifdef GAMESDB_APIKEY

#include "MetaData.h"

namespace GamesDBJSON
{
	void processGame(const rapidjson::Value& game, const rapidjson::Value& boxart,
	    std::vector<ScraperSearchResult>& results, const TheGamesDBJSONRequest& request)
	{
		std::string baseImageUrlThumb = getStringOrThrow(boxart["base_url"], "thumb");

		ScraperSearchResult result("TheGamesDB");
		applyGameMetadata(game, result);

		std::string id = std::to_string(getIntOrThrow(game, "id"));
		GamesDBMedias medias;
		collectGameImages(boxart, id, baseImageUrlThumb, request, medias);
		applyGameMediaUrls(result, medias);

		if (result.mdl.get(MetaDataId::Desc).empty() && result.urls.size() == 0)
			return;

		results.push_back(result);
	}
}   // namespace GamesDBJSON

#endif
