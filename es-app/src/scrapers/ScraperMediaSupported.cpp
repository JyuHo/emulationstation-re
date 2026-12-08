#include "scrapers/Scraper.h"

#include "Log.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

bool Scraper::isMediaSupported(const Scraper::ScraperMediaSource& md)
{
	auto mdds = getSupportedMedias();
	return mdds.find(md) != mdds.cend();
}
