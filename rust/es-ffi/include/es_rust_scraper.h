#pragma once
#ifndef ES_RUST_SCRAPER_H
#define ES_RUST_SCRAPER_H

#include "es_rust_settings_page.h"

// The page of the scraper (es-utils, scraper.rs)
extern "C"
{
	enum class EsScraperList : uint8_t
	{
		Image,
		Box,
		Logo,
		Games,   // the filters: the setting is the place of the choice
		Ages,
	};
	// Gives the choices, or none if the site has nothing for the list. "supported": 1 << ScraperMediaSource
	void es_scraper_choices(EsScraperList list, uint32_t supported, void* context, void (*add)(void* context, const EsRowLabel* label, EsText value));
	size_t es_scraper_place(EsScraperList list, int32_t kept);   // the first choice of a filter, from the setting

	struct EsScrapedGame
	{
		void* context;
		int64_t (*scraped)(void* context);   // when the site gave it, or 0
		bool (*missesMedia)(void* context);
		bool (*hasMedia)(void* context);
	};
	bool es_scraper_takes(size_t games, size_t age, int64_t now, const EsScrapedGame* game);   // the places of the filters
	bool es_scraper_replaces_medias(size_t games);
	// Whether one of the medias that the site has and that the player wants is found. "id": a MetaDataId
	bool es_scraper_any_media(uint32_t supported, void* context, bool (*isWanted)(void* context, EsText setting, bool isSource), bool (*isFound)(void* context, uint8_t id));

	struct EsAccountField
	{
		EsText site;
		EsRowLabel label;
		EsText setting;
		bool isSecret;
	};
	// Gives what to type for the accounts, site by site. A site does not work without its first field
	void es_scraper_accounts(void* context, void (*add)(void* context, const EsAccountField* field));

	// The requests of the scrapers (es-utils, scraper_requests.rs)
	enum class EsScraperAsked : uint8_t
	{
		Games,     // for a whole system
		OneGame,   // the player waits for the answer
		Media,
	};
	enum class EsScraperStep : uint8_t
	{
		Look,   // at the answer
		Wait,
		AskAgain,
		Read,
		Leave,   // nothing to read, and it is not an error
		TooMany,
		Fail,
	};
	struct EsScraperTries   // only read and changed in Rust
	{
		EsScraperAsked asked;
		uint32_t count;
		uint32_t most;
		int64_t delay;
		int64_t waitsSince;
	};
	EsScraperTries es_scraper_tries(EsScraperAsked asked);
	EsScraperStep es_scraper_wait(EsScraperTries* tries, int64_t now);   // in milliseconds, before looking at the answer
	EsScraperStep es_scraper_next(EsScraperTries* tries, int64_t now, int32_t status, EsText retryAfter);

	// Gives the address of a media, and the header to send with it or an empty text. The largest sizes: 0 if they are free
	void es_scraper_media_request(EsText url, EsText file, int32_t width, int32_t height, void* out, void (*give)(void* out, EsText url, EsText referer));
	EsText es_scraper_extension(EsText contentType);   // empty if the type is not known
	bool es_scraper_is_resized(EsText file);
	// Changes the largest sizes to the new size of a picture, and says whether it has one
	bool es_scraper_smaller(int32_t width, int32_t height, int32_t* mostWidth, int32_t* mostHeight);

	struct EsMediaPlace
	{
		EsText folder;
		EsText suffix;   // the end of the name of the file, after the name of the game
		EsText label;
		bool isResized;
	};
	EsMediaPlace es_scraper_media_place(size_t id);   // a MetaDataId

	// The flow of a scrape (es-utils, scraper_flow.rs)
	struct EsScraperProgress
	{
		int32_t current;
		int32_t percent;
	};
	EsScraperProgress es_scraper_progress(int32_t total, size_t queued, size_t threads);
	int32_t es_scraper_thread_count(int32_t count);
	bool es_scraper_fatal_error(int32_t status);   // an HttpReq::Status
	void es_scraper_game_name(EsText system, EsText name, void* out, EsAppend append);

	enum class EsScraperSearchHandleStep : uint8_t
	{
		Wait,
		Fail,
		Pop,
		PopAndDone,
		ClearAndDone,
		Clear,
		Done,
	};
	// requestStatus: an AsyncHandleStatus (0 in progress, 1 error, 2 done)
	EsScraperSearchHandleStep es_scraper_search_handle_step(bool isFinished, bool isError, size_t queued, int32_t requestStatus, bool hasResults);
}

#endif   // ES_RUST_SCRAPER_H
