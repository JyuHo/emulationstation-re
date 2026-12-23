#include <stdexcept>
#define RAPIDJSON_ASSERT(x) ((x) ? static_cast<void>(0) : throw std::logic_error(#x))

#include "reference/HfsDB.h"

#include <rapidjson/document.h>

#include <set>

using namespace rapidjson;

namespace
{
	std::string replaceAll(std::string text, const std::string& what, const std::string& with)
	{
		for (size_t position = text.find(what); position != std::string::npos; position = text.find(what, position + with.size()))
			text.replace(position, what.size(), with);
		return text;
	}

		std::vector<std::string> getMediaTagNames(std::string imageSource)
		{
			if (imageSource == "ss" || imageSource == "mixrbv2" || imageSource == "mixrbv1" || imageSource == "mixrbv")
				return { "screenshot/in game", "screenshot/title", "screenshot" };

			if (imageSource == "sstitle")
				return { "screenshot/title", "screenshot/in game", "screenshot" };

			if (imageSource == "box-2D")
				return { "cover2d/front", "cover2d", "artwork/Flyer", "cover3d" };

			if (imageSource == "box-3D")
				return { "cover3d", "cover2d/front" };

			if (imageSource == "wheel" || imageSource == "wheel-hd")
				return { "logo" };

			if (imageSource == "marquee")
				return { "wheel", "artwork/Marquee" };

			if (imageSource == "video")
				return { "video" };

			if (imageSource == "manual")
				return { "manual" };

			if (imageSource == "fanart")
				return { "wallpaper", "artwork" };

			if (imageSource == "box-2D-back")
				return { "cover2d/back" };

			return std::vector<std::string>();
		}

	std::string findMedia(const rapidjson::Value& game, const std::string& scrapeSource)
	{
		if (!game.HasMember("medias") || !game["medias"].IsArray())
			return "";

		std::set<std::string> tags;
		for (auto tag : getMediaTagNames(scrapeSource))
		{
			std::string tagName = tag;
			std::string tagType;

			auto idx = tagName.find("/");
			if (idx != std::string::npos)
			{
				tagType = tagName.substr(idx + 1);
				tagName = tagName.substr(0, idx);
			}

			const Value& medias = game["medias"];
			for (int i = 0; i < (int)medias.Size(); ++i)
			{
				auto& media = medias[i];
				if (!media.HasMember("type") || !media["type"].IsString() || !media.HasMember("file") || !media["file"].IsString())
					continue;

				if (tagName != media["type"].GetString())
					continue;

				if (!tagType.empty())
				{
					if (media.HasMember("metadata") && media["metadata"].IsArray())
					{
						const Value& metadatas = media["metadata"];
						for (int i = 0; i < (int)metadatas.Size(); ++i)
						{
							auto& metadata = metadatas[i];

							if (!metadata.HasMember("name") || !metadata["name"].IsString() || !metadata.HasMember("value") || !metadata["value"].IsString())
								continue;

							std::string name = metadata["name"].GetString();
							std::string value = metadata["value"].GetString();
							if ((name == tagName + "type") && value == tagType)
								return media["file"].GetString();
						}
					}

					if (media.HasMember("description") && media["description"].IsString())
					{
						auto desc = media["description"].GetString();
						if (desc == tagType)
							return media["file"].GetString();
					}

					continue;
				}

				return media["file"].GetString();
			}
		}

		return "";
	}

	HfsDB::Game readGame(const Value& game, const std::string& language)
	{
		HfsDB::Game result;
		if (game.HasMember("system") && game["system"].HasMember("id") && game["system"]["id"].IsInt())
			result.system = game["system"]["id"].GetInt();

	std::vector<std::string> langs = { language, "en" };
	for (auto lang : langs)
	{
		std::string name = "name_" + lang;
		if (game.HasMember(name.c_str()) && game[name.c_str()].IsString())
		{
			result.name = game[name.c_str()].GetString();
			break;
		}
	}

	for (auto lang : langs)
	{
		std::string desc = "description_" + lang;
		if (game.HasMember(desc.c_str()) && game[desc.c_str()].IsString())
		{
			result.description = game[desc.c_str()].GetString();
			break;
		}
	}

	if (game.HasMember("metadata") && game["metadata"].IsArray())
	{
		const Value& metadatas = game["metadata"];
		for (int i = 0; i < (int)metadatas.Size(); ++i)
		{
			auto& metadata = metadatas[i];

			if (!metadata.HasMember("name") || !metadata["name"].IsString())
				continue;

			if (!metadata.HasMember("value") || !metadata["value"].IsString())
				continue;

			std::string name = metadata["name"].GetString();
			std::string value = metadata["value"].GetString();
			if (value.empty())
				continue;

			if (name == "genre")
				result.genre = value;
			else if (name == "players")
			{
				value = replaceAll(value, " joueurs", "");
				value = replaceAll(value, " joueur", "");
				value = replaceAll(value, "+ de ", "");

				result.players = value;
			}
			else if (name == "editor")
				result.publisher = value;
			else if (name == "developer")
				result.developer = value;
			else if (name == "manufacturer")
				result.publisher = value;
		}
	}

	size_t place = 0;
	for (auto release : { "released_at_WORLD", "released_at_US", "released_at_PAL", "released_at_JPN" })
	{
		if (game.HasMember(release) && game[release].IsString())
			result.releaseDates[place] = game[release].GetString();
		++place;
	}

		return result;
	}
}   // namespace

std::string OldHfsDB::token(const std::string& json)
{
	Document doc;
	doc.Parse(json.c_str());

	if (!doc.HasParseError() && doc.HasMember("token"))
		return doc["token"].GetString();

	return "";
}

std::vector<OldHfsDB::Game> OldHfsDB::process(const std::string& response, const std::string& language, const std::vector<std::string>& sources)
{
	std::vector<Game> results;
	Document doc;
	doc.Parse(response.c_str());

	if (doc.HasParseError())
	{
		return results;
	}

	if (!doc.HasMember("count") || !doc["count"].IsInt() || doc["count"].GetInt() <= 0)
	{
		return results;
	}

	if (!doc.HasMember("results") || !doc["results"].IsArray())
	{
		return results;
	}

	for (const Value& game : doc["results"].GetArray())
	{
		Game result{ readGame(game, language), {} };
		for (const std::string& source : sources)
			result.medias.push_back(findMedia(game, source));

		results.push_back(result);
	}

	return results;
}
