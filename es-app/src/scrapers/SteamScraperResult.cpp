#include "scrapers/SteamScraperHost.h"

#include "Genres.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void addSteamField(void* out, uint8_t id, EsText value) noexcept
	{
		static_cast<ScraperSearchResult*>(out)->mdl.set(static_cast<MetaDataId>(id), text(value));
	}

	void addSteamVideo(void* out, uint8_t id, EsText url, EsText format) noexcept
	{
		ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
		result.urls[static_cast<MetaDataId>(id)] = ScraperSearchItem(text(url), text(format));
	}
}   // namespace

ScraperSearchResult SteamScraperHost::steamResult(const SteamStore::Game& game)
{
	auto settings = Settings::getInstance();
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
	es_steam_result_fields(&values, settings->getBool("ScrapeRatings"), Genres::names(), &result, addSteamField);
	SteamScraperCommon::addArtwork(result, { game.screenshot, game.box, game.logo, game.fanart });
	es_steam_result_video(view(game.video), settings->getBool("ScrapeVideos"), &result, addSteamVideo);
	return result;
}
