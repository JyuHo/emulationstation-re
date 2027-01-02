// The old C++ request and result rules of ArcadeDB, copied from the files and commits below.
// SystemData and Settings are replaced by plain values.

#include "reference/OldArcadeDBRules.h"

#include "es_rust_http.h"
#include "es_rust_text.h"
#include "reference/Genres.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <ctime>
#include <map>

namespace OldArcadeDBRules
{
	const char* const API_URL = "https://adb.arcadeitalia.net";

	namespace
	{
		std::string urlEncode(const std::string& value)
		{
			std::string encoded;
			es_http_encode(Utils::RustText::view(value), &encoded, Utils::RustText::append);
			return encoded;
		}

		int findMediaIndex(const std::string& scrapeSource)
		{
			// es-app/src/scrapers/ArcadeDBData.cpp at parent of 8e60687a2, ArcadeDB::findMedia
			static const std::map<std::string, int> sources = {
				{ "ss", 0 }, { "mixrbv", 0 }, { "mixrbv1", 0 }, { "mixrbv2", 0 },
				{ "sstitle", 1 }, { "box-2D", 2 }, { "box-3D", 2 },
				{ "wheel", 3 }, { "wheel-hd", 3 }, { "marquee", 3 }, { "video", 4 }
			};
			auto it = sources.find(scrapeSource);
			return it == sources.cend() ? -1 : it->second;
		}

		std::string findMedia(const Game& game, const std::string& scrapeSource)
		{
			const int index = findMediaIndex(scrapeSource);
			return index < 0 ? "" : game.medias[index];
		}
	}   // namespace

	// es-app/src/scrapers/ArcadeDBJSONScraper.cpp at tag v4.0.0 (991edc886), ArcadeDBScraper::isSupportedPlatform
	bool supportsPlatform(bool hasSystem, const std::string& systemName, bool hasArcade, bool hasNeogeo, bool hasLcdGames)
	{
		if (hasSystem && systemName == "teknoparrot")
			return false;

		return hasSystem && (hasArcade || hasNeogeo || hasLcdGames);
	}

	// es-app/src/scrapers/ArcadeDBJSONScraper.cpp at tag v4.0.0 (991edc886), ArcadeDBScraper::generateRequests
	// The file path is replaced by its stem.
	std::string cleanName(const std::string& nameOverride, const std::string& stem)
	{
		std::string cleanName = nameOverride;
		if (!cleanName.empty())
		{
			cleanName = Utils::String::replace(cleanName, " ", "");
			cleanName = Utils::String::replace(cleanName, ".", "");
		}
		else
		{
			cleanName = Utils::String::removeParenthesis(stem);
			cleanName = Utils::String::replace(cleanName, " ", "");
			cleanName = Utils::String::replace(cleanName, ".", "");
		}
		return cleanName;
	}

	// es-app/src/scrapers/ArcadeDBJSONScraper.cpp at tag v4.0.0 (991edc886), ArcadeDBScraper::generateRequests
	std::string searchUrl(const std::string& nameOverride, const std::string& stem)
	{
		std::string path = "https://adb.arcadeitalia.net";
		const std::string clean = cleanName(nameOverride, stem);
		path += "/service_scraper.php?ajax=query_mame&lang=en&use_parent=1&game_name=" + urlEncode(clean);
		return path;
	}

	// es-app/src/scrapers/ArcadeDBData.cpp at parent of 8e60687a2, ArcadeDB::findMedia
	int mediaIndex(const std::string& source)
	{
		return findMediaIndex(source);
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

	// es-app/src/scrapers/ArcadeDBJSONScraper.cpp at tag v4.0.0 (991edc886), processGame, and the old media
	// selection of ArcadeDBJSONScraper.cpp at parent of 8e60687a2 (ArcadeDBMedia.cpp style code)
	Result result(const Game& game, const MediaSettings& settings, bool hasGenres)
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
			Image = 5,
			Thumbnail = 8,
			Marquee = 7,
			TitleShot = 27,
			Video = 6,
		};

		Result out;
		out.fields.push_back({ Name, game.name });
		out.fields.push_back({ Desc, game.description });
		if (!game.year.empty())
		{
			const std::pair<std::string, bool> parsed = date(game.year, "%Y");
			out.fields.push_back({ ReleaseDate, parsed.first });
		}
		out.fields.push_back({ Developer, game.manufacturer });
		out.fields.push_back({ Publisher, game.manufacturer });
		if (!game.genre.empty())
		{
			out.fields.push_back({ Genre, game.genre });
			if (hasGenres)
			{
				const std::string ids = Reference::Genres::convertGenreToGenreIds(game.genre);
				if (!ids.empty())
					out.fields.push_back({ GenreIds, ids });
			}
		}
		out.fields.push_back({ Players, game.players });
		out.fields.push_back({ Rating, "-1" });

		auto add = [&](int id, const std::string& art, const char* format)
		{
			if (!art.empty())
				out.medias.push_back({ id, { art, format } });
		};

		add(Image, findMedia(game, settings.imageSource), ".png");
		if (!settings.thumbSource.empty() && settings.thumbSource != settings.imageSource)
			add(Thumbnail, findMedia(game, settings.thumbSource), ".png");
		if (!settings.logoSource.empty())
			add(Marquee, findMedia(game, settings.logoSource), ".png");
		if (settings.scrapeTitleShot)
			add(TitleShot, findMedia(game, "sstitle"), ".png");
		if (settings.scrapeVideos)
			add(Video, findMedia(game, "video"), "");
		return out;
	}
}   // namespace OldArcadeDBRules
