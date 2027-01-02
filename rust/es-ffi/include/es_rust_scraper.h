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

	enum class EsScraperKind : uint8_t
	{
		ScreenScraper,
		GamesDb,
		HfsDb,
		Igdb,
		ArcadeDb,
		Steam,
		SteamGridDb,
	};
	// Gives the medias that a scraper supports, one by one. A media is a ScraperMediaSource
	void es_scraper_supported_medias(EsScraperKind kind, void* out, void (*add)(void* out, uint8_t media));
	uint32_t es_scraper_media_set(EsScraperKind kind);   // 1 << ScraperMediaSource
	bool es_scraper_supports_media(EsScraperKind kind, uint8_t media);

	struct EsAccountField
	{
		EsText site;
		EsRowLabel label;
		EsText setting;
		bool isSecret;
	};
	// Gives what to type for the accounts, site by site. A site does not work without its first field
	void es_scraper_accounts(void* context, void (*add)(void* context, const EsAccountField* field));

	// The scraper to use: the requested one when it is not empty, else the configured one
	void es_scraper_resolve_name(EsText requested, EsText configured, void* out, EsAppend append);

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
	int32_t es_scraper_effective_status(int32_t status, bool isNotFound);

	// The answers and dependencies of one request
	struct EsScraperDependencies;
	EsScraperDependencies* es_scraper_dependencies_new();
	void es_scraper_dependencies_free(EsScraperDependencies* dependencies);
	void es_scraper_dependencies_add(EsScraperDependencies* dependencies, EsText id, EsText url);
	// Stores the answer to the current request. True when it is the main answer, which is looked at before its dependencies
	bool es_scraper_dependencies_store(EsScraperDependencies* dependencies, EsText body);
	// Takes the next dependency to ask: its id becomes the current one. False when the main answer can be processed
	bool es_scraper_dependencies_next(EsScraperDependencies* dependencies, void* urlOut, EsAppend urlAppend);
	void es_scraper_dependencies_response(const EsScraperDependencies* dependencies, EsText id, void* out, EsAppend append);

	// Gives the address of a media, and the header to send with it or an empty text. The largest sizes: 0 if they are free
	void es_scraper_media_request(EsText url, EsText file, int32_t width, int32_t height, void* out, void (*give)(void* out, EsText url, EsText referer));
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

	// The folder and the path of a media, in the folder of its system. "root" has no final slash
	void es_scraper_save_path(EsText root, EsText gamePath, size_t id, EsText extension, void* folderOut, EsAppend folderAppend, void* pathOut, EsAppend pathAppend);

	// What the scrapers need from the rest of ES. Any thread can call the functions
	struct EsScraperHost
	{
		void (*log)(uint8_t level, EsText line);   // a LogLevel
		bool (*isOn)(EsText setting);
		int32_t (*number)(EsText setting);
		int64_t (*now)();   // in milliseconds
		void (*cookies)(void* out, EsAppend append);   // their file
		bool (*usesFileCache)();
		void (*resize)(EsText file, int32_t width, int32_t height);   // the largest sizes of a picture, or 0
	};

	// The downloads of the medias of a game (es-utils, scraper_medias.rs)
	struct EsScraperMedias;
	struct EsScraperMedia
	{
		uint8_t id;   // a MetaDataId
		EsText url;
		EsText format;    // the extension, or nothing to have the one of the address
		EsText current;   // the file that the game already has
	};
	struct EsMediaFiles
	{
		void* out;
		void (*give)(void* out, uint8_t id, EsText file);   // or nothing if the site had none
	};
	enum class EsMediasStatus : uint8_t   // as AsyncHandleStatus
	{
		Goes,
		Failed,
		Ended,
	};
	// "root": the folder of the system. "replaces": the files that are there can be replaced, if the player wants it too
	EsScraperMedias* es_scraper_medias_new(const EsScraperHost* host, EsText root, EsText game, const EsScraperMedia* medias, size_t count, bool replaces, const EsMediaFiles* files);
	void es_scraper_medias_free(EsScraperMedias* medias);
	EsMediasStatus es_scraper_medias_update(EsScraperMedias* medias, const EsMediaFiles* files);
	int32_t es_scraper_medias_error(const EsScraperMedias* medias, void* out, EsAppend append);   // the status of the site and what it said
	EsText es_scraper_medias_label(const EsScraperMedias* medias);                                // what is downloaded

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
	enum class EsScraperSearchResultStep : uint8_t
	{
		Accept,
		Resolve,
		Done,
	};
	// resultCount: the number of results of a search handle that finished, hasMedia: whether the first has a media
	EsScraperSearchResultStep es_scraper_search_result_step(size_t resultCount, bool hasMedia);
	bool es_scraper_token_fresh(int64_t now, int64_t issued);   // thirty minutes
	enum class EsScraperMissingCredentials : uint8_t
	{
		Refuse,   // throw INVALID CREDENTIALS
		Ignore,   // a manual scrape goes on
	};
	EsScraperMissingCredentials es_scraper_missing_credentials(bool isManual);
	// The pages of the scraper (es-utils/src/scraper.rs)
	struct EsScraperDialogPlacement
	{
		float width;
		float height;
		float x;
		float y;
	};
	struct EsScraperDialogRows
	{
		float row0;
		float row1;
		float row2;
		float row3;
		float row4;
		float row6;
	};
	struct EsScraperStartPlacement
	{
		float x;
		float y;
	};
	void es_scraper_dialog_game_title(EsText path, void* out, EsAppend append);
	void es_scraper_dialog_system_title(EsText name, void* out, EsAppend append);
	EsScraperDialogPlacement es_scraper_dialog_placement(float screenWidth, float screenHeight, bool fullScreen);
	EsScraperDialogRows es_scraper_dialog_rows(float sizeHeight, float gameHeight, float systemHeight, float buttonsHeight);
	EsScraperStartPlacement es_scraper_start_placement(float screenWidth, float screenHeight, float menuWidth, float menuHeight, float sizeWidth, bool fullScreen);

	enum class EsScraperStartStep : uint8_t
	{
		WarnPlatforms,
		Scrape,
	};
	enum class EsScraperRunStep : uint8_t
	{
		AskStop,
		Start,
	};
	enum class EsScraperResultsStep : uint8_t
	{
		NoGames,
		Start,
	};
	enum class EsScraperStartKey : uint8_t
	{
		None,
		Close,
		CloseAll,
	};
	EsScraperStartStep es_scraper_start_step(bool hasSystemWithoutPlatform);
	EsScraperRunStep es_scraper_run_step(bool isRunning);
	EsScraperResultsStep es_scraper_results_step(bool isEmpty);
	EsScraperStartKey es_scraper_start_key(bool isBack, bool isStart, bool isDown);
	EsRowLabel es_scraper_start_platform_warning();
	EsRowLabel es_scraper_start_running_question();
	EsRowLabel es_scraper_start_no_games();

	bool es_scraper_system_included(EsText name, bool hasPlatform, EsText current);

	// Choices and needs of the pages of the scraper (es-utils/src/scraper.rs)
	enum class EsScraperBoxChoice : uint8_t
	{
		Ignore,   // no value, such as NONE
		Remove,   // the image source
		Add,
	};
	EsScraperBoxChoice es_scraper_box_choice(EsText value, EsText image);
	bool es_scraper_need_available(bool isSite, bool isMedia, EsText key, uint32_t feature, EsText scraperName, uint32_t medias);
	// The platform is only asked when the system can be scraped
	bool es_scraper_system_scrapable(bool isGameSystem, bool isCollection, bool hasPlatformIgnore, void* context, bool (*isSupported)(void* context));

	enum class EsScraperCursorSystem : uint8_t
	{
		NoCursor,   // the group itself stays the current system
		NoSystem,   // the game under the cursor has no system
		Named,
	};
	struct EsScraperSystemHost
	{
		void* context;
		bool (*isGameList)(void* context);
		bool (*systemName)(void* context, void* out, EsAppend append);   // false when there is no system
		bool (*isGroupSystem)(void* context);
		EsScraperCursorSystem (*cursorSystem)(void* context, void* out, EsAppend append);
	};
	// True when there is a current system, whose name is given to append
	bool es_scraper_current_system(const EsScraperSystemHost* host, void* out, EsAppend append);

	size_t es_scraper_search_progress(size_t position, size_t count);
	typedef void (*EsScraperSay)(void* context, EsRowLabel piece);
	void es_scraper_search_wait_text(size_t percent, void* context, EsScraperSay say);

}

#endif   // ES_RUST_SCRAPER_H
