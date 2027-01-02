// The old C++ rules of the Steam scraper, copied from the files and tag named below.
// FileData, SystemData, Settings and file access are replaced by plain values.

#include "reference/OldSteamRules.h"

#include "reference/Genres.h"
#include "reference/SteamStoreData.h"
#include "es_rust_http.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <vector>

namespace OldSteamRules
{
	namespace
	{
		// HttpReq::urlEncode of es-core/src/HttpReq.cpp at tag v4.0.0 (991edc886)
		std::string urlEncode(const std::string& value)
		{
			std::string encoded;
			es_http_encode(Utils::RustText::view(value), &encoded, Utils::RustText::append);
			return encoded;
		}
	}   // namespace

	// es-app/src/scrapers/SteamScraperCommon.cpp at tag v4.0.0 (991edc886), SteamScraperCommon::isSupportedPlatform
	bool supportsPlatform(bool hasPc, bool hasMoonlight)
	{
		return hasPc || hasMoonlight;
	}

	// es-app/src/scrapers/SteamScraperCommon.cpp at tag v4.0.0 (991edc886), launcherAppId (extension check)
	bool isLauncher(const std::string& extension)
	{
		const std::string lower = Utils::String::toLower(extension);
		return lower == ".steam" || lower == ".url" || lower == ".desktop" || lower == ".sh";
	}

	// es-app/src/scrapers/SteamScraperCommon.cpp at tag v4.0.0 (991edc886), launcherAppId
	// The file access is replaced by the extension, stem and content of the launcher.
	uint32_t launcherAppId(const std::string& extensionInput, const std::string& stem, const std::string& content)
	{
		const std::string extension = Utils::String::toLower(extensionInput);
		if (extension != ".steam" && extension != ".url" && extension != ".desktop" && extension != ".sh")
			return 0;

		// only a .steam file is named after its app: "2048.sh" is a game called 2048
		return OldSteamStore::appIdFromLauncher(extension == ".steam" ? stem : "", content);
	}

	// es-app/src/scrapers/SteamScraperCommon.cpp at tag v4.0.0 (991edc886), SteamScraperCommon::query
	// The path, stem and launcher app id of the game are passed as values.
	Query query(const std::string& nameOverride, const std::string& stem, const std::string& gameName, uint32_t appId)
	{
		Query query;
		query.title = nameOverride;
		if (query.title.empty())
		{
			query.title = Utils::String::removeParenthesis(stem);

			query.appId = appId;
			if (query.appId != 0)
			{
				query.title = gameName;
				if (query.title == stem)   // no name yet, only the app id
					query.title.clear();
			}
		}

		query.title = Utils::String::trim(Utils::String::replace(query.title, "_", " "));
		return query;
	}

	// es-app/src/scrapers/SteamRequest.cpp at tag v4.0.0 (991edc886), searchUrl
	std::string searchUrl(const std::string& title)
	{
		return "https://store.steampowered.com/api/storesearch/?cc=US&l=english&term=" + urlEncode(title);
	}

	// es-app/src/scrapers/SteamRequest.cpp at tag v4.0.0 (991edc886), itemsUrl
	// EsLocale::language() is replaced by the given locale.
	std::string itemsUrl(const std::vector<uint32_t>& appIds, const std::string& locale)
	{
		const std::string language = OldSteamStore::languageFromLocale(locale);
		return "https://api.steampowered.com/IStoreBrowseService/GetItems/v1/?input_json=" +
		    urlEncode(OldSteamStore::itemsRequest(appIds, language));
	}

	// es-app/src/scrapers/SteamRequest.cpp at tag v4.0.0 (991edc886), MAX_MANUAL_RESULTS and preProcess
	size_t searchCount(bool isManual)
	{
		return isManual ? MAX_MANUAL_RESULTS : 1;
	}

	// es-app/src/scrapers/SteamRequest.cpp at tag v4.0.0 (991edc886), SteamRequest::preProcess
	uint8_t searchDependencies(const std::string& response, const std::string& title, bool isManual, const std::string& locale, std::vector<uint32_t>& ids, std::string& url)
	{
		ids.clear();
		url.clear();
		if (title.empty())
			return 0;

		ids = OldSteamStore::parseSearch(response, title, isManual, isManual ? MAX_MANUAL_RESULTS : 1);
		if (ids.empty())
			return 1;

		url = itemsUrl(ids, locale);
		return 2;
	}

	// es-app/src/scrapers/SteamRequest.cpp at tag v4.0.0 (991edc886), SteamRequest::process:
	// mTitle.empty() ? response : getDependencyResponse(ITEMS)
	bool usesItemsDependency(const std::string& title)
	{
		return !title.empty();
	}

	// es-app/src/scrapers/SteamScraper.cpp at tag v4.0.0 (991edc886), SteamScraper::generateRequests
	RequestOptions requestOptions()
	{
		RequestOptions options;
		options.verifySsl = true;
		options.acceptCompressed = true;
		return options;
	}

	// es-app/src/scrapers/SteamRequest.cpp at parent of afbce40c6 (before the result was built in Rust),
	// toResult: the metadata fields and the genre ids. Media are handled by other functions.
	std::vector<std::pair<int, std::string>> resultFields(const std::string& name, const std::string& description, const std::string& developer,
	    const std::string& publisher, const std::string& genre, const std::string& releaseDate, const std::string& players, float rating,
	    bool scrapeRatings, bool hasGenres)
	{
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
			GenreIds = 39,
		};

		std::vector<std::pair<int, std::string>> fields;
		fields.push_back({ Name, name });
		fields.push_back({ Desc, description });
		fields.push_back({ Developer, developer });
		fields.push_back({ Publisher, publisher });
		fields.push_back({ Players, players });
		fields.push_back({ Rating, scrapeRatings && rating >= 0 ? std::to_string(rating) : "-1" });
		if (!releaseDate.empty())
			fields.push_back({ ReleaseDate, releaseDate });
		if (!genre.empty())
		{
			fields.push_back({ Genre, genre });
			if (hasGenres)
			{
				const std::string genreIds = Reference::Genres::convertGenreToGenreIds(genre);
				if (!genreIds.empty())
					fields.push_back({ GenreIds, genreIds });
			}
		}
		return fields;
	}
}   // namespace OldSteamRules
