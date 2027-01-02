#pragma once

// The old C++ request and result rules of ArcadeDB, copied from the files and commits named in the .cpp.
// SystemData and Settings are replaced by plain values.

#include <string>
#include <utility>
#include <vector>

namespace OldArcadeDBRules
{
	extern const char* const API_URL;

	struct Game
	{
		std::string name;
		std::string description;
		std::string year;
		std::string manufacturer;
		std::string genre;
		std::string players;
		std::string medias[5];
	};

	struct MediaSettings
	{
		std::string imageSource;
		std::string thumbSource;
		std::string logoSource;
		bool scrapeTitleShot;
		bool scrapeVideos;
	};

	struct Result
	{
		std::vector<std::pair<int, std::string>> fields;
		std::vector<std::pair<int, std::pair<std::string, std::string>>> medias;
	};

	bool supportsPlatform(bool hasSystem, const std::string& systemName, bool hasArcade, bool hasNeogeo, bool hasLcdGames);
	std::string cleanName(const std::string& nameOverride, const std::string& stem);
	std::string searchUrl(const std::string& nameOverride, const std::string& stem);
	int mediaIndex(const std::string& source);
	std::pair<std::string, bool> date(const std::string& value, const std::string& format);
	Result result(const Game& game, const MediaSettings& settings, bool hasGenres);
}   // namespace OldArcadeDBRules
