// SteamGridDB scraper: pictures only, for the games Steam does not have or whose store pictures are
// not the wanted ones.
#include "scrapers/SteamGridDBScraper.h"

#include "FileData.h"
#include "LocaleES.h"
#include "es_rust.h"
#include "scrapers/SteamScraperCommon.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <stdexcept>

using SteamGridDB::Kind;

namespace
{
	std::string gameUrl(uint32_t appId)
	{
		std::string url;
		es_steam_grid_game_url(appId, &url, Utils::RustText::append);
		return url;
	}

	std::string searchUrl(const std::string& title)
	{
		std::string url;
		es_steam_grid_search_url(Utils::RustText::view(title), &url, Utils::RustText::append);
		return url;
	}

	std::string appReference(uint32_t appId)
	{
		std::string reference;
		es_steam_grid_app_reference(appId, &reference, Utils::RustText::append);
		return reference;
	}
}   // namespace

const std::set<Scraper::ScraperMediaSource>& SteamGridDBScraper::getSupportedMedias()
{
	static const std::set<ScraperMediaSource> medias = {
		ScraperMediaSource::Box2d,
		ScraperMediaSource::Wheel,
		ScraperMediaSource::FanArt
	};

	return medias;
}

bool SteamGridDBScraper::isSupportedPlatform(SystemData* system)
{
	return SteamScraperCommon::isSupportedPlatform(system);
}

void SteamGridDBScraper::generateRequests(const ScraperSearchParams& params,
    std::queue<std::unique_ptr<ScraperRequest>>& requests,
    std::vector<ScraperSearchResult>& results)
{
	if (!SteamGridDBArtwork::isAvailable())
	{
		// a manual scrape asks every scraper: the ones without a key are only left out
		if (!params.isManualScrape)
			throw std::runtime_error(_("INVALID CREDENTIALS"));

		return;
	}

	HttpReqOptions options = SteamGridDBArtwork::requestOptions();
	const auto query = SteamScraperCommon::query(params);

	if (query.appId != 0)
		requests.push(std::make_unique<SteamGridDBRequest>(results, params, query.appId, &options));

	if (!query.title.empty())
		requests.push(std::make_unique<SteamGridDBRequest>(results, params, query.title, &options));
}

SteamGridDBRequest::SteamGridDBRequest(std::vector<ScraperSearchResult>& resultsWrite, const ScraperSearchParams& params, uint32_t appId, HttpReqOptions* options)
    : ScraperHttpRequest(resultsWrite, gameUrl(appId), options, params.isManualScrape),
      mParams(params),
      mAppReference(appReference(appId))
{
}

SteamGridDBRequest::SteamGridDBRequest(std::vector<ScraperSearchResult>& resultsWrite, const ScraperSearchParams& params, const std::string& title, HttpReqOptions* options)
    : ScraperHttpRequest(resultsWrite, searchUrl(title), options, params.isManualScrape),
      mParams(params),
      mTitle(title)
{
}

bool SteamGridDBRequest::process(const std::string& response, std::vector<ScraperSearchResult>& /*results*/)
{
	if (mAppReference.empty())
		mGames = SteamGridDB::parseSearch(response, mTitle, mParams.isManualScrape, es_steam_grid_search_count(mParams.isManualScrape));
	else
		mGames.push_back({ mAppReference, SteamGridDB::parseGameName(response) });

	for (size_t i = 0; i < mGames.size(); ++i)
		for (const Kind kind : { Kind::Box, Kind::Logo, Kind::FanArt })
			if (SteamGridDBArtwork::isWanted(kind))
				mArtwork.add(i, kind, mGames[i].reference);

	if (!mArtwork.isEmpty())
		setStatus(ASYNC_IN_PROGRESS);   // update() goes on with the pictures

	return !mGames.empty();
}

void SteamGridDBRequest::update()
{
	if (mArtwork.isEmpty())
	{
		ScraperHttpRequest::update();

		// the answer is JSON, not a text to show
		if (mStatus == ASYNC_ERROR && mErrorCode == HttpReq::REQ_401_FORBIDDEN)
			setError(mErrorCode, _("INVALID CREDENTIALS"));
	}
	else if (mStatus == ASYNC_IN_PROGRESS && mArtwork.update())
	{
		addResults();
		setStatus(ASYNC_DONE);
	}
}

void SteamGridDBRequest::addResults()
{
	const std::string currentName = mParams.game->getMetadata(MetaDataId::Name);
	const std::string keptName = Utils::RustText::text(es_steam_grid_kept_name(Utils::RustText::view(currentName), Utils::RustText::view(Utils::FileSystem::getStem(mParams.game->getPath()))));
	const bool hasName = !keptName.empty();

	for (size_t i = 0; i < mGames.size(); ++i)
	{
		SteamScraperCommon::Artwork artwork;
		mArtwork.apply(i, Kind::Box, artwork.box);
		mArtwork.apply(i, Kind::Logo, artwork.logo);
		mArtwork.apply(i, Kind::FanArt, artwork.fanart);

		// starts from the current metadata, so accepting the result keeps every text
		ScraperSearchResult result("SteamGridDB");
		result.mdl = mParams.game->getMetadata();
		if (!mGames[i].name.empty())
			result.mdl.set(MetaDataId::Name, mGames[i].name);

		if (hasName)
			result.keptName = currentName;

		SteamScraperCommon::addArtwork(result, artwork);
		if (result.hasMedia())
			mResults.push_back(result);
	}
}
