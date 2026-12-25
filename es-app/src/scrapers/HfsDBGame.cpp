// Parsing of one HfsDB game: the localized name and description, the metadata list, the release
// date and the media URLs, filtered for arcade systems whose result must belong to the exact system.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBInternal.h"

#include "Log.h"
#include "Settings.h"
#include "SystemConf.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonMember.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"

#include <string>
#include <vector>

using namespace rapidjson;

void HfsDBDetail::processGame(const Value& game, std::vector<ScraperSearchResult>& results, bool arcadeGame)
{
	// Special post-processing filtering for ARCADE systems
	if (arcadeGame && game.HasMember("system"))
	{
		const Value& system = game["system"];
		if (Utils::Json::member(system, "id").IsInt())
		{
			int systemId = system["id"].GetInt();

			for (auto item : HfsDBDetail::platformIds())
				if (item.first != PlatformIds::ARCADE &&
				    item.first != PlatformIds::NEOGEO &&
				    item.first != PlatformIds::MODEL3 &&
				    item.first != PlatformIds::TEKNOPARROT &&   // has the number of the arcade
				    Utils::String::toInteger(item.second) == systemId)
					return;
		}
	}

	std::string language = SystemConf::getInstance()->get("system.language");
	if (language.empty())
		language = "en";
	else
	{
		auto shortNameDivider = language.find("_");
		if (shortNameDivider != std::string::npos)
			language = Utils::String::toLower(language.substr(0, shortNameDivider));
	}

	ScraperSearchResult result("HfsDB");

	std::vector<std::string> langs = { language, "en" };
	for (auto lang : langs)
	{
		std::string name = "name_" + lang;
		if (game.HasMember(name.c_str()) && game[name.c_str()].IsString())
		{
			result.mdl.set(MetaDataId::Name, game[name.c_str()].GetString());
			break;
		}
	}

	for (auto lang : langs)
	{
		std::string desc = "description_" + lang;
		if (game.HasMember(desc.c_str()) && game[desc.c_str()].IsString())
		{
			result.mdl.set(MetaDataId::Desc, game[desc.c_str()].GetString());
			break;
		}
	}

	if (game.HasMember("metadata") && game["metadata"].IsArray())
	{
		const Value& metadatas = game["metadata"];
		for (int i = 0; i < (int)metadatas.Size(); ++i)
		{
			auto& metadata = metadatas[i];

			if (!Utils::Json::member(metadata, "name").IsString())
				continue;

			if (!Utils::Json::member(metadata, "value").IsString())
				continue;

			std::string name = metadata["name"].GetString();
			std::string value = metadata["value"].GetString();
			if (value.empty())
				continue;

			if (name == "genre")
				result.mdl.set(MetaDataId::Genre, value);
			else if (name == "players")
			{
				value = Utils::String::replace(value, " joueurs", "");
				value = Utils::String::replace(value, " joueur", "");
				value = Utils::String::replace(value, "+ de ", "");

				result.mdl.set(MetaDataId::Players, value);
			}
			else if (name == "editor")
				result.mdl.set(MetaDataId::Publisher, value);
			else if (name == "developer")
				result.mdl.set(MetaDataId::Developer, value);
			else if (name == "manufacturer")
				result.mdl.set(MetaDataId::Publisher, value);
			else if (name != "system" && name != "language")
			{
				LOG(LogDebug) << "unknown metadata : " << name << " = " << value;
			}
		}
	}

	Utils::Time::DateTime releaseDate;

	for (auto release : { "released_at_WORLD", "released_at_US", "released_at_PAL", "released_at_JPN" })
	{
		if (!game.HasMember(release) || !game[release].IsString())
			continue;

		Utils::Time::DateTime dt = Utils::Time::stringToTime(game[release].GetString(), "%Y-%m-%dT%H:%M:%S");
		if (dt.isValid() && !releaseDate.isValid())
		{
			releaseDate = dt;
			break;
		}
	}

	if (releaseDate.isValid())
		result.mdl.set(MetaDataId::ReleaseDate, releaseDate);

	result.mdl.set(MetaDataId::Rating, "-1");

	HfsDBDetail::applyMediaUrls(game, result);

	if (result.mdl.get(MetaDataId::Desc).empty() && result.urls.size() == 0)
		return;

	results.push_back(result);
}
#endif
