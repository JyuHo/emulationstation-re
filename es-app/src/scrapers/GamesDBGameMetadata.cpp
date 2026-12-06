#include "scrapers/GamesDBGameProcessorInternal.h"

#ifdef GAMESDB_APIKEY

#include "Genres.h"
#include "MetaData.h"
#include "utils/TimeUtil.h"

namespace GamesDBJSON
{
	void applyGameMetadata(const rapidjson::Value& game, ScraperSearchResult& result)
	{
		result.mdl.set(MetaDataId::Name, getStringOrThrow(game, "game_title"));

		if (game.HasMember("overview") && game["overview"].IsString())
			result.mdl.set(MetaDataId::Desc, game["overview"].GetString());

		if (game.HasMember("release_date") && game["release_date"].IsString())
			result.mdl.set(MetaDataId::ReleaseDate, Utils::Time::DateTime(Utils::Time::stringToTime(game["release_date"].GetString(), "%Y-%m-%d")));

		if (game.HasMember("developers") && game["developers"].IsArray())
			result.mdl.set(MetaDataId::Developer, getDeveloperString(game["developers"]));

		if (game.HasMember("publishers") && game["publishers"].IsArray())
			result.mdl.set(MetaDataId::Publisher, getPublisherString(game["publishers"]));

		if (game.HasMember("genres") && game["genres"].IsArray())
		{
			result.mdl.set(MetaDataId::Genre, getGenreString(game["genres"]));
			Genres::convertGenreToGenreIds(&result.mdl);
		}

		if (game.HasMember("players") && game["players"].IsInt())
			result.mdl.set(MetaDataId::Players, std::to_string(game["players"].GetInt()));

		result.mdl.set(MetaDataId::Rating, "-1");
	}
}   // namespace GamesDBJSON

#endif
