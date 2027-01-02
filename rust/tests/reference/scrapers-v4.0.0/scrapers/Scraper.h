#pragma once
#ifndef ES_APP_SCRAPERS_SCRAPER_H
#define ES_APP_SCRAPERS_SCRAPER_H

#include "AsyncHandle.h"
#include "HttpReq.h"
#include "MetaData.h"
#include "es_rust_scraper.h"
#include <memory>
#include <queue>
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

	std::string getGameName()
	{
		return "[" + game->getSystemName() + "] " + game->getName();
	}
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

class ScraperRequest : public AsyncHandle
{
public:
	ScraperRequest(std::vector<ScraperSearchResult>& resultsWrite) : mResults(resultsWrite) {};

	// returns "true" once we're done
	void update() override = 0;
	
protected:
	std::vector<ScraperSearchResult>& mResults;
};

// a single HTTP request that needs to be processed to get the results
class ScraperHttpRequest : public ScraperRequest
{
public:
  ScraperHttpRequest(std::vector<ScraperSearchResult>& resultsWrite, const std::string& url, HttpReqOptions* options, bool isManualScrape);

  std::string getDependencyResponse(const std::string& id) const;

  void update() override;

	virtual bool isNotFound(HttpReq::Status status)
	{
		return status == HttpReq::REQ_404_NOTFOUND;
	}

protected:
	virtual bool process(const std::string& response, std::vector<ScraperSearchResult>& results) = 0;
	virtual void preProcess(const std::string& response) { }

private:
  void send(const std::string& url);
  void read();

  std::unique_ptr<HttpReq> mRequest;
  HttpReqOptions mOptions;
  EsScraperTries mTries;

  std::map<std::string, std::string> mResponses;
  std::string mDependencyId;

protected:
	std::string mUrl;
	std::queue<std::pair<std::string, std::string>> mDependencyQueue;
};

// a request to get a list of results
class ScraperSearchHandle : public AsyncHandle
{
	friend class Scraper;

public:
	ScraperSearchHandle();

	void update() override;
	inline const std::vector<ScraperSearchResult>& getResults() const { assert(mStatus != ASYNC_IN_PROGRESS); return mResults; }

protected:
	std::queue<std::unique_ptr<ScraperRequest>> mRequestQueue;
	std::vector<ScraperSearchResult> mResults;
};

typedef void (*generate_scraper_requests_func)(const ScraperSearchParams& params, std::queue< std::unique_ptr<ScraperRequest> >& requests, std::vector<ScraperSearchResult>& results);

// -------------------------------------------------------------------------

class ImageDownloadHandle : public AsyncHandle
{
public:
  ImageDownloadHandle(const std::string& url, const std::string& path, int maxWidth, int maxHeight);

  void update() override;

  int getPercent() override;
  std::string getImageFileName()
  {
	  return mSavePath;
  }

private:
  void finish();

  std::unique_ptr<HttpReq> mRequest;
  HttpReqOptions mOptions;
  EsScraperTries mTries;

  std::string mSavePath;
  int mMaxWidth;
  int mMaxHeight;
};

// Meta data asset downloading stuff.
class MDResolveHandle : public AsyncHandle
{
public:
	MDResolveHandle(const ScraperSearchResult& result, const ScraperSearchParams& search);

	void update() override;
	inline const ScraperSearchResult& getResult() const { return mResult; } //  assert(mStatus == ASYNC_DONE); -> FCA : Why ???

	std::string getCurrentItem() {
		return mCurrentItem;
	}

	int getPercent() override {
		return mPercent;
	}

private:
  struct Download
  {
	  MetaDataId id;
	  std::string url;
	  std::string path;
  };

  void setMedia(MetaDataId id, const std::string& path);
  void start();

  ScraperSearchResult mResult;
  std::queue<Download> mDownloads;   // the first one is under way
  std::unique_ptr<ImageDownloadHandle> mHandle;
  std::string mCurrentItem;
  int mPercent;
};

class Scraper
{
public:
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

	virtual	bool isSupportedPlatform(SystemData* system) = 0;
	virtual const std::set<ScraperMediaSource>& getSupportedMedias() = 0;

	virtual	bool hasMissingMedia(FileData* file);
	virtual	bool hasAnyMedia(FileData* file);

	std::unique_ptr<ScraperSearchHandle> search(const ScraperSearchParams& params);

	virtual	int getThreadCount(std::string &result) {
		return 1;
	}

	bool isMediaSupported(const ScraperMediaSource& md);
	uint32_t getMediaSet();   // 1 << ScraperMediaSource, for Rust

  protected:
	virtual void generateRequests(const ScraperSearchParams& params,
		std::queue<std::unique_ptr<ScraperRequest>>& requests,
		std::vector<ScraperSearchResult>& results) = 0;
};

//You can pass 0 for maxWidth or maxHeight to automatically keep the aspect ratio.
//Will overwrite the image at [path] with the new resized one.
//Returns true if successful, false otherwise.
bool resizeImage(const std::string& path, int maxWidth, int maxHeight);

#endif // ES_APP_SCRAPERS_SCRAPER_H
