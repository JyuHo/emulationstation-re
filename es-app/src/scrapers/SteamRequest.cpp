// Requests of the Steam scraper. SteamStoreData reads the answers, this file turns them into results.
#include "scrapers/SteamRequest.h"

#include "Genres.h"
#include "Settings.h"
#include "LocaleES.h"
#include "scrapers/SteamScraperCommon.h"
#include "es_rust.h"
#include "utils/RustText.h"

using SteamGridDB::Kind;

namespace
{
	const std::string ITEMS = "items";
	const size_t MAX_MANUAL_RESULTS = 8;

	std::string itemsUrl(const std::vector<uint32_t>& appIds)
	{
		const std::string language = SteamStore::languageFromLocale(EsLocale::language());
		return "https://api.steampowered.com/IStoreBrowseService/GetItems/v1/?input_json=" +
		    HttpReq::urlEncode(SteamStore::itemsRequest(appIds, language));
	}

	// The search is in English, the language of most file names. The results are localized afterwards.
	std::string searchUrl(const std::string& title)
	{
		return "https://store.steampowered.com/api/storesearch/?cc=US&l=english&term=" + HttpReq::urlEncode(title);
	}

	void addSteamField(void* out, uint8_t id, EsText value) noexcept
	{
		static_cast<ScraperSearchResult*>(out)->mdl.set(static_cast<MetaDataId>(id), Utils::RustText::text(value));
	}

	void addSteamVideo(void* out, uint8_t id, EsText url, EsText format) noexcept
	{
		ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
		result.urls[static_cast<MetaDataId>(id)] = ScraperSearchItem(Utils::RustText::text(url), Utils::RustText::text(format));
	}

	ScraperSearchResult toResult(const SteamStore::Game& game)
	{
		auto settings = Settings::getInstance();
		using Utils::RustText::view;
		const EsSteamGame values = {
			game.appId,
			game.rating,
			view(game.name),
			view(game.description),
			view(game.developer),
			view(game.publisher),
			view(game.genre),
			view(game.releaseDate),
			view(game.players),
			view(game.screenshot),
			view(game.box),
			view(game.logo),
			view(game.fanart),
			view(game.video),
		};

		ScraperSearchResult result("Steam");
		es_steam_result_fields(&values, settings->getBool("ScrapeRatings"), &result, addSteamField);
		if (!game.genre.empty())
			Genres::convertGenreToGenreIds(&result.mdl);

		SteamScraperCommon::addArtwork(result, { game.screenshot, game.box, game.logo, game.fanart });
		es_steam_result_video(view(game.video), settings->getBool("ScrapeVideos"), &result, addSteamVideo);
		return result;
	}
}   // namespace

SteamRequest::SteamRequest(std::vector<ScraperSearchResult>& resultsWrite, uint32_t appId, HttpReqOptions* options)
    : ScraperHttpRequest(resultsWrite, itemsUrl({ appId }), options, false), mAppIds{ appId }, mIsManualScrape(false)
{
}

SteamRequest::SteamRequest(std::vector<ScraperSearchResult>& resultsWrite, const std::string& title, bool isManualScrape, HttpReqOptions* options)
    : ScraperHttpRequest(resultsWrite, searchUrl(title), options, isManualScrape), mTitle(title), mIsManualScrape(isManualScrape)
{
}

void SteamRequest::preProcess(const std::string& response)
{
	if (mTitle.empty())
		return;

	mAppIds = SteamStore::parseSearch(response, mTitle, mIsManualScrape, mIsManualScrape ? MAX_MANUAL_RESULTS : 1);
	if (!mAppIds.empty())
		mDependencyQueue.push({ ITEMS, itemsUrl(mAppIds) });
}

bool SteamRequest::process(const std::string& response, std::vector<ScraperSearchResult>& /*results*/)
{
	mGames = SteamStore::parseItems(mTitle.empty() ? response : getDependencyResponse(ITEMS), mAppIds);
	askSteamGridDB();

	if (mArtwork.isEmpty())
		addResults();
	else
		setStatus(ASYNC_IN_PROGRESS);   // update() goes on with the pictures

	return !mGames.empty();
}

// With a key, SteamGridDB gives the pictures Steam does not have, or all of them if the user prefers.
void SteamRequest::askSteamGridDB()
{
	if (!SteamGridDBArtwork::isAvailable())
		return;

	const bool preferred = Settings::getInstance()->getBool("SteamGridDBPreferred");

	for (size_t i = 0; i < mGames.size(); ++i)
	{
		const SteamStore::Game& game = mGames[i];
		const std::string reference = "steam/" + std::to_string(game.appId);

		if (SteamGridDBArtwork::isWanted(Kind::Box) && (preferred || game.box.empty()))
			mArtwork.add(i, Kind::Box, reference);

		if (SteamGridDBArtwork::isWanted(Kind::FanArt) && (preferred || game.fanart.empty()))
			mArtwork.add(i, Kind::FanArt, reference);

		// the store does not tell whether the logo exists, so its address is tried first
		if (SteamGridDBArtwork::isWanted(Kind::Logo))
			mArtwork.add(i, Kind::Logo, reference, preferred ? "" : game.logo);
	}
}

void SteamRequest::update()
{
	if (mArtwork.isEmpty())
		ScraperHttpRequest::update();
	else if (mStatus == ASYNC_IN_PROGRESS && mArtwork.update())
	{
		addResults();
		setStatus(ASYNC_DONE);
	}
}

void SteamRequest::addResults()
{
	for (size_t i = 0; i < mGames.size(); ++i)
	{
		SteamStore::Game& game = mGames[i];
		mArtwork.apply(i, Kind::Box, game.box);
		mArtwork.apply(i, Kind::Logo, game.logo);
		mArtwork.apply(i, Kind::FanArt, game.fanart);
		mResults.push_back(toResult(game));
	}
}
