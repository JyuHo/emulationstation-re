// Result of the HfsDB scraper for one game, filtered for arcade systems whose result must belong to
// the exact system. Rust builds the fields and medias: rust/es-utils/src/hfs_db.rs.
#include "es_rust.h"
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBInternal.h"
#include "scrapers/ScraperDate.h"

#include "Settings.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void addField(void* out, uint8_t id, EsText value) noexcept
	{
		static_cast<ScraperSearchResult*>(out)->mdl.set(static_cast<MetaDataId>(id), text(value));
	}

	void addMedia(void* out, uint8_t id, EsText url, EsText format) noexcept
	{
		ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
		result.urls[static_cast<MetaDataId>(id)] = ScraperSearchItem(text(url), text(format));
	}
}   // namespace

void HfsDBDetail::processGame(const HfsDB::Game& game, std::vector<ScraperSearchResult>& results, bool arcadeGame)
{
	auto settings = Settings::getInstance();
	const std::string imageSource = settings->getString("ScrapperImageSrc");
	const std::string thumbSource = settings->getString("ScrapperThumbSrc");
	const std::string logoSource = settings->getString("ScrapperLogoSrc");
	const EsHfsDbMediaSettings choices = {
		view(imageSource),
		view(thumbSource),
		view(logoSource),
		settings->getBool("ScrapeTitleShot"),
		settings->getBool("ScrapeVideos"),
		settings->getBool("ScrapeManual"),
		settings->getBool("ScrapeFanart"),
		settings->getBool("ScrapeBoxBack"),
	};

	EsHfsDbGame values{};
	values.system = game.system;
	values.name = view(game.name);
	values.description = view(game.description);
	values.developer = view(game.developer);
	values.publisher = view(game.publisher);
	values.genre = view(game.genre);
	values.players = view(game.players);
	for (size_t i = 0; i < game.releaseDates.size(); ++i)
		values.releaseDates[i] = view(game.releaseDates[i]);
	for (size_t i = 0; i < game.medias.size(); ++i)
		values.medias[i] = view(game.medias[i]);

	ScraperSearchResult result("HfsDB");
	const EsScraperDateHost dateHost = scraperDateHost();
	if (!es_hfs_db_result(&values, arcadeGame, &choices, &dateHost, &result, addField, addMedia))
		return;

	results.push_back(result);
}

#endif
