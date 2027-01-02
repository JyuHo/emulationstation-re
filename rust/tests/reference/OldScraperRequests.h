#pragma once

// The C++ code of the requests of the scrapers, before it was ported to Rust.

#include "scrapers/Scraper.h"

#include <utility>

namespace OldScraper
{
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
	// What the player reads and if the media is resized, from MDResolveHandle
	std::string download(MetaDataId id);
	// The size of a picture from resizeImage, or false if it does not change
	bool smaller(int w, int h, int& maxWidth, int& maxHeight);
}   // namespace OldScraper
