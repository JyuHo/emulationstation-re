// The media types that HfsDB provides, and whether a system can be scraped.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBScraper.h"
#include "PlatformId.h"
#include "SystemData.h"

#include <set>

bool HfsDBScraper::isSupportedPlatform(SystemData* system)
{
	return PlatformIds::isAnyPlatformKnown(PlatformIds::Service::HfsDB, system->getPlatformIds());
}

#endif
