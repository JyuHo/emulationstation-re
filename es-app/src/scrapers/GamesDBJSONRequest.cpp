#include "scrapers/GamesDBJSONScraper.h"

#ifdef GAMESDB_APIKEY

#include "scrapers/GamesDBJSONContext.h"
#include "scrapers/GamesDBResult.h"

#include "Log.h"
#include "MetaData.h"
#include "es_rust.h"
#include "utils/RustText.h"

namespace
{
	void addDependencyEntry(void* out, EsText id, EsText url) noexcept
	{
		static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->emplace_back(Utils::RustText::text(id), Utils::RustText::text(url));
	}
}   // namespace

// The game list response only carries game ids; queue one images request per
// game so process() can resolve the artwork from the dependency response.
void TheGamesDBJSONRequest::preProcess(const std::string& response)
{
	// A malformed or empty page simply produces no dependencies.
	std::vector<std::pair<std::string, std::string>> dependencies;
	es_games_db_dependencies(Utils::RustText::view(response), Utils::RustText::view(gamesDBResources().getApiKey()), &dependencies, addDependencyEntry);
	for (const auto& [id, url] : dependencies)
		addDependency(id, url);
}

// Parse one page of game results. The boxart include is required alongside the
// games, so a response without it is treated as an empty page.
//
// Process should return false only when we reached a maximum scrap by minute, to retry
bool TheGamesDBJSONRequest::process(const std::string& response, std::vector<ScraperSearchResult>& results)
{
	std::string error;
	switch (GamesDB::checkGames(response, error))
	{
	case GamesDB::Answer::Right:
		break;

	// A parse error is not retried; only the per-minute quota is.
	case GamesDB::Answer::Unreadable:
		error = "TheGamesDBJSONRequest - Error parsing JSON. \n\t" + error;
		setError(error);
		LOG(LogError) << error;
		return true;

	case GamesDB::Answer::NoGames:
		LOG(LogWarning) << "TheGamesDBJSONRequest - Response had no game data.\n";
		return true;

	case GamesDB::Answer::NoCovers:
		LOG(LogWarning) << "TheGamesDBJSONRequest - Response had no usable boxart data.\n";
		return true;
	}

	gamesDBResources().ensureResources();

	for (const GamesDB::Game& game : GamesDB::parseGames(response, gamesDBResources().names))
	{
		GamesDB::Medias medias;
		if (!game.boxart.empty())
			medias["boxart"] = game.boxart;

		GamesDB::parseImages(getDependencyResponse(std::to_string(game.id)), game.id, medias);
		GamesDB::addResult(game, medias, results);
	}

	return true;
}

#endif
