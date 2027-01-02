// The old C++ request and result rules of HfsDB, copied from the files and commits below.
// Settings, SystemData and FileData are replaced by plain values.

#include "reference/OldHfsDBRules.h"

#include "es_rust.h"
#include "es_rust_http.h"
#include "es_rust_text.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <ctime>
#include <map>

namespace OldHfsDBRules
{
	const char* const API_BASE = "https://db.hfsplay.fr/api/v1/";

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

		int findMediaIndex(const std::string& scrapeSource)
		{
			// es-app/src/scrapers/HfsDBData.cpp at tag v4.0.0 (991edc886), HfsDB::findMedia
			static const std::map<std::string, int> sources = {
				{ "ss", 0 }, { "mixrbv", 0 }, { "mixrbv1", 0 }, { "mixrbv2", 0 },
				{ "sstitle", 1 }, { "box-2D", 2 }, { "box-3D", 3 }, { "wheel", 4 }, { "wheel-hd", 4 },
				{ "marquee", 5 }, { "video", 6 }, { "manual", 7 }, { "fanart", 8 }, { "box-2D-back", 9 }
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

	// es-app/src/scrapers/HfsDBScraper.cpp at tag v4.0.0 (991edc886), HfsDBScraper::ensureToken
	bool tokenRequest(const std::string& login, TokenRequest& out)
	{
		if (login.empty())
			return false;

		auto idx = login.find(":");
		if (idx == std::string::npos)
			return false;   // Bad format ?

		std::string user = login.substr(0, idx);
		std::string pass = login.substr(idx + 1);

		std::string basicAuth;
		es_http_base64(Utils::RustText::view(login), &basicAuth, Utils::RustText::append);

		out.url = "https://db.hfsplay.fr/api/v1/auth/token";
		out.body = "&username=" + urlEncode(user) + "&password=" + urlEncode(pass);
		out.authorization = "Authorization: Basic " + basicAuth;
		return true;
	}

	// es-app/src/scrapers/HfsDBScraper.cpp at tag v4.0.0 (991edc886), HfsDBScraper::generateRequests
	std::string authorization(const std::string& token)
	{
		return "Authorization: Token " + token;
	}

	// es-app/src/scrapers/HfsDBScraper.cpp at tag v4.0.0 (991edc886), HfsDBScraper::generateRequests
	std::string cleanName(const std::string& nameOverride, const std::string& stem)
	{
		std::string clean = nameOverride;
		if (clean.empty())
			clean = Utils::String::removeParenthesis(stem);
		return clean;
	}

	// es-app/src/scrapers/HfsDBScraper.cpp at tag v4.0.0 (991edc886), HfsDBScraper::generateRequests
	std::vector<std::string> searchUrls(const std::string& nameOverride, const std::string& stem, const std::vector<std::string>& platformNumbers, bool isArcade)
	{
		std::string path = "https://db.hfsplay.fr/api/v1/";
		const std::string cleanNameValue = cleanName(nameOverride, stem);
		std::vector<std::string> urls;
		bool useMd5 = false;

		if (nameOverride.length() == 0)
		{
			if (isArcade)
			{
				urls.push_back(path + "games?medias__description=" + urlEncode(cleanNameValue) + "&system_id=29794");
				useMd5 = true;
			}
		}

		if (!useMd5)
		{
			if (!isArcade)
			{
				if (!platformNumbers.empty())
				{
					for (const std::string& numbers : platformNumbers)
					{
						for (const auto& plaformId : Utils::String::split(numbers, ',', true))
							urls.push_back(path + "games?search=" + urlEncode(cleanNameValue) + "&system=" + urlEncode(Utils::String::trim(plaformId)) + "&limit=25");
					}
				}
			}

			if (urls.size() == 0)
				urls.push_back(path + "games?search=" + urlEncode(cleanNameValue) + "&limit=25");
		}

		return urls;
	}

	// es-app/src/scrapers/HfsDBRequest.cpp at tag v4.0.0 (991edc886), HfsDBRequest::process
	// EsLocale::language() is replaced by the given locale.
	std::string language(const std::string& locale)
	{
		std::string language = locale;
		const auto divider = language.find('_');
		if (language.empty())
			language = "en";
		else if (divider != std::string::npos)
			language = Utils::String::toLower(language.substr(0, divider));
		return language;
	}

	// es-app/src/scrapers/HfsDBRequest.cpp at tag v4.0.0 (991edc886), HfsDBRequest::process
	bool stopsAfterFirst(const std::string& url)
	{
		return url.find("medias__description=") != std::string::npos;
	}

	// es-app/src/scrapers/HfsDBData.cpp at tag v4.0.0 (991edc886), HfsDB::findMedia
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

	// What MetaDataList::get gives back after MetaDataList::set: without the blanks around the text,
	// when it has some on both sides (without_spaces in rust/es-utils/src/metadata.rs at tag v4.0.0)
	bool isStoredEmpty(const std::string& value)
	{
		return value.find_first_not_of(" \t\r\n") == std::string::npos;
	}

	// es-app/src/scrapers/HfsDBGame.cpp and HfsDBMedia.cpp at tag v4.0.0 (991edc886) / parent of 94ef302be
	bool result(const Game& game, bool arcadeGame, const MediaSettings& settings, Result& out)
	{
		// HfsDBGame.cpp: if (arcadeGame && es_hfsdb_is_home_system(game.system)) return;
		if (arcadeGame && es_hfsdb_is_home_system(game.system))
			return false;

		// MetaDataId values of v4.0.0 (991edc886)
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
			Image = 5,
			Thumbnail = 8,
			Marquee = 7,
			TitleShot = 27,
			Video = 6,
			Manual = 30,
			FanArt = 26,
			BoxBack = 37,
		};

		out.fields.clear();
		out.fields.push_back({ Name, game.name });
		out.fields.push_back({ Desc, game.description });
		out.fields.push_back({ Developer, game.developer });
		out.fields.push_back({ Publisher, game.publisher });
		out.fields.push_back({ Genre, game.genre });
		out.fields.push_back({ Players, game.players });

		for (const std::string& release : game.releaseDates)
		{
			const std::pair<std::string, bool> parsed = date(release, "%Y-%m-%dT%H:%M:%S");
			if (!release.empty() && parsed.second)
			{
				out.fields.push_back({ ReleaseDate, parsed.first });
				break;
			}
		}

		out.fields.push_back({ Rating, "-1" });

		out.medias.clear();
		auto add = [&](int id, const std::string& art, bool withExtension)
		{
			if (!art.empty())
				out.medias.push_back({ id, { art, withExtension ? extensionOf(art) : "" } });
		};

		add(Image, findMedia(game, settings.imageSource), true);
		if (!settings.thumbSource.empty() && settings.thumbSource != settings.imageSource)
			add(Thumbnail, findMedia(game, settings.thumbSource), true);
		if (!settings.logoSource.empty())
			add(Marquee, findMedia(game, settings.logoSource), true);
		if (settings.scrapeTitleShot)
			add(TitleShot, findMedia(game, "sstitle"), true);
		if (settings.scrapeVideos)
			add(Video, findMedia(game, "video"), false);
		if (settings.scrapeManual)
			add(Manual, findMedia(game, "manual"), false);
		if (settings.scrapeFanart)
			add(FanArt, findMedia(game, "fanart"), true);
		if (settings.scrapeBoxBack)
			add(BoxBack, findMedia(game, "box-2D-back"), false);

		// HfsDBGame.cpp: if (!result.mdl.get(MetaDataId::Desc).empty() || !result.urls.empty())
		return !isStoredEmpty(game.description) || !out.medias.empty();
	}
}   // namespace OldHfsDBRules
