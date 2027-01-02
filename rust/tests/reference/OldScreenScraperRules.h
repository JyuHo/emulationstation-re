#pragma once

// The old C++ request, hash and result rules of ScreenScraper, copied from the files and commits named in the .cpp.
// Settings, FileData, SystemData and the network are replaced by plain values.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace OldScreenScraperRules
{
	extern const char* const API_BASE;

	struct PlatformRequests
	{
		std::vector<size_t> warnings;
		std::vector<std::string> urls;
	};

	struct FileHost
	{
		virtual ~FileHost() = default;
		virtual uint64_t fileSize(const std::string& path) = 0;
		virtual bool hasContentFiles() = 0;
		virtual bool firstContentFile(std::string& out) = 0;
		virtual bool extractArchives() = 0;
		virtual std::string hashFile(const std::string& path, bool extractArchives) = 0;
	};

	struct QueryResult
	{
		std::string path;
		std::string md5;
		bool hasMd5 = false;
	};

	struct Game
	{
		std::string id;
		std::string name;
		std::string description;
		std::string genre;
		std::string genreIds;
		std::string family;
		std::string releaseDate;
		std::string developer;
		std::string publisher;
		std::string players;
		std::string keys;
		int32_t system = -1;
		int32_t note = 0;
		bool hasNote = false;
		bool forAdults = false;
	};

	struct Media
	{
		size_t source = 0;
		std::string url;
		std::string extension;
	};

	struct Result
	{
		std::vector<std::pair<int, std::string>> fields;
		std::vector<std::pair<int, std::pair<std::string, std::string>>> medias;
		std::string p2k;
	};

	std::string gameSearchUrl(const std::string& devLogin, const std::string& softName, const std::string& gameName, bool isSearch, const std::string& user, const std::string& password);
	std::string userInfoUrl(const std::string& devLogin, const std::string& softName, const std::string& user, const std::string& password);
	std::string fileSearchUrl(const std::string& devLogin, const std::string& softName, const std::string& displayName, const std::string& fileName, bool isDirectory, const std::string& user, const std::string& password);
	std::string overrideSearchUrl(const std::string& devLogin, const std::string& softName, const std::string& nameOverride, const std::string& user, const std::string& password);
	std::string searchName(const std::string& name);
	bool usesStoredMd5(uint64_t length);
	bool hashesFile(uint64_t length);
	std::string hashQuery(const std::string& md5, const std::string& crc);
	std::string romtailleSuffix(uint64_t length);
	std::string platformSuffix(uint16_t platformId);
	QueryResult fileQuery(const std::string& basePath, const std::string& fullPath, const std::string& md5, const std::string& crc, FileHost& host);
	PlatformRequests platformRequests(const std::string& basePath, const std::vector<std::string>& numbers);
	int usableThreads(const std::string& xml);
	std::string threadError(const std::string& message);
	int responseKind(const std::string& response);
	std::pair<std::string, bool> date(const std::string& value, const std::string& format);
	Result result(const Game& game, const std::vector<Media>& medias, const std::vector<uint8_t>& mediaIds, bool scrapeRatings, bool scrapePadToKey,
	    const std::string& arcadeFullName, bool hasGenres);
}   // namespace OldScreenScraperRules
