#include "utils/Uri.h"
#include "scrapers/ScreenScraper.h"
#include "scrapers/ScreenScraperPlatformMap.h"
#include "scrapers/ScraperKeys.h"

#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"
#include "FileData.h"
#include "Log.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
#include <pugixml/src/pugixml.hpp>
#include "SystemConf.h"
#include "LangParser.h"
#include "ApiSystem.h"
#include "Genres.h"

#include <algorithm>
#include <cstring>
#include <thread>

// bezel-16-9
// bezel-4-3

using namespace PlatformIds;

#if defined(SCREENSCRAPER_DEV_LOGIN)

void ScreenScraperRequest::processMedia(pugi::xml_node media_list, const std::string& language, const std::string& region, ScraperSearchResult& result)
{
	if (!media_list)
		return;

	std::string romlang = language;     // language used for media search
	std::string mediaRegion = region;   // region used for media search

	// ScraperRegion applies only to medias -> Import into romlang during findMedia(), as it's searched first
	std::string regionOverride = Settings::getInstance()->getString("ScraperRegion");   // user override
	if (!regionOverride.empty())
	{
		mediaRegion = romlang;      // swap language and region
		romlang = regionOverride;   // search override first
	}

	addMedia(result, media_list, MetaDataId::Image, Settings::getInstance()->getString("ScrapperImageSrc"), romlang, mediaRegion, "image");   // cover

	if (!Settings::getInstance()->getString("ScrapperThumbSrc").empty() && Settings::getInstance()->getString("ScrapperThumbSrc") != Settings::getInstance()->getString("ScrapperImageSrc"))
		addMedia(result, media_list, MetaDataId::Thumbnail, Settings::getInstance()->getString("ScrapperThumbSrc"), romlang, mediaRegion, "thumbnail");   // thumb

	if (!Settings::getInstance()->getString("ScrapperLogoSrc").empty())
		addMedia(result, media_list, MetaDataId::Marquee, Settings::getInstance()->getString("ScrapperLogoSrc"), romlang, mediaRegion, "logo");   // logo

	if (Settings::getInstance()->getBool("ScrapeVideos"))
		addMedia(result, media_list, MetaDataId::Video, "video", romlang, mediaRegion, "video");   // video
	if (Settings::getInstance()->getBool("ScrapeFanart"))
		addMedia(result, media_list, MetaDataId::FanArt, "fanart", romlang, mediaRegion, "fanart");   // fanart
	if (Settings::getInstance()->getBool("ScrapeBoxBack"))
		addMedia(result, media_list, MetaDataId::BoxBack, "box-2D-back", romlang, mediaRegion, "box back");   // box back
	if (Settings::getInstance()->getBool("ScrapeManual"))
		addMedia(result, media_list, MetaDataId::Manual, "manuel", romlang, mediaRegion, "manual");   // manual
	if (Settings::getInstance()->getBool("ScrapeMap"))
		addMedia(result, media_list, MetaDataId::Map, "maps", romlang, mediaRegion, "map");   // map
	if (Settings::getInstance()->getBool("ScrapeTitleShot"))
		addMedia(result, media_list, MetaDataId::TitleShot, "sstitle", romlang, mediaRegion, "titleshot");   // title shot
	if (Settings::getInstance()->getBool("ScrapeBezel"))
		addMedia(result, media_list, MetaDataId::Bezel, "bezel-16-9", romlang, mediaRegion, "bezel");   // bezel
}

void ScreenScraperRequest::addMedia(ScraperSearchResult& result, pugi::xml_node media_list, MetaDataId id, const std::string& source,
    const std::string& language, const std::string& region, const std::string& label)
{
	auto ripList = getRipList(source);
	if (ripList.empty())
		return;

	pugi::xml_node art = findMedia(media_list, ripList, language, region);
	if (!art)
	{
		LOG(LogDebug) << "Failed to find media XML node for " << label;
		return;
	}

	result.urls[id] = ScraperSearchItem(ensureUrl(art.text().get()), art.attribute("format") ? "." + std::string(art.attribute("format").value()) : "");
}

#endif
