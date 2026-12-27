// The C++ code that es-utils/src/steam*.rs replaced.
// Genres of the Steam scraper: the tags players give to a game, mapped to the names of genres.xml.
#include "SteamStoreInternal.h"

#include <algorithm>
#include <map>
#include <vector>

namespace
{
	const size_t MAX_GENRES = 2;
}

// Steam has no genre in this answer, only the tags of the players, the most used first.
std::string OldSteamStoreDetail::genres(const rapidjson::Value& tagIds)
{
	static const std::map<int, std::string> known = {
		{ 9, "Strategy" }, { 19, "Action" }, { 21, "Adventure" }, { 122, "Role Playing Game" }, { 597, "Casual Game" },
		{ 599, "Simulation" }, { 699, "Racing" }, { 701, "Sports" }, { 1621, "Music" }, { 1625, "Platform" },
		{ 1628, "Platform" }, { 1646, "Beat'em Up" }, { 1663, "Shooter" }, { 1664, "Puzzle-Game" }, { 1666, "Cards" },
		{ 1698, "Point and Click" }, { 1743, "Fighting" }, { 1752, "Rhythm" }, { 1770, "Board game" }, { 1774, "Shooter" },
		{ 3799, "Visual Novel" }, { 3814, "Shooter" }, { 3978, "Survival Horror" }, { 4106, "Action" }, { 4158, "Beat'em Up" },
		{ 4231, "Action RPG" }, { 4255, "Shoot'em Up" }, { 4328, "Build And Management" }, { 4434, "Japanese RPG" },
		{ 4736, "Fighting" }, { 5379, "Platform" }, { 5395, "Platform" }, { 6506, "Fighting" }, { 6621, "Pinball" },
		{ 21725, "Tactical RPG" }, { 29482, "Action RPG" }, { 42804, "Action" }
	};

	std::vector<std::string> found;
	if (tagIds.IsArray())
	{
		for (const auto& tag : tagIds.GetArray())
		{
			auto it = tag.IsInt() ? known.find(tag.GetInt()) : known.cend();
			if (it != known.cend() && found.size() < MAX_GENRES && std::find(found.cbegin(), found.cend(), it->second) == found.cend())
				found.push_back(it->second);
		}
	}

	std::string result;
	for (const auto& genre : found)
		result += (result.empty() ? "" : ", ") + genre;

	return result;
}
