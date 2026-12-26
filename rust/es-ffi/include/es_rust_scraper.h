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
}

#endif   // ES_RUST_SCRAPER_H
