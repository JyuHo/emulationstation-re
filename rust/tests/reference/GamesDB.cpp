#include <stdexcept>
#define RAPIDJSON_ASSERT(x) ((x) ? static_cast<void>(0) : throw std::logic_error(#x))

#include "reference/GamesDB.h"

#include <rapidjson/document.h>

using namespace rapidjson;

namespace OldGamesDB
{
	std::string getStringOrThrow(const rapidjson::Value& v, const std::string& key)
	{
		if (!v.HasMember(key.c_str()) || !v[key.c_str()].IsString())
		{
			throw std::runtime_error("rapidjson internal assertion failure: missing or non string key:" + key);
		}
		return v[key.c_str()].GetString();
	}

	int getIntOrThrow(const rapidjson::Value& v, const std::string& key)
	{
		if (!v.HasMember(key.c_str()) || !v[key.c_str()].IsInt())
		{
			throw std::runtime_error("rapidjson internal assertion failure: missing or non int key:" + key);
		}
		return v[key.c_str()].GetInt();
	}

	int getIntOrThrow(const rapidjson::Value& v)
	{
		if (!v.IsInt())
		{
			throw std::runtime_error("rapidjson internal assertion failure: not an int");
		}
		return v.GetInt();
	}

	std::string getBoxartImage(const rapidjson::Value& v)
	{
		if (!v.IsArray() || v.Size() == 0)
		{
			return "";
		}
		for (int i = 0; i < (int)v.Size(); ++i)
		{
			auto& im = v[i];
			std::string type = getStringOrThrow(im, "type");
			std::string side = getStringOrThrow(im, "side");
			if (type == "boxart" && side == "front")
			{
				return getStringOrThrow(im, "filename");
			}
		}
		return getStringOrThrow(v[0], "filename");
	}

	std::string getDeveloperString(const rapidjson::Value& v, const Names& names)
	{
		if (!v.IsArray())
		{
			return "";
		}

		std::string out = "";
		bool first = true;
		for (int i = 0; i < (int)v.Size(); ++i)
		{
			auto mapIt = names.developers.find(getIntOrThrow(v[i]));
			if (mapIt == names.developers.cend())
			{
				continue;
			}
			if (!first)
			{
				out += ", ";
			}
			out += mapIt->second;
			first = false;
		}
		return out;
	}

	std::string getPublisherString(const rapidjson::Value& v, const Names& names)
	{
		if (!v.IsArray())
		{
			return "";
		}

		std::string out = "";
		bool first = true;
		for (int i = 0; i < (int)v.Size(); ++i)
		{
			auto mapIt = names.publishers.find(getIntOrThrow(v[i]));
			if (mapIt == names.publishers.cend())
			{
				continue;
			}
			if (!first)
			{
				out += ", ";
			}
			out += mapIt->second;
			first = false;
		}
		return out;
	}

	std::string getGenreString(const rapidjson::Value& v, const Names& names)
	{
		if (!v.IsArray())
		{
			return "";
		}

		std::string out = "";
		bool first = true;
		for (int i = 0; i < (int)v.Size(); ++i)
		{
			auto mapIt = names.genres.find(getIntOrThrow(v[i]));
			if (mapIt == names.genres.cend())
			{
				continue;
			}
			if (!first)
			{
				out += ", ";
			}
			out += mapIt->second;
			first = false;
		}
		return out;
	}

	void collectGameImages(const rapidjson::Value& boxart, const std::string& id, const std::string& baseImageUrlThumb,
	    const std::string& json, GamesDB::Medias& medias)
	{
		if (boxart.HasMember("data") && boxart["data"].IsObject())
		{
			if (boxart["data"].HasMember(id.c_str()))
			{
				std::string image = getBoxartImage(boxart["data"][id.c_str()]);
				if (!image.empty())
					medias["boxart"] = baseImageUrlThumb + image;
			}
		}

		if (json.empty())
			return;

		rapidjson::Document imageDoc;
		imageDoc.Parse(json.c_str());

		std::string pathMedium;
		std::string pathLarge;

		if (!imageDoc.HasMember("data"))
			return;

		if (imageDoc["data"].HasMember("base_url") && imageDoc["data"]["base_url"].HasMember("medium"))
			pathMedium = imageDoc["data"]["base_url"]["medium"].GetString();

		if (imageDoc["data"].HasMember("base_url") && imageDoc["data"]["base_url"].HasMember("large"))
			pathLarge = imageDoc["data"]["base_url"]["large"].GetString();

		if (!imageDoc["data"].HasMember("images") || !imageDoc["data"]["images"].HasMember(id.c_str()) || !imageDoc["data"]["images"][id.c_str()].IsArray())
			return;

		const rapidjson::Value& images = imageDoc["data"]["images"][id.c_str()];

		for (int i = 0; i < (int)images.Size(); ++i)
		{
			auto& v = images[i];

			std::string type;
			std::string fileName;
			std::string side;

			if (v.HasMember("type"))
				type = v["type"].GetString();

			if (v.HasMember("filename"))
				fileName = v["filename"].GetString();

			if (v.HasMember("side") && v["side"].IsString())
				side = v["side"].GetString();

			if (type == "boxart" && side == "back")
				type = "box-2D-back";

			if (medias.find(type) == medias.cend())
				medias[type] = (type == "fanart" ? pathLarge : pathMedium) + fileName;
		}
	}

