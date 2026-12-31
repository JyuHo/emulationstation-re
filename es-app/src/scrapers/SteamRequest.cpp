// Requests of the Steam scraper. SteamStoreData reads the answers, the host turns them into results.
#include "scrapers/SteamRequest.h"

#include "Settings.h"
#include "LocaleES.h"
#include "scrapers/SteamScraperHost.h"
#include "es_rust.h"
#include "utils/RustText.h"

namespace
{
	const std::string ITEMS = "items";

	std::string itemsUrl(const std::vector<uint32_t>& appIds)
	{
		std::string url;
		es_steam_items_url({ appIds.data(), appIds.size() }, Utils::RustText::view(EsLocale::language()), &url, Utils::RustText::append);
		return url;
	}

	// The search is in English, the language of most file names. The results are localized afterwards.
	std::string searchUrl(const std::string& title)
	{
		std::string url;
		es_steam_search_url(Utils::RustText::view(title), &url, Utils::RustText::append);
		return url;
	}

	void addId(void* out, uint32_t id) noexcept
	{
		static_cast<std::vector<uint32_t>*>(out)->push_back(id);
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
	std::vector<uint32_t> ids;
	std::string url;
	const uint8_t result = es_steam_search_dependencies(Utils::RustText::view(response), Utils::RustText::view(mTitle), mIsManualScrape, Utils::RustText::view(EsLocale::language()), &ids, addId, &url, Utils::RustText::append);
	if (result == 0)
		return;

	mAppIds = std::move(ids);
	if (result == 2)
		addDependency(ITEMS, url);
}

bool SteamRequest::process(const std::string& response, std::vector<ScraperSearchResult>& /*results*/)
{
	std::string dependency;
	const std::string* answer = &response;
	if (es_steam_uses_items_dependency(Utils::RustText::view(mTitle)))
	{
		dependency = getDependencyResponse(ITEMS);
		answer = &dependency;
	}
	mGames = SteamStore::parseItems(*answer, mAppIds);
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

	SteamScraperHost::requestStoreLookups(mArtwork, mGames);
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
	SteamScraperHost::addSteamResults(mArtwork, mGames, mResults);
}
