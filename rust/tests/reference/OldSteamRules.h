#pragma once

// The old C++ rules of the Steam scraper, copied from the files named in the .cpp.
// FileData, SystemData, Settings and file access are replaced by plain values.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace OldSteamRules
{
	const unsigned long long MAX_LAUNCHER_SIZE = 16384;
	const size_t MAX_MANUAL_RESULTS = 8;

	struct Query
	{
		uint32_t appId = 0;
		std::string title;
	};

	struct RequestOptions
	{
		bool verifySsl;
		bool acceptCompressed;
	};

	bool supportsPlatform(bool hasPc, bool hasMoonlight);
	bool isLauncher(const std::string& extension);
	uint32_t launcherAppId(const std::string& extension, const std::string& stem, const std::string& content);
	Query query(const std::string& nameOverride, const std::string& stem, const std::string& gameName, uint32_t appId);
	std::string searchUrl(const std::string& title);
	std::string itemsUrl(const std::vector<uint32_t>& appIds, const std::string& locale);
	size_t searchCount(bool isManual);
	// result: 0 without search title, 1 without games, 2 with the address of the items
	uint8_t searchDependencies(const std::string& response, const std::string& title, bool isManual, const std::string& locale, std::vector<uint32_t>& ids, std::string& url);
	bool usesItemsDependency(const std::string& title);
	RequestOptions requestOptions();
	std::vector<std::pair<int, std::string>> resultFields(const std::string& name, const std::string& description, const std::string& developer,
	    const std::string& publisher, const std::string& genre, const std::string& releaseDate, const std::string& players, float rating,
	    bool scrapeRatings, bool hasGenres);
}   // namespace OldSteamRules
