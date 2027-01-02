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
	result.mdl.set(MetaDataId::Name, game.name);
	result.mdl.set(MetaDataId::Desc, game.description);
	if (!game.releaseDate.empty())
		result.mdl.set(MetaDataId::ReleaseDate, Utils::Time::DateTime(Utils::Time::stringToTime(game.releaseDate, "%Y-%m-%d")));

	result.mdl.set(MetaDataId::Developer, game.developer);
	result.mdl.set(MetaDataId::Publisher, game.publisher);
	if (!game.genre.empty())
	{
		result.mdl.set(MetaDataId::Genre, game.genre);
		Genres::convertGenreToGenreIds(&result.mdl);
	}

	result.mdl.set(MetaDataId::Players, game.players);
	result.mdl.set(MetaDataId::Rating, "-1");
	applyGameMediaUrls(result, medias);
	return result;
}