	void applyGameMetadata(const rapidjson::Value& game, GamesDB::Game& result, const Names& names)
	{
		result.name = getStringOrThrow(game, "game_title");

		if (game.HasMember("overview") && game["overview"].IsString())
			result.description = game["overview"].GetString();

		if (game.HasMember("release_date") && game["release_date"].IsString())
			result.releaseDate = game["release_date"].GetString();

		if (game.HasMember("developers") && game["developers"].IsArray())
			result.developer = getDeveloperString(game["developers"], names);

		if (game.HasMember("publishers") && game["publishers"].IsArray())
			result.publisher = getPublisherString(game["publishers"], names);

		if (game.HasMember("genres") && game["genres"].IsArray())
		{
			result.genre = getGenreString(game["genres"], names);
		}

		if (game.HasMember("players") && game["players"].IsInt())
			result.players = std::to_string(game["players"].GetInt());
	}
}   // namespace OldGamesDB

int OldGamesDB::loadResource(std::unordered_map<int, std::string>& resource, const std::string& resource_name, const std::string& json)
{
	Document doc;
	doc.Parse(json.c_str());

	if (doc.HasParseError())
	{
		return 1;
	}

	if (!doc.HasMember("data") || !doc["data"].HasMember(resource_name.c_str()) ||
		!doc["data"][resource_name.c_str()].IsObject())
	{
		return 1;
	}
	auto& data = doc["data"][resource_name.c_str()];

	for (Value::ConstMemberIterator itr = data.MemberBegin(); itr != data.MemberEnd(); ++itr)
	{
		auto& entry = itr->value;
		if (!entry.IsObject() || !entry.HasMember("id") || !entry["id"].IsInt() || !entry.HasMember("name") ||
			!entry["name"].IsString())
		{
			continue;
		}
		resource[entry["id"].GetInt()] = entry["name"].GetString();
	}
	return resource.empty();
}

std::vector<int> OldGamesDB::ids(const std::string& response)
{
	std::vector<int> result;
	Document doc;
	doc.Parse(response.c_str());

	// A malformed or empty page simply produces no dependencies.
	if (doc.HasParseError() || !doc.HasMember("data") || !doc["data"].HasMember("games") || !doc["data"]["games"].IsArray())
		return result;

	const Value& games = doc["data"]["games"];

	for (int i = 0; i < (int)games.Size(); ++i)
	{
		auto& game = games[i];
		if (!game.HasMember("id") || !game["id"].IsInt())
			continue;

		result.push_back(game["id"].GetInt());
	}

	return result;
}

std::vector<std::pair<GamesDB::Game, GamesDB::Medias>> OldGamesDB::process(const std::string& response, const std::string& images, const Names& names, bool& wrong)
{
	std::vector<std::pair<GamesDB::Game, GamesDB::Medias>> results;
	Document doc;
	doc.Parse(response.c_str());

	// A parse error is not retried; only the per-minute quota is.
	if (doc.HasParseError())
	{
		return results;
	}

	if (!doc.HasMember("data") || !doc["data"].HasMember("games") || !doc["data"]["games"].IsArray())
	{
		return results;
	}
	const Value& games = doc["data"]["games"];

	if (!doc.HasMember("include") || !doc["include"].HasMember("boxart"))
	{
		return results;
	}

	const Value& boxart = doc["include"]["boxart"];

	if (!boxart.HasMember("base_url") || !boxart.HasMember("data") || !boxart.IsObject())
	{
		return results;
	}

	for (int i = 0; i < (int)games.Size(); ++i)
	{
		try
		{
			std::string baseImageUrlThumb = getStringOrThrow(boxart["base_url"], "thumb");
			GamesDB::Game game;
			applyGameMetadata(games[i], game, names);
			game.id = getIntOrThrow(games[i], "id");
			GamesDB::Medias medias;
			collectGameImages(boxart, std::to_string(game.id), baseImageUrlThumb, images, medias);
			results.emplace_back(game, medias);
		}
		catch (std::runtime_error&)
		{
			wrong = true;
		}
	}

	return results;
}
