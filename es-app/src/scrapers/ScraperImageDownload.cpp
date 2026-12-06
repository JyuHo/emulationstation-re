#include "scrapers/Scraper.h"

#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/Uri.h"

#include <SDL3/SDL_timer.h>

#define OVERQUOTA_RETRY_DELAY 15000
#define OVERQUOTA_RETRY_COUNT 5

// A download handle owns the HTTP request and the target file path. The
// ScreenScraper URL is rewritten to request the configured image size.
ImageDownloadHandle::ImageDownloadHandle(const std::string& url, const std::string& path, int maxWidth, int maxHeight)
    : mSavePath(path), mMaxWidth(maxWidth), mMaxHeight(maxHeight)
{
	mRetryCount = 0;
	mOverQuotaPendingTime = 0;
	mOverQuotaRetryDelay = OVERQUOTA_RETRY_DELAY;
	mOverQuotaRetryCount = OVERQUOTA_RETRY_COUNT;

	HttpReqOptions options;
	options.outputFilename = path;

	if (url.find("screenscraper") != std::string::npos && url.find("/medias/") != std::string::npos)
	{
		auto splits = Utils::String::split(url, '/', true);
		if (splits.size() > 1)
			options.customHeaders.push_back("Referer: https://" + splits[1] + "/gameinfos.php?gameid=" + splits[splits.size() - 2] + "&action=onglet&zone=gameinfosmedias");
	}

	if (url.find("screenscraper") != std::string::npos && (path.find(".jpg") != std::string::npos || path.find(".png") != std::string::npos) && url.find("media=map") == std::string::npos)
	{
		Utils::Uri uri(url);

		if (maxWidth > 0)
		{
			uri.arguments.set("maxwidth", std::to_string(maxWidth));
			uri.arguments.set("maxheight", std::to_string(maxWidth));
		}
		else if (maxHeight > 0)
		{
			uri.arguments.set("maxwidth", std::to_string(maxHeight));
			uri.arguments.set("maxheight", std::to_string(maxHeight));
		}

		mRequest = new HttpReq(uri.toString(), &options);
	}
	else
		mRequest = new HttpReq(url, &options);
}

ImageDownloadHandle::~ImageDownloadHandle()
{
	delete mRequest;
}

int ImageDownloadHandle::getPercent()
{
	if (mRequest->status() == HttpReq::REQ_IN_PROGRESS)
		return mRequest->getPercent();

	return -1;
}
