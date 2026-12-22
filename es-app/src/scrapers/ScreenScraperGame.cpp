#include "utils/Uri.h"
#include "scrapers/ScreenScraper.h"
#include "scrapers/ScreenScraperInternal.h"
#include "scrapers/ScreenScraperPlatformMap.h"
#include "scrapers/ScraperKeys.h"

#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"
#include "FileData.h"
#include "Log.h"
#include "MameNames.h"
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

// Arcade versions share a ScreenScraper name: append the suffix of the arcaderoms.xml name, "(World, rev 2)"
static void appendArcadeVersion(MetaDataList& mdl, const std::string& fileName)
{
	std::string fullName = MameNames::getInstance()->getRealName(Utils::FileSystem::getStem(fileName));
	auto pos = fullName.find('(');
	if (pos != std::string::npos && mdl.getName().find('(') == std::string::npos)
		mdl.set(MetaDataId::Name, mdl.getName() + " " + fullName.substr(pos));
}

void ScreenScraperRequest::processGame(const pugi::xml_document& xmldoc, std::vector<ScraperSearchResult>& out_results)
{
	LOG(LogDebug) << "ScreenScraperRequest::processGame >>";

	pugi::xml_node data = xmldoc.child("Data");
	if (data.child("jeux"))
		data = data.child("jeux");

	for (pugi::xml_node game = data.child("jeu"); game; game = game.next_sibling("jeu"))
	{
		ScraperSearchResult result("ScreenScraper");
		ScreenScraperRequest::ScreenScraperConfig ssConfig;

		std::string region = Utils::String::toLower(ssConfig.region);

		std::string romlang;

		// Detect ROM region
		auto info = LangInfo::parse(mFileName, nullptr);
		if (!info.region.empty())
			region = info.region;

		std::string language = SystemConf::getInstance()->get("system.language");
		if (language.empty())
			language = "en";
		else
		{
			auto shortNameDivider = language.find('_');
			if (shortNameDivider != std::string::npos)
			{
				if (info.region.empty())
					region = Utils::String::toLower(language.substr(shortNameDivider + 1));

				language = Utils::String::toLower(language.substr(0, shortNameDivider));
			}

			// Region fix
			if (info.region.empty() && (shortNameDivider != std::string::npos || region == "US"))
			{
				if (language == "es" && region == "mx")
					region = "mx";
				else if (language == "pt" && region == "br")
					region = "br";
				else if (language == "fr" || language == "es" || language == "ca" || language == "el" || language == "hu" || language == "it" || language == "sv" || language == "uk" || language == "gr" || language == "no" || language == "sw" || language == "nl" || language == "de" || language == "pl")
					region = "eu";
			}
		}

		if (info.languages.find(language) != info.languages.cend())
			romlang = language;
		else if (info.languages.size() == 1)
			romlang = *info.languages.cbegin();
		else
			romlang = region;

		if (game.attribute("id"))
			result.mdl.set(MetaDataId::ScraperId, game.attribute("id").value());
		else
			result.mdl.set(MetaDataId::ScraperId, "");

		// Name fallback: US, WOR(LD). ( Xpath: Data/jeu[0]/noms/nom[*] ).
		if (region == "jp" && language != "jp")
			result.mdl.set(MetaDataId::Name, findChildByAttributeList(game.child("noms"), "nom", "region", { region, "wor", "us", "ss", "eu", "jp" }).text().get());
		else
			result.mdl.set(MetaDataId::Name, findChildByAttributeList(game.child("noms"), "nom", "region", { romlang, region, "wor", "us", "ss", "eu", "jp" }).text().get());

		// Description fallback language: EN, WOR(LD)
		std::string description = findChildByAttributeList(game.child("synopsis"), "synopsis", "langue", { language, "en", "wor" }).text().get();

		if (!description.empty())
			result.mdl.set(MetaDataId::Desc, Utils::String::decodeXmlString(description));

		// Genre fallback language: EN. ( Xpath: Data/jeu[0]/genres/genre[*] )
		processGenres(game, language, result);

		processFamilies(game, language, result);

		// Get the date proper. The API returns multiple 'date' children nodes to the 'dates' main child of 'jeu'.
		// Date fallback: WOR(LD), US, SS, JP, EU
		std::string _date = findChildByAttributeList(game.child("dates"), "date", "region", { region, "wor", "us", "ss", "eu", "jp" }).text().get();

		// Date can be YYYY-MM-DD or just YYYY.
		if (_date.length() > 4)
			result.mdl.set(MetaDataId::ReleaseDate, Utils::Time::DateTime(Utils::Time::stringToTime(_date, "%Y-%m-%d")));
		else if (_date.length() > 0)
			result.mdl.set(MetaDataId::ReleaseDate, Utils::Time::DateTime(Utils::Time::stringToTime(_date, "%Y")));

		/// Developer for the game( Xpath: Data/jeu[0]/developpeur )
		std::string developer = game.child("developpeur").text().get();
		if (!developer.empty())
			result.mdl.set(MetaDataId::Developer, Utils::String::replace(developer, "&nbsp;", " "));

		// Publisher for the game ( Xpath: Data/jeu[0]/editeur )
		std::string publisher = game.child("editeur").text().get();
		if (!publisher.empty())
			result.mdl.set(MetaDataId::Publisher, Utils::String::replace(publisher, "&nbsp;", " "));

		// Players
		result.mdl.set(MetaDataId::Players, game.child("joueurs").text().get());

		if (game.child("systeme").attribute("id"))
		{
			int systemId = game.child("systeme").attribute("id").as_int();

			auto arcadeSystem = ArcadeSystems.find(systemId);
			if (arcadeSystem != ArcadeSystems.cend())
				result.mdl.set(MetaDataId::ArcadeSystemName, arcadeSystem->second.first);
		}

		// TODO: Validate rating
		if (Settings::getInstance()->getBool("ScrapeRatings") && game.child("note"))
		{
			float ratingVal = (game.child("note").text().as_int() / 20.0f);
			std::stringstream ss;
			ss << ratingVal;
			result.mdl.set(MetaDataId::Rating, ss.str());
		}
		else
			result.mdl.set(MetaDataId::Rating, "-1");

		if (Settings::getInstance()->getBool("ScrapePadToKey") && game.child("sp2kcfg"))
			result.p2k = game.child("sp2kcfg").text().get();

		processMedia(game.child("medias"), romlang, region, result);

		if (mIsArcade)
			appendArcadeVersion(result.mdl, mFileName);

		out_results.push_back(result);
	}   // game

	LOG(LogDebug) << "ScreenScraperRequest::processGame <<";
}

#endif
