// Response of the HfsDB API: the games are parsed one by one, and an error on one game does not
// discard the others. An arcade search by description stops at the first result.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBScraper.h"
#include "scrapers/HfsDBInternal.h"

#include "Log.h"

#include <rapidjson/document.h>
#include <rapidjson/error/en.h>

#include <string>
#include <vector>

using namespace rapidjson;

// Process should return false only when we reached a maximum scrap by minute, to retry
// A response without results is not an error: the search found nothing and the caller moves on to
// the next URL. Parse errors and invalid shapes are logged and still return true, so one bad
// platform answer does not stop the whole scrape.
bool HfsDBRequest::process(const std::string& response, std::vector<ScraperSearchResult>& results)
{
	Document doc;
	doc.Parse(response.c_str());

	if (doc.HasParseError())
	{
		std::string err = std::string("HfsDBRequest - Error parsing JSON. \n\t") + GetParseError_En(doc.GetParseError());
		setError(err);
		LOG(LogError) << err;
		return true;
	}

	if (!doc.IsObject() || !doc.HasMember("count") || !doc["count"].IsInt() || doc["count"].GetInt() <= 0)
	{
		std::string warn = "HfsDBRequest - Response had no game data.\n";
		LOG(LogWarning) << warn;
		return true;
	}

	if (!doc.HasMember("results") || !doc["results"].IsArray())
	{
		std::string warn = "HfsDBRequest - Response results is not an array.\n";
		LOG(LogWarning) << warn;
		return true;
	}

	const Value& games = doc["results"];

	for (int i = 0; i < (int)games.Size(); ++i)
	{
		auto& v = games[i];
		if (!v.IsObject())
			continue;

		try
		{
			HfsDBDetail::processGame(v, results, mIsArcade);

			if (mUrl.find("medias__description=") != std::string::npos)
				break;
		}
		catch (std::runtime_error& e)
		{
			LOG(LogError) << "Error while processing game: " << e.what();
		}
	}

	return true;
}

#endif
