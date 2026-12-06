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

void ScreenScraperRequest::processFamilies(pugi::xml_node game, const std::string& language, ScraperSearchResult& result)
{
	if (game.child("familles"))
	{
		std::string family;
		for (pugi::xml_node node : game.child("familles").children("famille"))
		{
			if (strcmp(node.attribute("principale").value(), "1") == 0 && strcmp(node.attribute("langue").value(), language.c_str()) == 0)
			{
				family = node.text().get();
				break;
			}
		}

		if (family.empty())
		{
			for (pugi::xml_node node : game.child("familles").children("famille"))
			{
				if (strcmp(node.attribute("principale").value(), "1") == 0 && strcmp(node.attribute("langue").value(), "en") == 0)
				{
					family = node.text().get();
					break;
				}
			}
		}

		if (family.empty())
		{
			for (pugi::xml_node node : game.child("familles").children("famille"))
			{
				family = node.text().get();
				break;
			}
		}

		if (!family.empty())
			result.mdl.set(MetaDataId::Family, family);
	}
}

#endif
