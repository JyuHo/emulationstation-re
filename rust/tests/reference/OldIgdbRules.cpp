// The old C++ request rules of IGDB, copied from the files and tag named below.
// Settings and SystemData are replaced by plain values.

#include "reference/OldIgdbRules.h"

#include "utils/StringUtil.h"

namespace OldIgdbRules
{
	const char* const TOKEN_URL = "https://id.twitch.tv/oauth2/token";
	const char* const API_URL = "https://api.igdb.com/v4/games";

	// es-app/src/scrapers/IGDBScraper.cpp at tag v4.0.0 (991edc886), IGDBScraper::ensureToken
	std::vector<std::string> tokenHeaders()
	{
		return { "Content-Type: application/x-www-form-urlencoded" };
	}

	// es-app/src/scrapers/IGDBScraper.cpp at tag v4.0.0 (991edc886), IGDBScraper::generateRequests
	// Settings::getString("IGDBClientID") and mToken are passed as values.
	std::vector<std::string> requestHeaders(const std::string& clientId, const std::string& token)
	{
		std::vector<std::string> headers;
		headers.push_back("Client-ID: " + clientId);
		headers.push_back("Authorization: Bearer " + token);
		headers.push_back("ContentType: text/plain");
		headers.push_back("Accept: application/json");
		return headers;
	}

	// es-app/src/scrapers/IGDBScraper.cpp at tag v4.0.0 (991edc886), IGDBScraper::ensureToken
	bool tokenRequest(const std::string& clientId, const std::string& secret, std::string& body)
	{
		if (clientId.empty() || secret.empty())
			return false;

		body = "client_id=" + clientId + "&client_secret=" + secret + "&grant_type=client_credentials";
		return true;
	}

	// es-app/src/scrapers/IGDBScraper.cpp at tag v4.0.0 (991edc886), IGDBScraper::generateRequests
	// The file path is replaced by its stem.
	std::string cleanName(const std::string& nameOverride, const std::string& stem)
	{
		std::string clean = nameOverride;
		if (clean.empty())
			clean = Utils::String::removeParenthesis(stem);
		return clean;
	}

	// es-app/src/scrapers/IGDBScraper.cpp at tag v4.0.0 (991edc886), IGDBScraper::generateRequests
	// SystemData platforms are replaced by the numbers that getPlatformNumbers gives for them.
	std::vector<std::string> searchQueries(const std::string& nameOverride, const std::string& stem, const std::vector<std::string>& platformNumbers)
	{
		const std::string clean = cleanName(nameOverride, stem);

		std::string data = "fields id, name, platforms.name, genres.name, game_modes.name, multiplayer_modes.offlinemax, release_dates.date, release_dates.region, release_dates.platform, cover.*, screenshots.*, artworks.*, url, summary, aggregated_rating, involved_companies.company.name, involved_companies.developer, involved_companies.publisher ;";
		data += " search \"" + clean + "\";" +
		    data += " limit 10;";

		std::vector<std::string> queries;
		for (const std::string& numbers : platformNumbers)
		{
			for (const auto& plaformId : Utils::String::split(numbers, ',', true))
				queries.push_back(data + " where release_dates.platform = " + plaformId + ";");
		}
		if (queries.empty())
			queries.push_back(data);
		return queries;
	}
}   // namespace OldIgdbRules
