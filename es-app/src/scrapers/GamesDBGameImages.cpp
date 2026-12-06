#include "scrapers/GamesDBGameProcessorInternal.h"
#include "scrapers/GamesDBJSONScraper.h"

#ifdef GAMESDB_APIKEY

namespace GamesDBJSON
{
	void collectGameImages(const rapidjson::Value& boxart, const std::string& id, const std::string& baseImageUrlThumb,
	    const TheGamesDBJSONRequest& request, GamesDBMedias& medias)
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

		auto json = request.getDependencyResponse(id);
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
}   // namespace GamesDBJSON

#endif
