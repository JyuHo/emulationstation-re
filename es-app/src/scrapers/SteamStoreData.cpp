// Answers of the Steam store: the search by name, and GetItems, which describes several games at
// once. Every field is optional and nothing is trusted: a wrong type counts as missing, and the
// file names are checked before they become part of a URL.
#include "scrapers/SteamStoreData.h"

#include <rapidjson/document.h>

#include <algorithm>
#include <cctype>
#include <ctime>
#include <map>
#include <set>

using rapidjson::Value;

namespace
{
	const std::string ASSETS_URL = "https://shared.akamai.steamstatic.com/store_item_assets/";
	const std::string TRAILERS_URL = "https://video.akamai.steamstatic.com/store_trailers/";

	const int TYPE_DLC = 4;
	const int TYPE_MUSIC = 11;
	const int SINGLE_PLAYER = 2;
	const int MIN_REVIEWS = 10;
	const size_t MAX_GENRES = 2;

	const Value& member(const Value& object, const char* name)
	{
		static const Value null;
		if (!object.IsObject())
			return null;

		auto it = object.FindMember(name);
		return it == object.MemberEnd() ? null : it->value;
	}

	std::string text(const Value& object, const char* name)
	{
		const Value& value = member(object, name);
		return value.IsString() ? std::string(value.GetString(), value.GetStringLength()) : std::string();
	}

	int number(const Value& object, const char* name, int fallback)
	{
		const Value& value = member(object, name);
		return value.IsInt() ? value.GetInt() : fallback;
	}

	const Value* firstOf(const Value& array)
	{
		return array.IsArray() && !array.Empty() ? &array[0] : nullptr;
	}

	std::string safePath(const std::string& path)
	{
		const bool valid = !path.empty() && path[0] != '/' && path.find("..") == std::string::npos &&
		    std::all_of(path.cbegin(), path.cend(), [](unsigned char c)
		        { return std::isalnum(c) || std::string("_-./?=&%").find(static_cast<char>(c)) != std::string::npos; });

		return valid ? path : std::string();
	}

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

	// Steam has no genre in this answer, only the tags of the players, the most used first.
	std::string genres(const Value& tagIds)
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

	void readAssets(const Value& item, SteamStore::Game& game)
	{
		const Value& assets = member(item, "assets");
		const std::string format = text(assets, "asset_url_format");
		const std::string placeholder = "${FILENAME}";
		const auto position = format.find(placeholder);

		auto url = [&](std::initializer_list<const char*> fields) -> std::string
		{
			for (const char* field : fields)
			{
				const std::string file = text(assets, field);
				if (file.empty() || position == std::string::npos)
					continue;

				const std::string path = safePath(std::string(format).replace(position, placeholder.size(), file));
				if (!path.empty())
					return ASSETS_URL + path;
			}

			return "";
		};

		game.box = url({ "library_capsule_2x", "library_capsule" });
		game.fanart = url({ "library_hero", "library_hero_2x" });   // 1920 pixels wide, the other one 3840

		// The answer does not name the logo. Its address is fixed, and a missing one is only skipped.
		game.logo = ASSETS_URL + "steam/apps/" + std::to_string(game.appId) + "/logo.png";

		if (const Value* shot = firstOf(member(member(item, "screenshots"), "all_ages_screenshots")))
		{
			// "ss_<hash>.jpg?t=..." is the original; this suffix asks for the full HD version
			std::string path = safePath(text(*shot, "filename"));
			const auto extension = path.find(".jpg");
			if (extension != std::string::npos)
				game.screenshot = ASSETS_URL + path.insert(extension, ".1920x1080");
		}
	}

	std::string microTrailer(const Value& trailers)
	{
		const Value* trailer = firstOf(member(trailers, "highlights"));
		if (trailer == nullptr)
			return "";

		const Value& clips = member(*trailer, "microtrailer");
		if (clips.IsArray())
		{
			for (const auto& clip : clips.GetArray())
			{
				const std::string path = safePath(text(clip, "filename"));
				if (!path.empty() && text(clip, "type") == "video/mp4")
					return TRAILERS_URL + path;
			}
		}

		return "";
	}

	std::string cleanName(std::string name)
	{
		for (const std::string mark : { "\xE2\x84\xA2", "\xC2\xAE" })
			for (auto pos = name.find(mark); pos != std::string::npos; pos = name.find(mark, pos))
				name.erase(pos, mark.size());

		return name;
	}

	SteamStore::Game readGame(const Value& item, uint32_t appId)
	{
		const Value& info = member(item, "basic_info");

		SteamStore::Game game;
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
		game.video = microTrailer(member(item, "trailers"));
		readAssets(item, game);
		return game;
	}
}   // namespace

std::vector<uint32_t> SteamStore::parseSearch(const std::string& json, const std::string& title, bool keepOthers, size_t maxCount)
{
	std::vector<uint32_t> exact;
	std::vector<uint32_t> others;

	rapidjson::Document doc;
	doc.Parse(json.c_str());
	const Value& items = member(doc, "items");
	if (doc.HasParseError() || !items.IsArray())
		return exact;

	for (const auto& item : items.GetArray())
	{
		const Value& id = member(item, "id");
		if (!id.IsUint() || id.GetUint() == 0 || text(item, "type") != "app")
			continue;

		(isSameTitle(title, text(item, "name")) ? exact : others).push_back(id.GetUint());
	}

	if (keepOthers)
		exact.insert(exact.end(), others.cbegin(), others.cend());

	if (exact.size() > maxCount)
		exact.resize(maxCount);

	return exact;
}

std::string SteamStore::itemsRequest(const std::vector<uint32_t>& appIds, const std::string& language)
{
	std::string ids;
	for (const uint32_t id : appIds)
		ids += (ids.empty() ? "" : ",") + ("{\"appid\":" + std::to_string(id) + "}");

	return "{\"ids\":[" + ids + "],\"context\":{\"language\":\"" + language +
	    "\",\"country_code\":\"US\"},\"data_request\":{\"include_assets\":true,\"include_release\":true,\"include_trailers\":true,"
	    "\"include_basic_info\":true,\"include_screenshots\":true,\"include_reviews\":true,\"include_tag_count\":20}}";
}

std::vector<SteamStore::Game> SteamStore::parseItems(const std::string& json, const std::vector<uint32_t>& appIds)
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
