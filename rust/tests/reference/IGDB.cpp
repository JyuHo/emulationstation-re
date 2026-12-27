#include <stdexcept>
#define RAPIDJSON_ASSERT(x) ((x) ? static_cast<void>(0) : throw std::logic_error(#x))

#include "reference/IGDB.h"

#include <rapidjson/document.h>

using namespace rapidjson;

static IGDB::Game readGame(const Value& game)
{
	IGDB::Game result;
	if (game.HasMember("name") && game["name"].IsString())
		result.name = game["name"].GetString();

	if (game.HasMember("summary") && game["summary"].IsString())
		result.description = game["summary"].GetString();

	if (game.HasMember("involved_companies") && game["involved_companies"].IsArray())
	{
		const Value& involved_companies = game["involved_companies"];
		for (int i = 0; i < (int)involved_companies.Size(); ++i)
		{
			auto& involved_company = involved_companies[i];
			if (involved_company.HasMember("company") && involved_company["company"].IsObject() && involved_company["company"].HasMember("name") && involved_company["company"]["name"].IsString())
			{
				std::string companyName = involved_company["company"]["name"].GetString();
				if (!companyName.empty())
				{
					if (involved_company.HasMember("developer") && involved_company["developer"].IsBool() && involved_company["developer"].GetBool())
						result.developer = companyName;

					if (involved_company.HasMember("publisher") && involved_company["publisher"].IsBool() && involved_company["publisher"].GetBool())
						result.publisher = companyName;
				}
			}
		}
	}

	if (game.HasMember("cover") && game["cover"].IsObject() && game["cover"].HasMember("image_id") && game["cover"]["image_id"].IsString())
		result.cover = "https://images.igdb.com/igdb/image/upload/t_original/" + std::string(game["cover"]["image_id"].GetString()) + ".jpg";

	if (game.HasMember("screenshots") && game["screenshots"].IsArray())
	{
		const Value& screenshots = game["screenshots"];
		for (int i = 0; i < (int)screenshots.Size(); ++i)
		{
			auto& screenshot = screenshots[i];
			if (!screenshot.HasMember("image_id") || !screenshot["image_id"].IsString())
				continue;

			result.screenshot = "https://images.igdb.com/igdb/image/upload/t_screenshot_huge/" + std::string(screenshot["image_id"].GetString()) + ".jpg";
			break;
		}
	}

	if (game.HasMember("artworks") && game["artworks"].IsArray())
	{
		const Value& artworks = game["artworks"];
		for (int i = 0; i < (int)artworks.Size(); ++i)
		{
			auto& artwork = artworks[i];
			if (!artwork.HasMember("image_id") || !artwork["image_id"].IsString())
				continue;

			result.fanart = "https://images.igdb.com/igdb/image/upload/t_1080p/" + std::string(artwork["image_id"].GetString()) + ".jpg";
			break;
		}
	}
	return result;
}

std::string OldIGDB::token(const std::string& json)
{
	Document doc;
	doc.Parse(json.c_str());

	if (!doc.HasParseError() && doc.HasMember("access_token"))
		return doc["access_token"].GetString();

	return "";
}

std::vector<IGDB::Game> OldIGDB::process(const std::string& response)
{
	std::vector<IGDB::Game> results;
	Document doc;
	doc.Parse(response.c_str());

	if (doc.HasParseError() || !doc.IsArray() || !doc.Size())
		return results;

	for (const Value& game : doc.GetArray())
		results.push_back(readGame(game));

	return results;
}
