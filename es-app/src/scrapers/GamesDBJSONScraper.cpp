#include "scrapers/GamesDBJSONScraper.h"

#ifdef GAMESDB_APIKEY

#include "scrapers/GamesDBJSONContext.h"
#include "scrapers/GamesDBPlatformMap.h"

#include "HttpReq.h"
#include "Log.h"
#include "PlatformId.h"
#include "SystemData.h"

using namespace PlatformIds;

const std::set<Scraper::ScraperMediaSource>& TheGamesDBScraper::getSupportedMedias()
{
	static std::set<ScraperMediaSource> mdds = {
		ScraperMediaSource::Screenshot,
		ScraperMediaSource::Box2d,
		ScraperMediaSource::Wheel,
		ScraperMediaSource::FanArt,
		ScraperMediaSource::TitleShot
	};

	return mdds;
}

bool TheGamesDBScraper::isSupportedPlatform(SystemData* system)
{
	auto& platforms = system->getPlatformIds();

	for (auto platform : platforms)
		if (gamesDBPlatformMap().find(platform) != gamesDBPlatformMap().cend())
			return true;

	return false;
}

void TheGamesDBScraper::generateRequests(const ScraperSearchParams& params,
    std::queue<std::unique_ptr<ScraperRequest>>& requests, std::vector<ScraperSearchResult>& results)
{
	gamesDBResources().prepare();
	std::string path = "https://api.thegamesdb.net/v1";
	bool usingGameID = false;
	const std::string apiKey = std::string("apikey=") + gamesDBResources().getApiKey();
	std::string cleanName = params.nameOverride;

	if (!cleanName.empty() && cleanName.substr(0, 3) == "id:")
	{
		std::string gameID = cleanName.substr(3);
		path += "/Games/ByGameID?" + apiKey +
		    "&fields=players,publishers,genres,overview,last_updated,rating,"
		    "platform,coop,youtube,os,processor,ram,hdd,video,sound,alternates&"
		    "include=boxart&id=" +
		    HttpReq::urlEncode(gameID);
		usingGameID = true;
	}
	else
	{
		if (cleanName.empty())
			cleanName = params.game->getCleanName();

		path += "/Games/ByGameName?" + apiKey +
		    "&fields=players,publishers,genres,overview,last_updated,rating,"
		    "platform,coop,youtube,os,processor,ram,hdd,video,sound,alternates&"
		    "include=boxart&name=" +
		    HttpReq::urlEncode(cleanName);
	}

	if (usingGameID)
	{
		// if we have the ID already, we don't need the GetGameList request
		requests.push(std::unique_ptr<ScraperRequest>(new TheGamesDBJSONRequest(results, path, params.isManualScrape)));
	}
	else
	{
		std::string platformQueryParam;
		auto& platforms = params.system->getPlatformIds();
		if (!platforms.empty())
		{
			bool first = true;
			platformQueryParam += "&filter%5Bplatform%5D=";
			for (auto platformIt = platforms.cbegin(); platformIt != platforms.cend(); platformIt++)
			{
				auto mapIt = gamesDBPlatformMap().find(*platformIt);
				if (mapIt != gamesDBPlatformMap().cend())
				{
					if (!first)
						platformQueryParam += ",";

					platformQueryParam += HttpReq::urlEncode(mapIt->second);
					first = false;
				}
				else
				{
					LOG(LogWarning) << "TheGamesDB scraper warning - no support for platform "
					                << getPlatformName(*platformIt);
				}
			}
			path += platformQueryParam;
		}

		requests.push(std::unique_ptr<ScraperRequest>(new TheGamesDBJSONRequest(requests, results, path, params.isManualScrape)));
	}
}

#endif
