// The functions of the scrapers that the pages of ES call and that v4.0.0 did not have, or only in its headers

#include "scrapers/Scraper.h"
#include "scrapers/ThreadedScraper.h"

// It is virtual in v4.0.0: this is the one of the site
const std::set<Scraper::ScraperMediaSource>& Scraper::getSupportedMedias()
{
	return this->getSupportedMedias();
}

bool Scraper::isSupportedPlatform(SystemData* system)
{
	return this->isSupportedPlatform(system);
}

// They were only in the headers: this puts them in the program for the rest of ES
extern std::string (ScraperSearchParams::* const inHeaders)();
std::string (ScraperSearchParams::* const inHeaders)() = &ScraperSearchParams::getGameName;
extern std::string (MDResolveHandle::* const itemInHeaders)();
std::string (MDResolveHandle::* const itemInHeaders)() = &MDResolveHandle::getCurrentItem;
extern bool (*const isRunningInHeaders)();
bool (*const isRunningInHeaders)() = &ThreadedScraper::isRunning;

// ThreadedScraper::stopAndWait, that only the end of ES calls
void stopAndWait() __asm__("_ZN15ThreadedScraper11stopAndWaitEv");
void stopAndWait()
{
	ThreadedScraper::stop();
}
