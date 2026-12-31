#include "scrapers/GamesDBJSONScraper.h"

#ifdef GAMESDB_APIKEY

#include "scrapers/GamesDBJSONContext.h"

#include "Log.h"
#include "PlatformId.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/RustText.h"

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
	return PlatformIds::isAnyPlatformKnown(PlatformIds::Service::GamesDB, system->getPlatformIds());
}

void TheGamesDBScraper::generateRequests(const ScraperSearchParams& params,
    std::queue<std::unique_ptr<ScraperRequest>>& requests, std::vector<ScraperSearchResult>& results)
{
	gamesDBResources().prepare();

	const std::string apiKey = gamesDBResources().getApiKey();
	const std::string cleanName = params.nameOverride.empty() ? params.game->getCleanName() : "";

	const auto& platforms = params.system->getPlatformIds();
	std::vector<std::string> numbers;
	numbers.reserve(platforms.size());
	for (auto platformIt = platforms.cbegin(); platformIt != platforms.cend(); platformIt++)
		numbers.push_back(getPlatformNumbers(PlatformIds::Service::GamesDB, *platformIt));

	std::vector<EsText> platformNumbers;
	platformNumbers.reserve(numbers.size());
	for (const std::string& number : numbers)
		platformNumbers.push_back(Utils::RustText::view(number));

	std::string path;
	const EsTexts texts = { platformNumbers.data(), platformNumbers.size() };
	const bool usingGameID = es_games_db_search_request(Utils::RustText::view(apiKey), Utils::RustText::view(params.nameOverride), Utils::RustText::view(cleanName), texts, &path, Utils::RustText::append);

	if (!usingGameID)
	{
		auto platformIt = platforms.cbegin();
		for (const std::string& number : numbers)
		{
			if (number.empty())
				LOG(LogWarning) << "TheGamesDB scraper warning - no support for platform " << getPlatformName(*platformIt);
			++platformIt;
		}
	}

	if (usingGameID)
	{
		// if we have the ID already, we don't need the GetGameList request
		requests.push(std::unique_ptr<ScraperRequest>(new TheGamesDBJSONRequest(results, path, params.isManualScrape)));
	}
	else
		requests.push(std::unique_ptr<ScraperRequest>(new TheGamesDBJSONRequest(requests, results, path, params.isManualScrape)));
}
#endif
