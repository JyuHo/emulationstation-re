// The old C++ request, hash and result rules of ScreenScraper, copied from the files and commits below.
// Settings, FileData, SystemData and the network are replaced by plain values.

#include "reference/OldScreenScraperRules.h"

#include "es_rust.h"
#include "es_rust_http.h"
#include "es_rust_text.h"
#include "reference/Genres.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <ctime>

namespace OldScreenScraperRules
{
	const char* const API_BASE = "https://api.screenscraper.fr/api2";

	namespace
	{
		std::string urlEncode(const std::string& value)
		{
			std::string encoded;
			es_http_encode(Utils::RustText::view(value), &encoded, Utils::RustText::append);
			return encoded;
		}

		std::string extensionOf(const std::string& path)
		{
			return Utils::RustText::text(es_path_extension(Utils::RustText::view(path), true));
		}

		std::vector<std::pair<unsigned short, std::string>> arcadeSystems()
		{
			// es-app/src/PlatformId.cpp at tag v4.0.0 (991edc886), readArcadeSystems
			std::vector<std::pair<unsigned short, std::string>> systems;
			EsArcadeSystem system;
			while (es_arcade_system(systems.size(), &system))
				systems.push_back({ system.number, Utils::RustText::text(system.shortName) });
			return systems;
		}
	}   // namespace

	// es-app/src/scrapers/ScreenScraperConfig.cpp at tag v4.0.0 (991edc886),
	// ScreenScraperConfig::getGameSearchUrl; ScraperKeys and Settings are passed as values.
	std::string gameSearchUrl(const std::string& devLogin, const std::string& softName, const std::string& gameName, bool isSearch, const std::string& user, const std::string& password)
	{
		std::string ret = std::string(API_BASE) + "/jeuInfos.php?" + devLogin +
		    "&softname=" + urlEncode(softName) + "&output=xml" + "&romnom=" + urlEncode(gameName);

		if (isSearch)
		{
			ret = std::string(API_BASE) + "/jeuRecherche.php?" + devLogin +
			    "&softname=" + urlEncode(softName) + "&output=xml" + "&recherche=" + urlEncode(gameName);
		}

		if (!user.empty() && !password.empty())
			ret = ret + "&ssid=" + urlEncode(user) + "&sspassword=" + urlEncode(password);

		return ret;
	}

