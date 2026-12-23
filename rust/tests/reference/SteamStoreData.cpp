// The C++ code that es-utils/src/steam*.rs replaced.
// GetItems answers of the Steam store, which describe several games at once. Every field is optional:
// a missing one or a wrong type leaves the value empty.
#include "SteamStoreInternal.h"

#include <algorithm>
#include <ctime>

using namespace OldSteamStoreDetail;
using rapidjson::Value;

namespace
{
	const int TYPE_DLC = 4;
	const int TYPE_MUSIC = 11;
	const int SINGLE_PLAYER = 2;
	const int MIN_REVIEWS = 10;

	std::string names(const Value& array)
	{
		std::string result;
		if (!array.IsArray())
			return result;

		for (const auto& item : array.GetArray())
		{
			const std::string name = text(item, "name");
			if (!name.empty())
				result += (result.empty() ? "" : ", ") + name;
		}

		return result;
	}

	std::string releaseDate(const Value& release)
	{
		const Value& comingSoon = member(release, "is_coming_soon");
		if (comingSoon.IsBool() && comingSoon.GetBool())
			return "";

		// the original date is there for the games that are older than their Steam release
		for (const char* field : { "original_release_date", "steam_release_date" })
		{
			const Value& value = member(release, field);
			if (!value.IsInt64() || value.GetInt64() <= 0)
				continue;

			const std::time_t time = static_cast<std::time_t>(value.GetInt64());
			std::tm utc{};
			char buffer[32];
			if (gmtime_r(&time, &utc) != nullptr && std::strftime(buffer, sizeof(buffer), "%Y%m%dT000000", &utc) == 15)
				return buffer;
		}

		return "";
	}

	bool isSinglePlayerOnly(const Value& categories)
	{
		const Value& players = member(categories, "supported_player_categoryids");
		return players.IsArray() && players.Size() == 1 && players[0].IsInt() && players[0].GetInt() == SINGLE_PLAYER;
	}

	float rating(const Value& reviews)
	{
		const Value& summary = member(reviews, "summary_filtered");
		const int percent = number(summary, "percent_positive", -1);
		if (number(summary, "review_count", 0) < MIN_REVIEWS || percent < 0 || percent > 100)
			return -1.0f;

		return static_cast<float>(percent) / 100.0f;
	}

	std::string cleanName(std::string name)
	{
		for (const std::string mark : { "\xE2\x84\xA2", "\xC2\xAE" })
			for (auto pos = name.find(mark); pos != std::string::npos; pos = name.find(mark, pos))
				name.erase(pos, mark.size());

		return name;
	}

	OldSteamStore::Game readGame(const Value& item, uint32_t appId)
	{
		const Value& info = member(item, "basic_info");

		OldSteamStore::Game game;
		game.appId = appId;
		game.name = cleanName(text(item, "name"));
		game.description = text(info, "short_description");
		game.description.erase(std::remove(game.description.begin(), game.description.end(), '\r'), game.description.end());
		game.developer = names(member(info, "developers"));
		game.publisher = names(member(info, "publishers"));
		game.genre = genres(member(item, "tagids"));
		game.releaseDate = releaseDate(member(item, "release"));
		game.players = isSinglePlayerOnly(member(item, "categories")) ? "1" : "";
		game.rating = rating(member(item, "reviews"));
		readMedia(item, game);
		return game;
	}
}   // namespace

std::vector<OldSteamStore::Game> OldSteamStore::parseItems(const std::string& json, const std::vector<uint32_t>& appIds)
{
	std::vector<Game> games;

	rapidjson::Document doc;
	doc.Parse(json.c_str());
	const Value& items = member(member(doc, "response"), "store_items");
	if (doc.HasParseError() || !items.IsArray())
		return games;

	for (const uint32_t appId : appIds)
	{
		for (const auto& item : items.GetArray())
		{
			const Value& id = member(item, "appid");
			const int type = number(item, "type", 0);
			if (!id.IsUint() || id.GetUint() != appId || number(item, "success", 0) != 1 || type == TYPE_DLC || type == TYPE_MUSIC)
				continue;

			Game game = readGame(item, appId);
			if (!game.name.empty())
				games.push_back(game);

			break;
		}
	}

	return games;
}
