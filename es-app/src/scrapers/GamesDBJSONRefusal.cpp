#include "scrapers/GamesDBJSONScraper.h"

#ifdef GAMESDB_APIKEY

#include "LocaleES.h"
#include "scrapers/GamesDBData.h"

// A refusal of the site is JSON, not a text to show.
void TheGamesDBJSONRequest::update()
{
	ScraperHttpRequest::update();
	if (mStatus != ASYNC_ERROR)
		return;

	const std::string message = GamesDB::parseRefusal(mError);
	if (!message.empty())
		setError(mErrorCode, _(message.c_str()));
}

#endif