	// es-app/src/scrapers/ScreenScraperConfig.cpp at tag v4.0.0 (991edc886), ScreenScraperConfig::getUserInfoUrl
	std::string userInfoUrl(const std::string& devLogin, const std::string& softName, const std::string& user, const std::string& password)
	{
		std::string ret = std::string(API_BASE) + "/ssuserInfos.php?" + devLogin +
		    "&softname=" + urlEncode(softName) + "&output=xml";

		if (!user.empty() && !password.empty())
			ret = ret + "&ssid=" + urlEncode(user) + "&sspassword=" + urlEncode(password);

		return ret;
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	std::string fileSearchUrl(const std::string& devLogin, const std::string& softName, const std::string& displayName, const std::string& fileName, bool isDirectory, const std::string& user, const std::string& password)
	{
		std::string path;
		if (isDirectory)
			path = gameSearchUrl(devLogin, softName, displayName, false, user, password);
		else
			path = gameSearchUrl(devLogin, softName, fileName, false, user, password);

		path += "&romtype=rom";
		return path;
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	std::string searchName(const std::string& name)
	{
		std::string replaced = Utils::String::replace(name, "_", " ");
		replaced = Utils::String::replace(replaced, "-", " ");
		return replaced;
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	std::string overrideSearchUrl(const std::string& devLogin, const std::string& softName, const std::string& nameOverride, const std::string& user, const std::string& password)
	{
		const std::string name = searchName(nameOverride);
		return gameSearchUrl(devLogin, softName, name, true, user, password);
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	bool usesStoredMd5(uint64_t length)
	{
		return length > 1024 * 1024;
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	bool hashesFile(uint64_t length)
	{
		return length > 0 && length <= 131072 * 1024;
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	std::string hashQuery(const std::string& md5, const std::string& crc)
	{
		std::string out;
		if (!md5.empty())
		{
			out += "&md5=" + Utils::String::toUpper(md5);
			if (!crc.empty())
				out += "&crc=" + Utils::String::toUpper(crc);
		}
		return out;
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	std::string romtailleSuffix(uint64_t length)
	{
		return "&romtaille=" + std::to_string(length);
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	std::string platformSuffix(uint16_t platformId)
	{
		std::string out = "&systemeid=";
		out += urlEncode(std::to_string(platformId));
		return out;
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	QueryResult fileQuery(const std::string& basePath, const std::string& fullPath, const std::string& md5, const std::string& crc, FileHost& host)
	{
		std::string path = basePath;
		std::string fileNameToHash = fullPath;
		uint64_t length = host.fileSize(fileNameToHash);
		QueryResult result{ path, "", false };

		if (length > 1024 * 1024 && !md5.empty())
		{
			result.path += hashQuery(md5, crc);
		}
		else
		{
			if (host.hasContentFiles() && Utils::String::toLower(extensionOf(fileNameToHash)) == ".m3u")
			{
				std::string content;
				if (host.firstContentFile(content))
				{
					fileNameToHash = content;
					length = host.fileSize(fileNameToHash);
				}
			}

			if (length > 0 && length <= 131072 * 1024)
			{
				const std::string computed = host.hashFile(fileNameToHash, host.extractArchives());
				if (!computed.empty())
				{
					result.path += hashQuery(computed, crc);
					result.md5 = computed;
					result.hasMd5 = true;
				}
			}
		}

		result.path += "&romtaille=" + std::to_string(length);
		return result;
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	PlatformRequests platformRequests(const std::string& basePath, const std::vector<std::string>& numbers)
	{
		std::string path = basePath;
		std::vector<unsigned short> p_ids;
		PlatformRequests result;

		for (size_t index = 0; index < numbers.size(); ++index)
		{
			const std::string& number = numbers[index];
			if (!number.empty())
				p_ids.push_back(static_cast<unsigned short>(Utils::String::toInteger(number)));
			else
			{
				result.warnings.push_back(index);
				result.urls.push_back(path);
			}
		}

		std::sort(p_ids.begin(), p_ids.end());
		auto last = std::unique(p_ids.begin(), p_ids.end());
		p_ids.erase(last, p_ids.end());

		for (const auto platform : p_ids)
		{
			path += "&systemeid=";
			path += urlEncode(std::to_string(platform));
			result.urls.push_back(path);
		}
		return result;
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), ScreenScraperScraper::getThreadCount
	int usableThreads(const std::string& xml)
	{
		const int threads = es_screen_scraper_threads(Utils::RustText::view(xml));
		if (threads > 0)
			return threads;
		return 1;
	}

	// es-app/src/scrapers/ScreenScraperScraper.cpp at tag v4.0.0 (991edc886), ScreenScraperScraper::getThreadCount
	std::string threadError(const std::string& message)
	{
		std::string result = message;
		result = Utils::String::trim(Utils::String::replace(result, "<br>", "\r\n"));
		return result;
	}

	// es-app/src/scrapers/ScreenScraperGame.cpp at tag v4.0.0 (991edc886), ScreenScraperRequest::process
	int responseKind(const std::string& response)
	{
		if (response.empty())
			return 0;   // Empty
		if (response.rfind("<html", 0) == 0)
			return 1;   // Html
		return 2;       // Content
	}

	// Utils::Time::DateTime(Utils::Time::stringToTime(value, format)) at tag v4.0.0 (991edc886)
	std::pair<std::string, bool> date(const std::string& value, const std::string& format)
	{
		const EsDate parsed = es_date_parse(Utils::RustText::view(value), Utils::RustText::view(format));
		tm timeStruct{};
		timeStruct.tm_year = parsed.year;
		timeStruct.tm_mon = parsed.month;
		timeStruct.tm_mday = parsed.day;
		timeStruct.tm_hour = parsed.hour;
		timeStruct.tm_min = parsed.minute;
		timeStruct.tm_sec = parsed.second;
		timeStruct.tm_isdst = -1;
		time_t time = mktime(&timeStruct);
		time = time < 0 ? 0 : time;
		const tm local = *localtime(&time);
		const EsDate fields{ local.tm_year, local.tm_mon, local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec };
		std::string iso;
		es_date_format(fields, Utils::RustText::view("%Y%m%dT%H%M%S"), &iso, Utils::RustText::append);
		return { iso, time != 0 };
	}

	// es-app/src/scrapers/ScreenScraperGame.cpp at tag v4.0.0 (991edc886), addGame and appendArcadeVersion,
	// with Settings, Genres and the date host replaced by plain values.
	Result result(const Game& game, const std::vector<Media>& medias, const std::vector<uint8_t>& mediaIds, bool scrapeRatings, bool scrapePadToKey,
	    const std::string& arcadeFullName, bool hasGenres)
	{
		// MetaDataId values of v4.0.0 (991edc886)
		enum
		{
			Name = 0,
			Desc = 2,
			Image = 5,
			Rating = 9,
			ReleaseDate = 10,
			Developer = 11,
			Publisher = 12,
			Genre = 13,
			ArcadeSystemName = 14,
			Players = 15,
			KidGame = 18,
			FanArt = 26,
			TitleShot = 27,
			Manual = 30,
			BoxArt = 31,
			Wheel = 32,
			Mix = 33,
			ScraperId = 36,
			BoxBack = 37,
			GenreIds = 39,
			Family = 40,
			Bezel = 41,
		};

		std::string name = game.name;
		// appendArcadeVersion: append the suffix of the arcaderoms.xml name
		const auto posFull = arcadeFullName.find('(');
		if (posFull != std::string::npos && name.find('(') == std::string::npos)
			name = name + " " + arcadeFullName.substr(posFull);

		Result out;
		out.fields.push_back({ ScraperId, game.id });
		out.fields.push_back({ Name, name });
		out.fields.push_back({ Players, game.players });

		std::string rating;
		es_screen_scraper_rating(scrapeRatings, game.hasNote, game.note, &rating, Utils::RustText::append);
		out.fields.push_back({ Rating, rating });

		auto setIfKnown = [&](int id, const std::string& value)
		{
			if (!value.empty())
				out.fields.push_back({ id, value });
		};
		setIfKnown(Desc, game.description);
		setIfKnown(Family, game.family);
		setIfKnown(Developer, game.developer);
		setIfKnown(Publisher, game.publisher);

		setIfKnown(Genre, game.genre);
		if (!game.genreIds.empty())
			out.fields.push_back({ GenreIds, game.genreIds });
		else if (!game.genre.empty() && hasGenres)
		{
			const std::string ids = Reference::Genres::convertGenreToGenreIds(game.genre);
			if (!ids.empty())
				out.fields.push_back({ GenreIds, ids });
		}
		if (game.forAdults)
			out.fields.push_back({ KidGame, "false" });

		if (!game.releaseDate.empty())
		{
			const std::pair<std::string, bool> parsed = date(game.releaseDate, game.releaseDate.size() > 4 ? "%Y-%m-%d" : "%Y");
			out.fields.push_back({ ReleaseDate, parsed.first });
		}

		for (const auto& system : arcadeSystems())
			if (system.first == game.system)
				out.fields.push_back({ ArcadeSystemName, system.second });

		out.p2k = scrapePadToKey ? game.keys : "";

		for (const Media& media : medias)
		{
			if (media.source < mediaIds.size())
				out.medias.push_back({ mediaIds[media.source], { media.url, media.extension } });
		}

		return out;
	}
}   // namespace OldScreenScraperRules
