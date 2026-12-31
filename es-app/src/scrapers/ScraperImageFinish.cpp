#include "scrapers/Scraper.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

// Gives the file the extension of what the site sent, and makes a large picture smaller
void ImageDownloadHandle::finish()
{
	const std::string type = mRequest->getResponseHeader("Content-Type");
	std::string path;
	if (es_scraper_finished_path(Utils::RustText::view(mSavePath), Utils::RustText::view(type), &path, Utils::RustText::append))
	{
		if (Utils::FileSystem::renameFile(mSavePath, path))
			mSavePath = path;
	}

	if (es_scraper_is_resized(Utils::RustText::view(mSavePath)))
		resizeImage(mSavePath, mMaxWidth, mMaxHeight);
}
