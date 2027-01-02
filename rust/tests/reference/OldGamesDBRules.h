#pragma once

// The old C++ request, resource and result rules of TheGamesDB, copied from the files and commits named in the .cpp.
// Plain structures replace Settings, SystemData and FileData.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace OldGamesDBRules
{
	struct SearchRequest
	{
		std::string url;
		bool isById = false;
	};

	struct Game
	{
		int32_t id = 0;
		std::string name;
		std::string description;
		std::string releaseDate;
		std::string developer;
		std::string publisher;
		std::string genre;
		std::string players;
		std::string boxart;
	};

	struct MediaSettings
	{
		std::string imageSource;
		std::string thumbSource;
		std::string logoSource;
		bool scrapeTitleShot;
		bool scrapeFanart;
		bool scrapeBoxBack;
	};

	struct Result
	{
		std::vector<std::pair<int, std::string>> fields;
		std::vector<std::pair<int, std::pair<std::string, std::string>>> medias;
	};

	std::pair<std::string, bool> date(const std::string& value, const std::string& format);
	std::string resourcesDir(const std::string& cache);
	std::string resourceUrl(const std::string& endpoint, const std::string& apiKey);
	std::string imagesUrl(const std::string& apiKey, int32_t gameId);
	SearchRequest searchRequest(const std::string& apiKey, const std::string& nameOverride, const std::string& cleanName, const std::vector<std::string>& platforms);
	std::vector<std::pair<std::string, std::string>> dependencies(const std::string& json, const std::string& apiKey);
	int resourceWaitIterations();
	int resourcePollMs();
	std::vector<std::pair<int, std::pair<std::string, std::string>>> resources();
	std::vector<std::pair<int, std::string>> resultFields(const Game& game, bool hasGenres);
	bool result(const Game& game, const std::vector<std::pair<std::string, std::string>>& medias, const MediaSettings& settings, bool hasGenres, Result& out);
}   // namespace OldGamesDBRules
