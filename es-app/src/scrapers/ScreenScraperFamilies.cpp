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

void ScreenScraperRequest::processFamilies(const Utils::Xml::Node& game, const std::string& language, ScraperSearchResult& result)
{
	if (game.child("familles"))
	{
		std::string family;
		for (const auto& node : game.child("familles").children("famille"))
		{
			if (node.attribute("principale") == "1" && node.attribute("langue") == language)
			{
				family = node.text();
				break;
			}
		}

		if (family.empty())
		{
			for (const auto& node : game.child("familles").children("famille"))
			{
				if (node.attribute("principale") == "1" && node.attribute("langue") == "en")
				{
					family = node.text();
					break;
				}
			}
		}

		if (family.empty())
		{
			for (const auto& node : game.child("familles").children("famille"))
			{
				family = node.text();
				break;
			}
		}

		if (!family.empty())
			result.mdl.set(MetaDataId::Family, family);
	}
}

#endif
