// The old C++ request, resource and result rules of TheGamesDB, copied from the files and commits below.
// Plain structures replace Settings, SystemData and FileData.

#include "reference/OldGamesDBRules.h"

#include "es_rust_http.h"
#include "es_rust_text.h"
#include "reference/Genres.h"
#include "reference/GamesDB.h"
#include "utils/RustText.h"

#include <ctime>
#include <map>

namespace OldGamesDBRules
{
	namespace
	{
		const int MAX_WAIT_MS = 90000;
		const int POLL_TIME_MS = 500;

		// HttpReq::urlEncode of es-core/src/HttpReq.cpp at tag v4.0.0 (991edc886)
		std::string urlEncode(const std::string& value)
		{
			std::string encoded;
			es_http_encode(Utils::RustText::view(value), &encoded, Utils::RustText::append);
			return encoded;
		}

		// Utils::FileSystem::getGenericPath of es-core/src/utils/FileSystemPath.cpp at tag v4.0.0 (991edc886)
		std::string genericPath(const std::string& value)
		{
			std::string out;
			es_path_generic(Utils::RustText::view(value), &out, Utils::RustText::append);
			return out;
		}

		// es-app/src/scrapers/GamesDBResult.cpp at parent of 1c3eb7fe4 (before the media selection was ported)
		std::string mediaType(const std::string& imageSource)
		{
			if (imageSource == "ss" || imageSource == "mixrbv2" || imageSource == "mixrbv1" || imageSource == "mixrbv")
				return "screenshot";
			if (imageSource == "sstitle")
				return "titlescreen";
			if (imageSource == "box-2D" || imageSource == "box-3D")
				return "boxart";
			if (imageSource == "wheel" || imageSource == "marquee" || imageSource == "wheel-hd")
				return "clearlogo";

			return imageSource;
		}

		std::string findMedia(const std::map<std::string, std::string>& medias, const std::string& imageSource)
		{
			auto it = medias.find(mediaType(imageSource));
			return it == medias.cend() ? "" : it->second;
		}

		void applyMediaUrls(const std::map<std::string, std::string>& medias, const MediaSettings& settings,
		    std::vector<std::pair<int, std::pair<std::string, std::string>>>& urls)
		{
			// MetaDataId values of v4.0.0 (991edc886)
			enum
			{
				Image = 5,
				Thumbnail = 8,
				Marquee = 7,
				TitleShot = 27,
				FanArt = 26,
				BoxBack = 37,
			};

			auto art = findMedia(medias, settings.imageSource);
			if (!art.empty())
				urls.push_back({ Image, { art, "" } });

			if (!settings.thumbSource.empty() && settings.thumbSource != settings.imageSource)
			{
				auto thumb = findMedia(medias, settings.thumbSource);
				if (!thumb.empty())
					urls.push_back({ Thumbnail, { thumb, "" } });
			}

			if (!settings.logoSource.empty())
			{
				auto logo = findMedia(medias, settings.logoSource);
				if (!logo.empty())
					urls.push_back({ Marquee, { logo, "" } });
			}

			if (settings.scrapeTitleShot)
			{
				auto title = findMedia(medias, "sstitle");
				if (!title.empty())
					urls.push_back({ TitleShot, { title, "" } });
			}

			if (settings.scrapeFanart)
			{
				auto fanart = findMedia(medias, "fanart");
				if (!fanart.empty())
					urls.push_back({ FanArt, { fanart, "" } });
			}

			if (settings.scrapeBoxBack)
			{
				auto back = findMedia(medias, "box-2D-back");
				if (!back.empty())
					urls.push_back({ BoxBack, { back, "" } });
			}
		}
	}   // namespace

	// es-app/src/scrapers/GamesDBJSONScraperResources.cpp at tag v4.0.0 (991edc886), resourcesDir
	std::string resourcesDir(const std::string& cache)
	{
		return genericPath(cache + "/scrapers");
	}

	// es-app/src/scrapers/GamesDBJSONScraperResources.cpp at tag v4.0.0 (991edc886), prepare
	std::string resourceUrl(const std::string& endpoint, const std::string& apiKey)
	{
		return "https://api.thegamesdb.net/v1" + endpoint + "?apikey=" + urlEncode(apiKey);
	}

	// es-app/src/scrapers/GamesDBJSONRequest.cpp at tag v4.0.0 (991edc886), preProcess
	std::string imagesUrl(const std::string& apiKey, int32_t gameId)
	{
		const std::string game = std::to_string(gameId);
		return "https://api.thegamesdb.net/v1/Games/Images?apikey=" + apiKey + "&games_id=" + game;
	}

