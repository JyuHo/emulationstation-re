#include <stdexcept>
#define RAPIDJSON_ASSERT(x) ((x) ? static_cast<void>(0) : throw std::logic_error(#x))

#include "reference/ArcadeDB.h"

#include <rapidjson/document.h>

using namespace rapidjson;

namespace
{
std::string getStringOrThrow(const Value& v, const std::string& key)
{
	if (!v.HasMember(key.c_str()) || !v[key.c_str()].IsString())
	{
		throw std::runtime_error("rapidjson internal assertion failure: missing or non string key:" + key);
	}
	return v[key.c_str()].GetString();
}

std::vector<std::string> getMediaTagNames(const std::string& imageSource)
{
	if (imageSource == "ss" || imageSource == "mixrbv2" || imageSource == "mixrbv1" || imageSource == "mixrbv")
		return { "url_image_ingame" };
	if (imageSource == "sstitle")
		return { "url_image_title" };
	if (imageSource == "box-2D" || imageSource == "box-3D")
		return { "url_image_flyer" };
	if (imageSource == "wheel" || imageSource == "wheel-hd")
		return { "url_image_marquee" };
	if (imageSource == "marquee")
		return { "url_image_marquee" };
	if (imageSource == "video")
		return { "url_video_shortplay", "url_video_shortplay_hd" };

	return std::vector<std::string>();
}

std::string findMedia(const Value& v, const std::string& scrapeSource)
{
	for (const std::string& key : getMediaTagNames(scrapeSource))
		if (v.HasMember(key.c_str()) && v[key.c_str()].IsString())
			return v[key.c_str()].GetString();

	return "";
}

ArcadeDB::Game readGame(const Value& game, bool prefersShortNames)
{
	ArcadeDB::Game result;
	if (prefersShortNames && game.HasMember("short_title") && game["short_title"].IsString())
		result.name = getStringOrThrow(game, "short_title");
	else
		result.name = getStringOrThrow(game, "title");

	if (game.HasMember("history") && game["history"].IsString())
		result.description = getStringOrThrow(game, "history");

	if (game.HasMember("year") && game["year"].IsString())
		result.year = getStringOrThrow(game, "year");

	if (game.HasMember("manufacturer") && game["manufacturer"].IsString())
    {
        result.manufacturer = getStringOrThrow(game, "manufacturer");
    }

	if (game.HasMember("genre") && game["genre"].IsString())
	{
		result.genre = getStringOrThrow(game, "genre");
	}

	if (game.HasMember("players") && game["players"].IsInt())
		result.players = std::to_string(game["players"].GetInt());

	return result;
}
}   // namespace

std::vector<OldArcadeDB::Game> OldArcadeDB::process(const std::string& response, bool prefersShortNames, const std::vector<std::string>& sources)
{
	std::vector<Game> results;
	Document doc;
	doc.Parse(response.c_str());

	if (doc.HasParseError())
	{
		return results;
	}

    if (!doc.HasMember("release") || !doc["release"].IsInt() || doc["release"].GetInt() < 4)
    {
        return results;
    }

	if (!doc.HasMember("result") || !doc["result"].IsArray())
	{
		return results;
	}

	for (const Value& game : doc["result"].GetArray())
	{
		try
		{
			Game result{ readGame(game, prefersShortNames), {} };
			for (const std::string& source : sources)
				result.medias.push_back(findMedia(game, source));

			results.push_back(result);
		}
		catch (std::runtime_error&)
		{
			continue;   // a game without a name
		}
	}

	return results;
}
