// The media types that HfsDB provides, and whether a system can be scraped.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBScraper.h"
#include "PlatformId.h"
#include "SystemData.h"

#include <set>

const std::set<Scraper::ScraperMediaSource>& HfsDBScraper::getSupportedMedias()
{
	static std::set<ScraperMediaSource> mdds = {
		ScraperMediaSource::Screenshot,
		ScraperMediaSource::Box2d,
		ScraperMediaSource::Box3d,
		ScraperMediaSource::Marquee,
		ScraperMediaSource::Wheel,
		ScraperMediaSource::TitleShot,
		ScraperMediaSource::Video,
		ScraperMediaSource::FanArt,
		ScraperMediaSource::Manual,
		ScraperMediaSource::BoxBack
	};

	return mdds;
}

bool HfsDBScraper::isSupportedPlatform(SystemData* system)
{
	return PlatformIds::isAnyPlatformKnown(PlatformIds::Service::HfsDB, system->getPlatformIds());
}

#endif
