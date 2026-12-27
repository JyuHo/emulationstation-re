// The C++ code that es-utils/src/steam*.rs replaced.
// Key and games of the SteamGridDB API, whose answers are { "success": true, "data": ... }.
#include "SteamGridDBData.h"

#include "SteamStoreInternal.h"

#include <algorithm>
#include <cctype>

using namespace OldSteamStoreDetail;
using rapidjson::Value;

std::string OldSteamGridDB::cleanKey(const std::string& key)
{
	const char* blanks = " \t\r\n";
	const auto first = key.find_first_not_of(blanks);
	if (first == std::string::npos)
		return "";

	const std::string clean = key.substr(first, key.find_last_not_of(blanks) - first + 1);
	const bool valid = std::all_of(clean.cbegin(), clean.cend(), [](unsigned char c)
	    { return std::isgraph(c); });

	return valid ? clean : "";
}

std::string OldSteamGridDB::parseGameName(const std::string& json)
{
	rapidjson::Document document;
	document.Parse(json.c_str(), json.size());
	return text(member(document, "data"), "name");
}

std::vector<OldSteamGridDB::Game> OldSteamGridDB::parseSearch(const std::string& json, const std::string& title, bool keepOthers, size_t maxCount)
{
	rapidjson::Document document;
	document.Parse(json.c_str(), json.size());

	std::vector<Game> same;
	std::vector<Game> others;

	const Value& found = member(document, "data");
	if (!found.IsArray())
		return same;

	for (const auto& item : found.GetArray())
	{
		const Game game{ "game/" + std::to_string(number(item, "id", 0)), text(item, "name") };
		if (game.name.empty() || number(item, "id", 0) <= 0)
			continue;

		(OldSteamStore::isSameTitle(game.name, title) ? same : others).push_back(game);
	}

	if (keepOthers)
		same.insert(same.end(), others.cbegin(), others.cend());

	if (same.size() > maxCount)
		same.resize(maxCount);

	return same;
}
