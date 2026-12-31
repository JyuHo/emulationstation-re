#include "scrapers/GamesDBResult.h"
#include "scrapers/ScraperDate.h"

#include "Genres.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void addMedia(void* out, uint8_t id, EsText url) noexcept
	{
		ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
		result.urls[static_cast<MetaDataId>(id)] = ScraperSearchItem(text(url));
	}

	void addField(void* out, uint8_t id, EsText value) noexcept
	{
		static_cast<ScraperSearchResult*>(out)->mdl.set(static_cast<MetaDataId>(id), text(value));
	}

}   // namespace

void GamesDB::addResult(const Game& game, const Medias& medias, std::vector<ScraperSearchResult>& results)
{
	auto settings = Settings::getInstance();
	const std::string image = settings->getString("ScrapperImageSrc");
	const std::string thumb = settings->getString("ScrapperThumbSrc");
	const std::string logo = settings->getString("ScrapperLogoSrc");
	const EsGamesDbMediaSettings values = {
		view(image),
		view(thumb),
		view(logo),
		settings->getBool("ScrapeTitleShot"),
		settings->getBool("ScrapeFanart"),
		settings->getBool("ScrapeBoxBack"),
	};
	std::vector<EsGamesDbMedia> items;
	items.reserve(medias.size());
	for (const auto& [kind, url] : medias)
		items.push_back({ view(kind), view(url) });

	EsGamesDbGame gameValues = { game.id, view(game.name), view(game.description), view(game.releaseDate), view(game.developer), view(game.publisher), view(game.genre), view(game.players), view(game.boxart) };
	ScraperSearchResult result("TheGamesDB");
	const EsScraperDateHost dateHost = scraperDateHost();
	if (!es_games_db_result(&gameValues, items.data(), items.size(), &values, Genres::names(), &dateHost, &result, addField, addMedia))
		return;

	results.push_back(result);
}
