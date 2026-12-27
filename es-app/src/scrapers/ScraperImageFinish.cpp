#include "scrapers/Scraper.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

// Gives the file the extension of what the site sent, and makes a large picture smaller
void ImageDownloadHandle::finish()
{
	const std::string type = mRequest->getResponseHeader("Content-Type");
	const std::string extension = Utils::RustText::text(es_scraper_extension(Utils::RustText::view(type)));
	if (!extension.empty() && extension != Utils::String::toLower(Utils::FileSystem::getExtension(mSavePath)))
	{
		const std::string path = Utils::FileSystem::changeExtension(mSavePath, extension);
		if (Utils::FileSystem::renameFile(mSavePath, path))
			mSavePath = path;
	}

	if (es_scraper_is_resized(Utils::RustText::view(mSavePath)))
		resizeImage(mSavePath, mMaxWidth, mMaxHeight);
}
