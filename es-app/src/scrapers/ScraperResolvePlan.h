#pragma once
#ifndef ES_APP_SCRAPERS_SCRAPER_RESOLVE_PLAN_H
#define ES_APP_SCRAPERS_SCRAPER_RESOLVE_PLAN_H

#include "scrapers/Scraper.h"

namespace ScraperResolvePlan
{
	struct Download
	{
		MetaDataId id = MetaDataId::Name;
		std::string url;
		std::string path;
	};

	// Fills the result with the medias that are already there and gives the downloads that are left
	void plan(const ScraperSearchResult& result, FileData* game, bool overwriteSearch, ScraperSearchResult& resolved, std::vector<Download>& downloads);
}   // namespace ScraperResolvePlan

#endif   // ES_APP_SCRAPERS_SCRAPER_RESOLVE_PLAN_H
