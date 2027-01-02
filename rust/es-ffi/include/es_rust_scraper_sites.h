#pragma once

// What the scrapers ask of the sites (es-utils, scraper_sites and scraper_medias.rs)

#include "es_rust.h"

extern "C"
{
	// What ES itself gives to the sites
	enum class EsScraperGiven : uint8_t
	{
		Program,   // its name and its version
		ScreenScraperLogin,
		GamesDbKey,
		HfsDbLogin,
		Language,
		CacheFolder,
	};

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
		void (*text)(EsText setting, void* out, EsAppend append);
		void (*given)(EsScraperGiven what, void* out, EsAppend append);
		void (*translate)(EsText text, void* out, EsAppend append);
		const EsGenres* (*genres)();   // or nullptr
		void (*arcadeName)(EsText stem, void* out, EsAppend append);
		int64_t (*time)();   // in seconds
		EsScraperDateHost date;
	};

	// The downloads of the medias of a game (es-utils, scraper_medias.rs)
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
	EsMediasStatus es_scraper_medias_update(EsScraperMedias* medias, const EsMediaFiles* files);
	int32_t es_scraper_medias_error(const EsScraperMedias* medias, void* out, EsAppend append);   // the status of the site and what it said
	EsText es_scraper_medias_label(const EsScraperMedias* medias);                                // what is downloaded

	// The searches on the sites (es-utils, scraper_sites)
	struct EsSiteFile
	{
		void* game;
		bool (*isList)(void* game);                                      // it names other files, as the discs of a .m3u
		bool (*firstOfList)(void* game, void* out, EsAppend append);     // false if it has none
		void (*md5)(EsText path, bool isInArchive, void* out, EsAppend append);
		void (*keepMd5)(void* game, EsText md5);
	};
	struct EsSiteQuery
	{
		bool isManual;   // the player waits for the answer
		EsText typed;    // the name that the player typed, or nothing
		EsText path;
		EsText displayName;
		EsText name;
		EsText storedName;   // the one of the list of games
		EsText md5;
		EsText crc;
		EsIds platforms;   // the PlatformId of its system
		EsSiteFile file;
	};
	struct EsSiteField
	{
		uint8_t id;   // a MetaDataId
		EsText value;
	};
	struct EsSiteMedia
	{
		uint8_t id;   // a MetaDataId
		EsText url;
		EsText format;   // the extension, or nothing to have the one of the address
	};
	struct EsSiteResult
	{
		EsText scraper;
		bool keepsGame;   // the fields are added to the ones of the game
		const EsSiteField* fields;
		size_t fieldCount;
		const EsSiteMedia* medias;
		size_t mediaCount;
		EsText p2k;
		EsText keptName;   // stored instead of the name of the result, or nothing
	};
	bool es_site_supports(EsScraperKind kind, EsText system, EsIds platforms);
	int32_t es_site_threads(const EsScraperHost* host, EsScraperKind kind, void* out, EsAppend append);   // -1 if the site refuses, with what it said
	// Nothing if it cannot start, with the text for the player
	EsSiteSearch* es_site_search_start(const EsScraperHost* host, EsScraperKind kind, const EsSiteQuery* query, void* out, EsAppend append);
	EsMediasStatus es_site_search_update(EsSiteSearch* search);
	int32_t es_site_search_error(const EsSiteSearch* search, void* out, EsAppend append);   // the status of the site and what it said
	void es_site_search_results(const EsSiteSearch* search, void* out, void (*add)(void* out, const EsSiteResult* result));

	// The scrape of a whole list of games in the background (es-utils, scraper_list.rs). A game is its place in the
	// list. One thread at a time calls the functions: the one of "start", then the one of the scrape
	struct EsScrapeGames
	{
		void* list;   // given to each function
		size_t count;
		void (*name)(void* list, size_t game, void* out, EsAppend append);   // with its system
		void (*query)(void* list, size_t game, void* out, void (*ask)(void* out, const EsSiteQuery* query));
		void (*root)(void* list, size_t game, void* out, EsAppend append);   // the folder of its system
		void (*field)(void* list, size_t game, uint8_t id, void* out, EsAppend append);   // a MetaDataId
		bool (*replaces)(void* list, size_t game);                                        // its files, if the player wants it too
		void (*keep)(void* list, size_t game, const EsSiteResult* result);                // its files are in the fields
		void (*keepNothing)(void* list, size_t game);
		void (*show)(void* list, EsText title, EsText game, int32_t percent);
		void (*fail)(void* list, EsText text);   // a message that the player has to close
		void (*end)(void* list, EsText text);    // a message that goes away
		void (*free)(void* list);                // always called, in the end
	};
	// Does nothing if a list goes on. Gives why it cannot start, for the player
	void es_scrape_start(const EsScraperHost* host, EsScraperKind kind, EsScrapeGames games, void* out, EsAppend append);
	bool es_scrape_is_running();
	void es_scrape_stop();
	void es_scrape_stop_and_wait();
}
