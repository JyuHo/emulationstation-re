// Hash library of RetroAchievements: the official game list gives the ids of the games that have
// achievements, and the MD5 list maps a hash to one of those ids. Both are fetched on demand and
// filtered to the official games only.
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "HttpReq.h"
#include "Log.h"
#include "utils/JsonMember.h"
#include "utils/StringUtil.h"

#include <rapidjson/document.h>

#include <map>
#include <string>

std::map<std::string, std::string> RetroAchievements::getCheevosHashes()
{
	std::map<std::string, std::string> ret;

	try
	{
		std::map<int, std::string> officialGames;

		auto options = getHttpOptions();

		HttpReq hashLibrary("https://retroachievements.org/dorequest.php?r=hashlibrary", &options);
		HttpReq officialGamesList("https://retroachievements.org/dorequest.php?r=officialgameslist", &options);

		// Official games
		if (officialGamesList.wait())
		{
			rapidjson::Document ogdoc;
			ogdoc.Parse(officialGamesList.getContent().c_str());
			if (ogdoc.HasParseError())
				return ret;

			const rapidjson::Value& response = Utils::Json::member(ogdoc, "Response");
			if (!response.IsObject())
				return ret;

			for (auto it = response.MemberBegin(); it != response.MemberEnd(); ++it)
			{
				int gameId = Utils::String::toInteger(it->name.GetString());

				if (it->value.GetType() == rapidjson::Type::kStringType)
					officialGames[gameId] = it->value.GetString();
				else if (it->value.IsInt())
					officialGames[gameId] = std::to_string(it->value.GetInt());
			}
		}
		else if (officialGamesList.status() != HttpReq::REQ_SUCCESS)
			throw std::domain_error("Error while accessing retroachievements official games list :\n" + officialGamesList.getErrorMsg());

		// Hash library
		if (hashLibrary.wait())
		{
			rapidjson::Document doc;
			doc.Parse(hashLibrary.getContent().c_str());
			if (doc.HasParseError())
				return ret;

			const rapidjson::Value& mdlist = Utils::Json::member(doc, "MD5List");
			if (!mdlist.IsObject())
				return ret;

			for (auto it = mdlist.MemberBegin(); it != mdlist.MemberEnd(); ++it)
			{
				std::string name = Utils::String::toUpper(it->name.GetString());

				if (!it->value.IsInt())
					continue;

				int gameId = it->value.GetInt();

				if (officialGames.find(gameId) == officialGames.cend())
					continue;

				ret[name] = std::to_string(gameId);
			}
		}
		else if (hashLibrary.status() != HttpReq::REQ_SUCCESS)
			throw std::domain_error("Error while accessing retroachievements hashlibrary :\n" + hashLibrary.getErrorMsg());
	}
	catch (const std::exception& e)
	{
		throw e;
	}
	catch (...)
	{
	}

	return ret;
}
