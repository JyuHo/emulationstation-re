// Media of the HfsDB scraper: the addresses of the kinds that the settings enable.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBInternal.h"

#include "Settings.h"
#include "utils/FileSystemUtil.h"

using HfsDB::findMedia;

namespace HfsDBDetail
{
	void applyMediaUrls(const HfsDB::Game& game, ScraperSearchResult& result)
	{
		// Process medias

		auto art = findMedia(game, Settings::getInstance()->getString("ScrapperImageSrc"));
		if (!art.empty())
			result.urls[MetaDataId::Image] = ScraperSearchItem(art, Utils::FileSystem::getExtension(art));

		if (!Settings::getInstance()->getString("ScrapperThumbSrc").empty() && Settings::getInstance()->getString("ScrapperThumbSrc") != Settings::getInstance()->getString("ScrapperImageSrc"))
		{
			auto art = findMedia(game, Settings::getInstance()->getString("ScrapperThumbSrc"));
			if (!art.empty())
				result.urls[MetaDataId::Thumbnail] = ScraperSearchItem(art, Utils::FileSystem::getExtension(art));
		}

		if (!Settings::getInstance()->getString("ScrapperLogoSrc").empty())
		{
			auto art = findMedia(game, Settings::getInstance()->getString("ScrapperLogoSrc"));
			if (!art.empty())
				result.urls[MetaDataId::Marquee] = ScraperSearchItem(art, Utils::FileSystem::getExtension(art));
		}

		if (Settings::getInstance()->getBool("ScrapeTitleShot"))
		{
			auto art = findMedia(game, "sstitle");
			if (!art.empty())
				result.urls[MetaDataId::TitleShot] = ScraperSearchItem(art, Utils::FileSystem::getExtension(art));
		}

		if (Settings::getInstance()->getBool("ScrapeVideos"))
		{
			auto art = findMedia(game, "video");
			if (!art.empty())
				result.urls[MetaDataId::Video] = ScraperSearchItem(art);
		}

		if (Settings::getInstance()->getBool("ScrapeManual"))
		{
			auto art = findMedia(game, "manual");
			if (!art.empty())
				result.urls[MetaDataId::Manual] = ScraperSearchItem(art);
		}

		if (Settings::getInstance()->getBool("ScrapeFanart"))
		{
			auto art = findMedia(game, "fanart");
			if (!art.empty())
				result.urls[MetaDataId::FanArt] = ScraperSearchItem(art, Utils::FileSystem::getExtension(art));
		}

		if (Settings::getInstance()->getBool("ScrapeBoxBack"))
		{
			auto art = findMedia(game, "box-2D-back");
			if (!art.empty())
				result.urls[MetaDataId::BoxBack] = ScraperSearchItem(art);
		}
	}
}   // namespace HfsDBDetail

#endif
