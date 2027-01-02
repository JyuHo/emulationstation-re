#pragma once

// The C++ code of the requests of the scrapers, before it was ported to Rust.

#include "scrapers/Scraper.h"

#include <utility>

namespace OldScraper
{
// a single HTTP request that needs to be processed to get the results
class ScraperHttpRequest : public ScraperRequest
{
public:
  ScraperHttpRequest(std::vector<ScraperSearchResult>& resultsWrite, const std::string& url, HttpReqOptions* options, bool isManualScrape);
  ~ScraperHttpRequest() override;

  std::string getDependencyResponse(const std::string& id) const;

  void update() override;
  // a manual scrape shows the error instead of waiting for the quota
  virtual bool retryOn249()
  {
	  return !mIsManualScrape;
  }
	virtual bool isNotFound(HttpReq::Status status)
	{
		return status == HttpReq::REQ_404_NOTFOUND;
	}

protected:
	virtual bool process(const std::string& response, std::vector<ScraperSearchResult>& results) = 0;
	virtual void preProcess(const std::string& response) { }

private:
	HttpReq* mRequest;
	HttpReqOptions mOptions;
	int	mRetryCount;

	int mOverQuotaPendingTime;
	int mOverQuotaRetryDelay;
	int mOverQuotaRetryCount;
	bool mIsManualScrape;

	std::map<std::string, std::string> mResponses;
	std::string mDependencyId;

protected:
	std::string mUrl;
	std::queue<std::pair<std::string, std::string>> mDependencyQueue;
	void addDependency(const std::string& id, const std::string& url) { mDependencyQueue.push({ id, url }); }
};

class ImageDownloadHandle : public AsyncHandle
{
public:
	ImageDownloadHandle(const std::string& url, const std::string& path, int maxWidth, int maxHeight);
	~ImageDownloadHandle() override;

	void update() override;

	int getPercent() override;
	std::string getImageFileName() { return mSavePath; }
	static std::string getExtension(const std::string& contentType);

private:

  HttpReq* mRequest;
  HttpReqOptions mOptions;

  int mRetryCount;
  int mOverQuotaPendingTime;
  int mOverQuotaRetryDelay;
  int mOverQuotaRetryCount;

  std::string mSavePath;
  int mMaxWidth;
  int mMaxHeight;
};

	// The end of the name of a media and its folder, from Scraper::getSaveAsPath
	std::string savePlace(MetaDataId id);
	// The whole path of a media, from Scraper::getSaveAsPath
	std::string saveAsPath(const std::string& root, const std::string& gamePath, MetaDataId id, const std::string& extension);
	// The new name of a downloaded media, or empty when it keeps its name
	std::string finishedPath(const std::string& path, const std::string& contentType);
	// What the player reads and if the media is resized, from MDResolveHandle
	std::string download(MetaDataId id);
	// The largest sizes of a media, from MDResolveHandle::start (ScraperResolveHandle.cpp)
	std::pair<int, int> resizeSize(MetaDataId id, int width, int height);
	// The size of a picture from resizeImage, or false if it does not change
	bool smaller(int w, int h, int& maxWidth, int& maxHeight);
}   // namespace OldScraper
