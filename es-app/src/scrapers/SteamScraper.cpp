// Steam scraper: a launcher that names its app id is described directly, any other PC game is first
// searched by name.
#include "scrapers/SteamScraper.h"

#include "scrapers/SteamRequest.h"
#include "scrapers/SteamScraperCommon.h"
#include "es_rust.h"

const std::set<Scraper::ScraperMediaSource>& SteamScraper::getSupportedMedias()
{
	static const std::set<ScraperMediaSource> medias = {
		ScraperMediaSource::Screenshot,
		ScraperMediaSource::Box2d,
		ScraperMediaSource::Wheel,
		ScraperMediaSource::FanArt,
		ScraperMediaSource::Video,
		ScraperMediaSource::Ratings
	};

	return medias;
}

bool SteamScraper::isSupportedPlatform(SystemData* system)
{
	return SteamScraperCommon::isSupportedPlatform(system);
}

// The requests run in order until one gives a result, so the search by name is the fallback of an
// app id the store no longer knows.
void SteamScraper::generateRequests(const ScraperSearchParams& params,
    std::queue<std::unique_ptr<ScraperRequest>>& requests,
    std::vector<ScraperSearchResult>& results)
{
	HttpReqOptions options;
	const EsSteamRequestOptions rules = es_steam_request_options();
	options.verifySsl = rules.verifySsl;
	options.acceptCompressed = rules.acceptCompressed;

	const auto query = SteamScraperCommon::query(params);

	if (query.appId != 0)
		requests.push(std::make_unique<SteamRequest>(results, query.appId, &options));

	if (!query.title.empty())
		requests.push(std::make_unique<SteamRequest>(results, query.title, params.isManualScrape, &options));
}
