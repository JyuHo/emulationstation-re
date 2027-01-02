#pragma once

// The old C++ request and result rules of HfsDB, copied from the files and commits named in the .cpp.
// Settings, SystemData and FileData are replaced by plain values.

#include "reference/HfsDB.h"

#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace OldHfsDBRules
{
	extern const char* const API_BASE;

	struct TokenRequest
	{
		std::string url;
		std::string body;
		std::string authorization;
	};

	struct Game
	{
		int system = -1;
		std::string name;
		std::string description;
		std::string developer;
		std::string publisher;
		std::string genre;
		std::string players;
		std::string releaseDates[4];
		std::string medias[10];
	};

	struct MediaSettings
	{
		std::string imageSource;
		std::string thumbSource;
		std::string logoSource;
		bool scrapeTitleShot;
		bool scrapeVideos;
		bool scrapeManual;
		bool scrapeFanart;
		bool scrapeBoxBack;
	};

	struct Result
	{
		std::vector<std::pair<int, std::string>> fields;
		std::vector<std::pair<int, std::pair<std::string, std::string>>> medias;
	};

	bool tokenRequest(const std::string& login, TokenRequest& out);
	std::string authorization(const std::string& token);
	std::string cleanName(const std::string& nameOverride, const std::string& stem);
	std::vector<std::string> searchUrls(const std::string& nameOverride, const std::string& stem, const std::vector<std::string>& platformNumbers, bool isArcade);
	std::string language(const std::string& locale);
	bool stopsAfterFirst(const std::string& url);
	int mediaIndex(const std::string& source);
	std::pair<std::string, bool> date(const std::string& value, const std::string& format);
	bool result(const Game& game, bool arcadeGame, const MediaSettings& settings, Result& out);
}   // namespace OldHfsDBRules
