#include "scrapers/GamesDBGameProcessorInternal.h"

#ifdef GAMESDB_APIKEY

#include "MetaData.h"
#include "Settings.h"

namespace GamesDBJSON
{
	void applyGameMediaUrls(ScraperSearchResult& result, const GamesDBMedias& medias)
	{
		auto art = findMedia(medias, Settings::getInstance()->getString("ScrapperImageSrc"));
		if (!art.empty())
			result.urls[MetaDataId::Image] = ScraperSearchItem(art);

		if (!Settings::getInstance()->getString("ScrapperThumbSrc").empty() && Settings::getInstance()->getString("ScrapperThumbSrc") != Settings::getInstance()->getString("ScrapperImageSrc"))
		{
			auto art = findMedia(medias, Settings::getInstance()->getString("ScrapperThumbSrc"));
			if (!art.empty())
				result.urls[MetaDataId::Thumbnail] = ScraperSearchItem(art);
		}

		if (!Settings::getInstance()->getString("ScrapperLogoSrc").empty())
		{
			auto art = findMedia(medias, Settings::getInstance()->getString("ScrapperLogoSrc"));
			if (!art.empty())
				result.urls[MetaDataId::Marquee] = ScraperSearchItem(art);
		}

		if (Settings::getInstance()->getBool("ScrapeTitleShot"))
		{
			auto art = findMedia(medias, "sstitle");
			if (!art.empty())
				result.urls[MetaDataId::TitleShot] = ScraperSearchItem(art);
		}

		if (Settings::getInstance()->getBool("ScrapeFanart"))
		{
			auto art = findMedia(medias, "fanart");
			if (!art.empty())
				result.urls[MetaDataId::FanArt] = ScraperSearchItem(art);
		}

		if (Settings::getInstance()->getBool("ScrapeBoxBack"))
		{
			auto art = findMedia(medias, "box-2D-back");
			if (!art.empty())
				result.urls[MetaDataId::BoxBack] = ScraperSearchItem(art);
		}
	}
}   // namespace GamesDBJSON

#endif
