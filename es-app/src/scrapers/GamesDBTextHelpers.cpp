#include "scrapers/GamesDBJSONHelpers.h"
#include "scrapers/GamesDBJSONContext.h"

#ifdef GAMESDB_APIKEY

namespace GamesDBJSON
{
	std::string getDeveloperString(const rapidjson::Value& v)
	{
		if (!v.IsArray())
		{
			return "";
		}

		std::string out = "";
		bool first = true;
		for (int i = 0; i < (int)v.Size(); ++i)
		{
			auto mapIt = gamesDBResources().gamesdb_new_developers_map.find(getIntOrThrow(v[i]));
			if (mapIt == gamesDBResources().gamesdb_new_developers_map.cend())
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

	std::string getPublisherString(const rapidjson::Value& v)
	{
		if (!v.IsArray())
		{
			return "";
		}

		std::string out = "";
		bool first = true;
		for (int i = 0; i < (int)v.Size(); ++i)
		{
			auto mapIt = gamesDBResources().gamesdb_new_publishers_map.find(getIntOrThrow(v[i]));
			if (mapIt == gamesDBResources().gamesdb_new_publishers_map.cend())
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

	std::string getGenreString(const rapidjson::Value& v)
	{
		if (!v.IsArray())
		{
			return "";
		}

		std::string out = "";
		bool first = true;
		for (int i = 0; i < (int)v.Size(); ++i)
		{
			auto mapIt = gamesDBResources().gamesdb_new_genres_map.find(getIntOrThrow(v[i]));
			if (mapIt == gamesDBResources().gamesdb_new_genres_map.cend())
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
}   // namespace GamesDBJSON

#endif
