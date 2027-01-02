#pragma once
#ifndef ES_APP_SCRAPERS_SCRAPER_H
#define ES_APP_SCRAPERS_SCRAPER_H

#include "AsyncHandle.h"
#include "HttpReq.h"
#include "MetaData.h"
#include "es_rust_scraper.h"
#include <memory>
#include <utility>
#include <set>
#include <assert.h>
#include "FileData.h"

class FileData;
class SystemData;
class MDResolveHandle;

struct ScraperSearchParams
{
	ScraperSearchParams()
	{ 
		overWriteMedias = true; 
		isManualScrape = false;
	}

	SystemData* system;
	FileData* game;

	bool isManualScrape;
	bool overWriteMedias;
	std::string nameOverride;

	std::string getGameName();
};

struct ScraperSearchItem
{
	ScraperSearchItem() {};
	ScraperSearchItem(const std::string url) { this->url = url; };
	ScraperSearchItem(const std::string url, const std::string format) { this->url = url; this->format = format; };

	std::string url;
	std::string format;
};

struct ScraperSearchResult
{
	ScraperSearchResult() : mdl(GAME_METADATA) { };
	ScraperSearchResult(std::string scraperName) : mdl(GAME_METADATA) { scraper = scraperName; };

	MetaDataList	mdl;
	std::string		p2k;
	std::string		scraper;
	std::string keptName;   // stored instead of the name of the result, for a scraper that only gives medias

	std::map<MetaDataId, ScraperSearchItem> urls;

	bool hasMedia()
	{
		for (const auto& url : urls)
			if (!url.second.url.empty())
				return true;

		return false;
	}

	std::unique_ptr<MDResolveHandle> resolveMetaDataAssets(const ScraperSearchParams& search);
};

// The search of a game on a site, in Rust: rust/es-utils/src/scraper_search_run.rs
class ScraperSearchHandle : public AsyncHandle
{
public:
  // Without a search, for a class that starts one later
  explicit ScraperSearchHandle(EsSiteSearch* search = nullptr, FileData* game = nullptr)
	  : mSearch(search), mGame(game)
  {
  }

  static ScraperSearchResult resultOf(const EsSiteResult& found, const FileData* game);

  void update() override;
  inline const std::vector<ScraperSearchResult>& getResults() const
  {
	  assert(mStatus != ASYNC_IN_PROGRESS);
	  return mResults;
  }

  private:
	struct Free
	{
		void operator()(EsSiteSearch* search) const
		{
			es_site_search_free(search);
		}
	};

	static void add(void* out, const EsSiteResult* found);

	std::unique_ptr<EsSiteSearch, Free> mSearch;
	FileData* mGame;
	std::vector<ScraperSearchResult> mResults;
};

// -------------------------------------------------------------------------

// Downloads the medias of a game one after the other, in Rust: rust/es-utils/src/scraper_medias.rs
class MDResolveHandle : public AsyncHandle
{
public:
	MDResolveHandle(const ScraperSearchResult& result, const ScraperSearchParams& search);

	void update() override;
	inline const ScraperSearchResult& getResult() const { return mResult; } //  assert(mStatus == ASYNC_DONE); -> FCA : Why ???

	std::string getCurrentItem();

  private:
	struct Free
	{
		void operator()(EsScraperMedias* medias) const
		{
			es_scraper_medias_free(medias);
		}
	};

	EsMediaFiles files();

	ScraperSearchResult mResult;
	std::unique_ptr<EsScraperMedias, Free> mMedias;
};

// A site. What it is asked and what its answers give are in Rust: rust/es-utils/src/scraper_sites
class Scraper
{
public:
  explicit Scraper(EsScraperKind kind)
	  : mKind(kind)
  {
  }

	enum ScraperMediaSource
	{
		Screenshot = 1,
		Video = 2,
		Marquee = 3,
		Box2d = 4,
		Box3d = 5,
		FanArt = 6,
		TitleShot = 7,
		Cartridge = 8,
		Map = 9,
		Manual = 10,
		Wheel = 11,
		Mix = 12,
		BoxBack = 13,
		Magazine = 14,
		PadToKey = 15,
		Ratings = 16,
		Bezel_16_9 = 17,
		ShortTitle = 18,
		Region = 19,
		WheelHD = 20,
	};

	static std::vector<std::pair<std::string, Scraper*>> scrapers;
	
	static Scraper* getScraper(const std::string name = "");
	static std::string getScraperName(Scraper* scraper);

	static std::vector<std::string> getScraperList();
	static bool isValidConfiguredScraper();

	//About the same as "~/.emulationstation/downloaded_images/[system_name]/[game_name].[url's extension]".
	//Will create the "downloaded_images" and "subdirectory" directories if they do not exist.
	static std::string getSaveAsPath(FileData* game, const MetaDataId metadataId, const std::string& url);

	bool isSupportedPlatform(SystemData* system);
	EsScraperKind getScraperKind() const
	{
		return mKind;
	}
	const std::set<ScraperMediaSource>& getSupportedMedias();

	bool hasMissingMedia(FileData* file);
	bool hasAnyMedia(FileData* file);

	// Throws a std::runtime_error, with a text for the player, if the site cannot be asked
	std::unique_ptr<ScraperSearchHandle> search(const ScraperSearchParams& params);

	// How many games can be looked for at the same time. -1 if the site refuses, with what it said
	int getThreadCount(std::string& result);

	bool isMediaSupported(const ScraperMediaSource& md);
	uint32_t getMediaSet();   // 1 << ScraperMediaSource, for Rust

  private:
	EsScraperKind mKind;
};

//You can pass 0 for maxWidth or maxHeight to automatically keep the aspect ratio.
//Will overwrite the image at [path] with the new resized one.
//Returns true if successful, false otherwise.
bool resizeImage(const std::string& path, int maxWidth, int maxHeight);

#endif // ES_APP_SCRAPERS_SCRAPER_H
