#include "scrapers/Scraper.h"

#include <array>

namespace
{
	void addMedia(void* out, uint8_t media)
	{
		static_cast<std::set<Scraper::ScraperMediaSource>*>(out)->insert(static_cast<Scraper::ScraperMediaSource>(media));
	}
}   // namespace

const std::set<Scraper::ScraperMediaSource>& Scraper::getSupportedMedias()
{
	static const std::array<std::set<ScraperMediaSource>, 7> sets = []()
	{
		std::array<std::set<ScraperMediaSource>, 7> values;
		for (size_t i = 0; i < values.size(); ++i)
			es_scraper_supported_medias(static_cast<EsScraperKind>(i), &values[i], addMedia);
		return values;
	}();

	return sets[static_cast<size_t>(getScraperKind())];
}

bool Scraper::isMediaSupported(const Scraper::ScraperMediaSource& md)
{
	return es_scraper_supports_media(getScraperKind(), static_cast<uint8_t>(md));
}
