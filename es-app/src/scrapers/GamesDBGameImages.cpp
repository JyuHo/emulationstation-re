#include "scrapers/GamesDBGameProcessorInternal.h"
#include "scrapers/GamesDBJSONScraper.h"
#include "utils/JsonMember.h"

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

		const rapidjson::Value& data = Utils::Json::member(imageDoc, "data");
		const rapidjson::Value& baseUrl = Utils::Json::member(data, "base_url");
		const std::string pathMedium = Utils::Json::text(baseUrl, "medium");
		const std::string pathLarge = Utils::Json::text(baseUrl, "large");

		const rapidjson::Value& images = Utils::Json::array(Utils::Json::member(Utils::Json::member(data, "images"), id.c_str()));

		for (auto& v : images.GetArray())
		{
			std::string type = Utils::Json::text(v, "type");
			const std::string fileName = Utils::Json::text(v, "filename");
			const std::string side = Utils::Json::text(v, "side");

			if (type == "boxart" && side == "back")
				type = "box-2D-back";

			if (medias.find(type) == medias.cend())
				medias[type] = (type == "fanart" ? pathLarge : pathMedium) + fileName;
		}
	}
}   // namespace GamesDBJSON

#endif
