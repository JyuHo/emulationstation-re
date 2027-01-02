#pragma once
#ifndef ES_APP_SCRAPERS_SCRAPER_QUERY_H
#define ES_APP_SCRAPERS_SCRAPER_QUERY_H

#include "es_rust_scraper_sites.h"

#include <string>
#include <vector>

struct ScraperSearchParams;

// What a site is asked of a game, with the texts that Rust reads in it
class ScraperQuery
{
  public:
	explicit ScraperQuery(const ScraperSearchParams& params);
	ScraperQuery(const ScraperQuery&) = delete;
	ScraperQuery& operator=(const ScraperQuery&) = delete;

	const EsSiteQuery* get() const
	{
		return &mQuery;
	}

  private:
	std::vector<uint32_t> mPlatforms;
	std::string mTyped;
	std::string mPath;
	std::string mDisplayName;
	std::string mName;
	std::string mStoredName;
	std::string mMd5;
	std::string mCrc;
	EsSiteQuery mQuery;
};

#endif   // ES_APP_SCRAPERS_SCRAPER_QUERY_H
