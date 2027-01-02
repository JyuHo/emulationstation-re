#pragma once
#ifndef ES_APP_SCRAPERS_SCRAPER_HOST_H
#define ES_APP_SCRAPERS_SCRAPER_HOST_H

#include "es_rust_scraper.h"

namespace ScraperHost
{
	// What the scrapers of Rust need from the rest of ES
	const EsScraperHost* get();
}   // namespace ScraperHost

#endif   // ES_APP_SCRAPERS_SCRAPER_HOST_H
