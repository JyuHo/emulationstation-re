#include "utils/Uri.h"
#include "scrapers/ScreenScraper.h"
#include "scrapers/ScreenScraperPlatformMap.h"
#include "scrapers/ScraperKeys.h"

#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"
#include "FileData.h"
#include "Log.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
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

bool ScreenScraperRequest::process(const std::string& response, std::vector<ScraperSearchResult>& results)
{
	if (response.empty())
		return false;

	if (response.find("<html") == 0)
	{
		setError(Utils::String::removeHtmlTags(response));
		return false;
	}

	Utils::Xml::Document doc;
	std::string error;
	const bool isParsed = doc.parse(response, error);

	if (!isParsed)
	{
		std::stringstream ss;
		ss << "ScreenScraperRequest - Error parsing XML." << std::endl
		   << error;
		std::string err = ss.str();
		// setError(err); Don't consider it an error -> Request is a success. Simply : Game is not found
		LOG(LogWarning) << err;

		if (Utils::String::toLower(response).find("maximum threads per minute reached") != std::string::npos)
			return false;

		return true;
	}

	processGame(doc, results);
	return true;
}

Utils::Xml::Node ScreenScraperRequest::findMedia(const Utils::Xml::Node& media_list, const std::vector<std::string>& mediaNames, const std::string& language, const std::string& region)
{
	for (const std::string& media : mediaNames)
		if (auto art = findMedia(media_list, media, language, region))
			return art;

	return {};
}

Utils::Xml::Node ScreenScraperRequest::findMedia(const Utils::Xml::Node& media_list, const std::string& mediaName, const std::string& language, const std::string& region)
{
	// The media have the form <media type="..." region="..." format="...">
	auto results = media_list.children("media");
	std::erase_if(results, [&mediaName](const auto& media)
	    { return !media.hasAttribute("type") || media.attribute("type") != mediaName; });

	// Region fallback: WOR(LD), US, CUS(TOM?), JP, EU
	for (const auto& _region : std::vector<std::string>{ language, region, "wor", "us", "eu", "jp", "ss", "cus", "" })
		for (const auto& node : results)
			if (node.attribute("region") == _region)
				return node;

	return {};
}

std::vector<std::string> ScreenScraperRequest::getRipList(const std::string& imageSource)
{
	if (imageSource == "ss")
		return { "ss", "sstitle" };
	if (imageSource == "sstitle")
		return { "sstitle", "ss" };
	if (imageSource == "mixrbv1" || imageSource == "mixrbv")
		return { "mixrbv1", "mixrbv2" };
	if (imageSource == "mixrbv2")
		return { "mixrbv2", "mixrbv1" };
	if (imageSource == "box-2D")
		return { "box-2D", "box-3D" };
	if (imageSource == "box-3D")
		return { "box-3D", "box-2D" };
	if (imageSource == "wheel")
		return { "wheel", "wheel-hd", "wheel-steel", "wheel-carbon", "screenmarqueesmall", "screenmarquee" };
	if (imageSource == "wheel-hd")
		return { "wheel-hd", "wheel", "wheel-steel", "wheel-carbon", "screenmarqueesmall", "screenmarquee" };
	if (imageSource == "marquee")
		return { "screenmarqueesmall", "screenmarquee", "wheel", "wheel-hd", "wheel-steel", "wheel-carbon" };
	if (imageSource == "video")
		return { "video-normalized", "video" };

	// if (imageSource == "box-2D-back")
	//	return{ "box-2D-back" };

	return { imageSource };
}

#endif
