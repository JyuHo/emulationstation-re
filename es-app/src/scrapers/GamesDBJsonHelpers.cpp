#include "scrapers/GamesDBJSONHelpers.h"
#include "utils/JsonMember.h"

#ifdef GAMESDB_APIKEY

#include <stdexcept>

namespace GamesDBJSON
{
	std::string getStringOrThrow(const rapidjson::Value& v, const std::string& key)
	{
		if (!Utils::Json::member(v, key.c_str()).IsString())
		{
			throw std::runtime_error("rapidjson internal assertion failure: missing or non string key:" + key);
		}
		return v[key.c_str()].GetString();
	}

	int getIntOrThrow(const rapidjson::Value& v, const std::string& key)
	{
		if (!Utils::Json::member(v, key.c_str()).IsInt())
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
}   // namespace GamesDBJSON

#endif
