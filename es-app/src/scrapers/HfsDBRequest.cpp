// Response of the HfsDB API: a field that is missing or wrong does not discard the others. An arcade search by description stops at the first result.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBScraper.h"
#include "scrapers/HfsDBInternal.h"

#include "Log.h"
#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <string>
#include <vector>

// Process should return false only when we reached a maximum scrap by minute, to retry
// A response without results is not an error: the search found nothing and the caller moves on to
// the next URL. Parse errors and invalid shapes are logged and still return true, so one bad
// platform answer does not stop the whole scrape.
bool HfsDBRequest::process(const std::string& response, std::vector<ScraperSearchResult>& results)
{
	std::string error;
	switch (HfsDB::checkGames(response, error))
	{
	case HfsDB::Answer::Right:
		break;

	case HfsDB::Answer::Unreadable:
		error = "HfsDBRequest - Error parsing JSON. \n\t" + error;
		setError(error);
		LOG(LogError) << error;
		return true;

	case HfsDB::Answer::NoGames:
		LOG(LogWarning) << "HfsDBRequest - Response had no game data.\n";
		return true;

	case HfsDB::Answer::WrongGames:
		LOG(LogWarning) << "HfsDBRequest - Response results is not an array.\n";
		return true;
	}

	std::string language;
	es_hfs_db_language(Utils::RustText::view(EsLocale::language()), &language, Utils::RustText::append);
	const bool stopsAfterFirst = es_hfs_db_stops_after_first(Utils::RustText::view(mUrl));

	for (const HfsDB::Game& game : HfsDB::parseGames(response, language))
	{
		HfsDBDetail::processGame(game, results, mIsArcade);

		if (stopsAfterFirst)
			break;
	}

	return true;
}

#endif
