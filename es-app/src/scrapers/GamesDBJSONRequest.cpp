#include "scrapers/GamesDBJSONScraper.h"

#ifdef GAMESDB_APIKEY

#include "scrapers/GamesDBJSONContext.h"
#include "scrapers/GamesDBJSONHelpers.h"

#include "Log.h"
#include <rapidjson/document.h>
#include <rapidjson/error/en.h>

using namespace rapidjson;

// The game list response only carries game ids; queue one images request per
// game so processGame() can resolve the artwork from the dependency response.
void TheGamesDBJSONRequest::preProcess(const std::string& response)
{
	Document doc;
	doc.Parse(response.c_str());

	// A malformed or empty page simply produces no dependencies.
	if (doc.HasParseError() || !doc.HasMember("data") || !doc["data"].HasMember("games") || !doc["data"]["games"].IsArray())
		return;

	const Value& games = doc["data"]["games"];

	for (int i = 0; i < (int)games.Size(); ++i)
	{
		auto& game = games[i];
		if (!game.HasMember("id") || !game["id"].IsInt())
			continue;

		std::string id = std::to_string(game["id"].GetInt());
		std::string url = "https://api.thegamesdb.net/v1/Games/Images?apikey=";
		url += gamesDBResources().getApiKey();
		url += "&games_id=";
		url += id;
		mDependencyQueue.push(std::pair<std::string, std::string>(id, url));
	}
}

// Parse one page of game results. The boxart include is required alongside the
// games, so a response without it is treated as an empty page. Processing one
// game never aborts the page: a malformed game is logged and skipped.
//
// Process should return false only when we reached a maximum scrap by minute, to retry
bool TheGamesDBJSONRequest::process(const std::string& response, std::vector<ScraperSearchResult>& results)
{
	Document doc;
	doc.Parse(response.c_str());

	// A parse error is not retried; only the per-minute quota is.
	if (doc.HasParseError())
	{
		std::string err =
		    std::string("TheGamesDBJSONRequest - Error parsing JSON. \n\t") + GetParseError_En(doc.GetParseError());
		setError(err);
		LOG(LogError) << err;
		return true;
	}

	if (!doc.HasMember("data") || !doc["data"].HasMember("games") || !doc["data"]["games"].IsArray())
	{
		std::string warn = "TheGamesDBJSONRequest - Response had no game data.\n";
		LOG(LogWarning) << warn;
		return true;
	}
	const Value& games = doc["data"]["games"];

	if (!doc.HasMember("include") || !doc["include"].HasMember("boxart"))
	{
		std::string warn = "TheGamesDBJSONRequest - Response had no include boxart data.\n";
		LOG(LogWarning) << warn;
		return true;
	}

	const Value& boxart = doc["include"]["boxart"];

	if (!boxart.HasMember("base_url") || !boxart.HasMember("data") || !boxart.IsObject())
	{
		std::string warn = "TheGamesDBJSONRequest - Response include had no usable boxart data.\n";
		LOG(LogWarning) << warn;
		return true;
	}

	gamesDBResources().ensureResources();

	for (int i = 0; i < (int)games.Size(); ++i)
	{
		auto& v = games[i];

		try
		{
			GamesDBJSON::processGame(v, boxart, results, *this);
		}
		catch (std::runtime_error& e)
		{
			LOG(LogError) << "Error while processing game: " << e.what();
		}
	}

	return true;
}

#endif
