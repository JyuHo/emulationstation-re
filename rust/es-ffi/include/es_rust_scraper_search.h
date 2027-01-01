#pragma once
#ifndef ES_RUST_SCRAPER_SEARCH_H
#define ES_RUST_SCRAPER_SEARCH_H

// Part of es_rust.h: the search screen of the scraper (es-utils/src/scraper_search.rs).

#include "es_rust_settings_page.h"

extern "C"
{
	struct EsScraperSearch;

	enum class EsScraperSearchStartKind : uint8_t
	{
		AsyncBuilder,   // a thread builds the handle of the search
		Sync,           // the handle is made at once
	};
	struct EsScraperSearchStart
	{
		EsText name;
		EsScraperSearchStartKind kind;
		bool queryIsManualScrape;   // of the first request, when it is made at once
	};
	struct EsScraperSearchSources
	{
		EsTexts registry;           // Scraper::getScraperList, in its order
		const uint8_t* supported;   // for each name: the scraper exists and supports the system
		EsText excluded;            // DisabledManualScrapers, separated by ';'
		EsText configured;          // Scraper
		bool configuredExists;
		bool configuredSupported;
		EsText nameOverride;   // of the search parameters
		bool isManualScrape;   // of the search parameters
	};

	struct EsScraperSearchUrl
	{
		uint8_t id;   // a MetaDataId
		EsText url;
	};
	struct EsScraperSearchResult
	{
		EsText name;
		EsText desc;
		EsText rating;
		EsText releaseDate;
		EsText developer;
		EsText publisher;
		EsText genre;
		EsText players;
		const EsScraperSearchUrl* urls;
		size_t urlCount;
	};

	enum class EsScraperSearchStatus : uint8_t
	{
		InProgress,
		Error,
		Done,
	};
	enum class EsScraperSearchExtract : uint8_t
	{
		NotBuilder,
		Extracted,
		NoHandle,
	};

	struct EsScraperSearchHost
	{
		void* context;
		EsScraperSearchStatus (*resolveStatus)(void* context);
		void (*resolveCurrentItem)(void* context, void* out, EsAppend append);
		void (*resolveStatusString)(void* context, void* out, EsAppend append);
		EsScraperSearchStatus (*engineStatus)(void* context, size_t engine);
		void (*engineReadResults)(void* context, size_t engine, void* out, void (*add)(void* out, const EsScraperSearchResult* result));
		void (*engineStatusString)(void* context, size_t engine, void* out, EsAppend append);
		EsScraperSearchExtract (*engineExtract)(void* context, size_t engine);
		bool (*engineSearchAgain)(void* context, size_t engine);
		bool (*engineOverrideAndSearch)(void* context, size_t engine, EsText nameOverride);
		void (*engineGameName)(void* context, size_t engine, void* out, EsAppend append);
		void (*engineResetHandle)(void* context, size_t engine);
		void (*engineStoreResults)(void* context, size_t engine);
		void (*engineSetError)(void* context, size_t engine, EsText error);
	};

	struct EsScraperSearchInfoPane
	{
		bool hasResult;
		EsText name;
		EsText desc;
		EsText thumbnail;
		EsText rating;
		bool ratingVisible;
		EsText releaseDate;
		EsText developer;
		EsText publisher;
		EsText genre;
		EsText players;
	};

	enum class EsScraperSearchInputAction : uint8_t
	{
		None,          // let GuiComponent handle it
		Consume,       // used by the screen, nothing more
		StopAndDone,   // stop the search and show what was found
	};

	enum class EsScraperSearchDoneKind : uint8_t
	{
		InvalidConfigured,
		SkipRow,
		Group,
		Row,
	};
	struct EsScraperSearchDoneItem
	{
		EsScraperSearchDoneKind kind;
		EsRowLabel text;
		EsText userData;   // of a row
		size_t engine;     // of a row: the engine in the list
		size_t result;     // of a row: the result of the engine
	};

	enum class EsScraperSearchEvent : uint8_t
	{
		SearchError,
		SearchDone,
		UpdateBusyAnim,
		ResolveDone,
		ResolveError,
	};
	struct EsScraperSearchUpdate
	{
		bool updateBusyAnim;   // whether C++ calls mBusyAnim.update
		bool hasMessage;       // whether a text was given for mBusyAnim
	};

	typedef void (*EsScraperSearchSay)(void* context, EsRowLabel piece);

	// The layout of the search screen (es-utils/src/scraper_search.rs)
	struct EsScraperSearchGrid
	{
		float columns[5];   // 0 shares what the others leave
		float rows[5];
		float boxartCellScale;
	};
	struct EsScraperSearchCell
	{
		int32_t x;
		int32_t y;
	};
	struct EsScraperSearchPairCells
	{
		EsScraperSearchCell label;
		EsScraperSearchCell value;
	};
	struct EsScraperSearchSize
	{
		float width;
		float height;
	};
	struct EsScraperSearchMetadataLayout
	{
		float rowHeightPerc;
		float labelWidthPerc;
		float ratingHeight;
	};
	struct EsScraperSearchGridEntry
	{
		int32_t x;
		int32_t y;
		int32_t width;
		int32_t height;
		bool canFocus;
		bool resize;
		uint32_t borders;   // GridFlags::Border
	};
	struct EsScraperSearchFixedEntries
	{
		EsScraperSearchGridEntry leftSpacer;
		EsScraperSearchGridEntry topSpace;
		EsScraperSearchGridEntry resultList;
		EsScraperSearchGridEntry resultDesc;
		EsScraperSearchGridEntry bottomSpace;
	};
	EsScraperSearchGrid es_scraper_search_grid();
	EsScraperSearchCell es_scraper_search_thumbnail_cell(bool isRTL);
	EsScraperSearchCell es_scraper_search_metadata_cell(bool isRTL);
	EsScraperSearchPairCells es_scraper_search_metadata_pair_cells(bool isRTL, int32_t row);
	EsScraperSearchSize es_scraper_search_thumbnail_max_size(float colWidth, float rowHeight);
	bool es_scraper_search_metadata_needed(float gridHeight, size_t pairCount);
	EsScraperSearchMetadataLayout es_scraper_search_metadata_layout(float gridWidth, float gridHeight, float maxLabelWidth, float letterHeight, float fontHeight);
	EsScraperSearchFixedEntries es_scraper_search_fixed_entries();

	EsScraperSearch* es_scraper_search_new();
	void es_scraper_search_free(EsScraperSearch* state);
	void es_scraper_search_begin(EsScraperSearch* state);
	// "start" makes the handle of an engine and returns whether it could
	void es_scraper_search_choose(EsScraperSearch* state, const EsScraperSearchSources* sources, void* context, bool (*start)(void* context, const EsScraperSearchStart* engine));
	void es_scraper_search_busy_text(const EsScraperSearch* state, void* context, EsScraperSearchSay say);
	void es_scraper_search_error_text(EsText error, void* context, EsScraperSearchSay say);
	void es_scraper_search_stop(EsScraperSearch* state);
	void es_scraper_search_finish_done(EsScraperSearch* state);
	bool es_scraper_search_is_blocked(const EsScraperSearch* state);
	int32_t es_scraper_search_selected_index(const EsScraperSearch* state, bool isListSelected, EsText userData);
	// Gives the pane when the cursor moved: false when it did not
	bool es_scraper_search_update_info_pane(EsScraperSearch* state, int32_t cursorIndex, bool isListSelected, EsText userData, void* context, void (*fill)(void* context, const EsScraperSearchInfoPane* pane));
	EsScraperSearchInputAction es_scraper_search_input(const EsScraperSearch* state, bool isBackDown, bool isOkDown);
	// Says whether medias are resolved, and gives the text of the busy box
	bool es_scraper_search_return_result(EsScraperSearch* state, const EsScraperSearchResult* result, void* context, EsScraperSearchSay say);
	// Returns whether C++ resets the cursor of the list
	bool es_scraper_search_plan_done(const EsScraperSearch* state, bool isReallyFinished, bool validConfiguredScraper, EsTexts registry, void* context, void (*add)(void* context, const EsScraperSearchDoneItem* item));
	void es_scraper_search_update(EsScraperSearch* state, const EsScraperSearchHost* host, void* messageContext, EsScraperSearchSay say, void* eventContext, void (*event)(void* eventContext, EsScraperSearchEvent kind, EsText text, bool isReallyFinished), EsScraperSearchUpdate* out);
}

#endif   // ES_RUST_SCRAPER_SEARCH_H
