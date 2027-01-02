#pragma once
#ifndef ES_APP_SCRAPERS_SCRAPER_HOST_TEXTS_H
#define ES_APP_SCRAPERS_SCRAPER_HOST_TEXTS_H

#include "es_rust_scraper_sites.h"

// The texts that ScraperHost gives to Rust. Any thread can call them
namespace ScraperHostTexts
{
	void cookies(void* out, EsAppend append) noexcept;
	void setting(EsText name, void* out, EsAppend append) noexcept;
	void given(EsScraperGiven what, void* out, EsAppend append) noexcept;
	void translate(EsText value, void* out, EsAppend append) noexcept;
	void arcadeName(EsText stem, void* out, EsAppend append) noexcept;
	void date(void* context, EsText value, EsText format, void* out, EsAppend append, bool* isValid) noexcept;
}   // namespace ScraperHostTexts

#endif   // ES_APP_SCRAPERS_SCRAPER_HOST_TEXTS_H
