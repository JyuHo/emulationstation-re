#pragma once
#ifndef ES_RUST_SCRAPER_KEY_FORMAT_H
#define ES_RUST_SCRAPER_KEY_FORMAT_H

// Part of es_rust.h: formatting and precedence of the runtime API keys (es-utils/src/scraper_key_format.rs).

#include "es_rust_text.h"

extern "C"
{
	void es_scraper_url_encode(EsText value, void* out, EsAppend append);
	void es_scraper_screenscraper_login(EsText id, EsText password, EsText compiled, void* out, EsAppend append);
	void es_scraper_gamesdb_key(EsText userKey, EsText compiled, void* out, EsAppend append);
	void es_scraper_hfs_login(EsText user, EsText password, EsText compiled, void* out, EsAppend append);
	void es_scraper_cheevos_login(EsText user, EsText webApiKey, EsText compiled, void* out, EsAppend append);
}

#endif   // ES_RUST_SCRAPER_KEY_FORMAT_H
