#include "scrapers/GamesDBResult.h"

#include "Genres.h"
#include "MetaData.h"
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
		ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
		const MetaDataId field = static_cast<MetaDataId>(id);
		if (field == MetaDataId::ReleaseDate)
			result.mdl.set(field, Utils::Time::DateTime(Utils::Time::stringToTime(text(value), "%Y-%m-%d")));
		else
			result.mdl.set(field, text(value));
	}

	void applyGameMediaUrls(ScraperSearchResult& result, const GamesDB::Medias& medias)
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
		es_games_db_result_media(items.data(), items.size(), &values, &result, addMedia);
	}
}   // namespace

ScraperSearchResult GamesDB::toResult(const Game& game, const Medias& medias)
{
	ScraperSearchResult result("TheGamesDB");
	const EsGamesDbGame values = { game.id, view(game.name), view(game.description), view(game.releaseDate), view(game.developer), view(game.publisher), view(game.genre), view(game.players), view(game.boxart) };
	es_games_db_result_fields(&values, &result, addField);
	if (!game.genre.empty())
		Genres::convertGenreToGenreIds(&result.mdl);
	applyGameMediaUrls(result, medias);
	return result;
}