	// es-app/src/scrapers/GamesDBJSONScraper.cpp at tag v4.0.0 (991edc886), generateRequests
	// SystemData platforms are replaced by the platform numbers of the system.
	SearchRequest searchRequest(const std::string& apiKey, const std::string& nameOverride, const std::string& cleanNameInput, const std::vector<std::string>& platforms)
	{
		std::string path = "https://api.thegamesdb.net/v1";
		bool usingGameID = false;
		const std::string key = std::string("apikey=") + apiKey;
		std::string cleanName = nameOverride;

		if (!cleanName.empty() && cleanName.substr(0, 3) == "id:")
		{
			std::string gameID = cleanName.substr(3);
			path += "/Games/ByGameID?" + key +
			    "&fields=players,publishers,genres,overview,last_updated,rating,"
			    "platform,coop,youtube,os,processor,ram,hdd,video,sound,alternates&"
			    "include=boxart&id=" +
			    urlEncode(gameID);
			usingGameID = true;
		}
		else
		{
			if (cleanName.empty())
				cleanName = cleanNameInput;

			path += "/Games/ByGameName?" + key +
			    "&fields=players,publishers,genres,overview,last_updated,rating,"
			    "platform,coop,youtube,os,processor,ram,hdd,video,sound,alternates&"
			    "include=boxart&name=" +
			    urlEncode(cleanName);
		}

		if (!usingGameID && !platforms.empty())
		{
			std::string platformQueryParam;
			bool first = true;
			platformQueryParam += "&filter%5Bplatform%5D=";
			for (const std::string& numbers : platforms)
			{
				if (!numbers.empty())
				{
					if (!first)
						platformQueryParam += ",";

					platformQueryParam += urlEncode(numbers);
					first = false;
				}
			}
			path += platformQueryParam;
		}

		return { path, usingGameID };
	}

	// es-app/src/scrapers/GamesDBJSONRequest.cpp at tag v4.0.0 (991edc886), preProcess
	std::vector<std::pair<std::string, std::string>> dependencies(const std::string& json, const std::string& apiKey)
	{
		std::vector<std::pair<std::string, std::string>> list;
		for (const int id : OldGamesDB::ids(json))
		{
			const std::string game = std::to_string(id);
			list.push_back({ game, imagesUrl(apiKey, id) });
		}
		return list;
	}

	// es-app/src/scrapers/GamesDBJSONScraperResources.cpp at tag v4.0.0 (991edc886)
	int resourceWaitIterations()
	{
		return MAX_WAIT_MS / POLL_TIME_MS;
	}

	int resourcePollMs()
	{
		return POLL_TIME_MS;
	}

	std::vector<std::pair<int, std::pair<std::string, std::string>>> resources()
	{
		// GamesDB::Kind values of v4.0.0 (991edc886): Developers, Publishers, Genres
		return {
			{ 0, { "gamesdb_developers.json", "/Developers" } },
			{ 1, { "gamesdb_publishers.json", "/Publishers" } },
			{ 2, { "gamesdb_genres.json", "/Genres" } },
		};
	}

	// Utils::Time::DateTime(Utils::Time::stringToTime(value, format)) at tag v4.0.0 (991edc886), as called by
	// ScreenScraper/DB result builders through ScraperDate.cpp. The date parser and formatter were already in
	// Rust at v4.0.0 (es_date_parse / es_date_format).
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

	// es-app/src/scrapers/GamesDBResult.cpp at tag v4.0.0 (991edc886), GamesDB::toResult
	std::vector<std::pair<int, std::string>> resultFields(const Game& game, bool hasGenres)
	{
		enum
		{
			Name = 0,
			Desc = 2,
			Rating = 9,
			ReleaseDate = 10,
			Developer = 11,
			Publisher = 12,
			Genre = 13,
			Players = 15,
			GenreIds = 39,
		};

		std::vector<std::pair<int, std::string>> fields;
		fields.push_back({ Name, game.name });
		fields.push_back({ Desc, game.description });
		if (!game.releaseDate.empty())
		{
			const std::pair<std::string, bool> parsed = date(game.releaseDate, "%Y-%m-%d");
			fields.push_back({ ReleaseDate, parsed.first });
		}
		fields.push_back({ Developer, game.developer });
		fields.push_back({ Publisher, game.publisher });
		std::string genreIds;
		if (!game.genre.empty())
		{
			fields.push_back({ Genre, game.genre });
			if (hasGenres)
				genreIds = Reference::Genres::convertGenreToGenreIds(game.genre);
		}
		if (!genreIds.empty())
			fields.push_back({ GenreIds, genreIds });
		fields.push_back({ Players, game.players });
		fields.push_back({ Rating, "-1" });
		return fields;
	}

	// What MetaDataList::get gives back after MetaDataList::set: without the blanks around the text,
	// when it has some on both sides (without_spaces in rust/es-utils/src/metadata.rs at tag v4.0.0)
	bool isStoredEmpty(const std::string& value)
	{
		return value.find_first_not_of(" \t\r\n") == std::string::npos;
	}

	// es-app/src/scrapers/GamesDBResult.cpp at parent of 1c3eb7fe4 (media selection) and tag v4.0.0
	// (991edc886) (fields and the filtering done in GamesDBJSONRequest::process)
	bool result(const Game& game, const std::vector<std::pair<std::string, std::string>>& mediaList, const MediaSettings& settings, bool hasGenres, Result& out)
	{
		std::map<std::string, std::string> medias;
		for (const auto& [kind, url] : mediaList)
			medias[kind] = url;

		out.fields = resultFields(game, hasGenres);
		out.medias.clear();
		applyMediaUrls(medias, settings, out.medias);

		// GamesDBJSONRequest::process: if (!result.mdl.get(MetaDataId::Desc).empty() || !result.urls.empty())
		return !isStoredEmpty(game.description) || !out.medias.empty();
	}
}   // namespace OldGamesDBRules
