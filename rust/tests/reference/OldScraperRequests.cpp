#include "OldScraperRequests.h"

#include "LocaleES.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/Uri.h"

#include <SDL3/SDL_timer.h>
#include <map>

#define OVERQUOTA_RETRY_DELAY 15000
#define OVERQUOTA_RETRY_COUNT 5

namespace OldScraper
{
// ScraperHttpRequest
ScraperHttpRequest::ScraperHttpRequest(std::vector<ScraperSearchResult>& resultsWrite, const std::string& url, HttpReqOptions* options, bool isManualScrape)
    : ScraperRequest(resultsWrite), mIsManualScrape(isManualScrape)
{
	setStatus(ASYNC_IN_PROGRESS);

	if (options != nullptr)
		mOptions = *options;

	mRequest = new HttpReq(url, &mOptions);
	mUrl = url;
	mRetryCount = 0;
	mOverQuotaPendingTime = 0;
	mOverQuotaRetryDelay = OVERQUOTA_RETRY_DELAY;
	mOverQuotaRetryCount = OVERQUOTA_RETRY_COUNT;
}

ScraperHttpRequest::~ScraperHttpRequest()
{
	delete mRequest;
}

std::string ScraperHttpRequest::getDependencyResponse(const std::string& id) const
{
	auto it = mResponses.find(id);
	if (it == mResponses.cend())
		return "";

	return it->second;
}

void ScraperHttpRequest::update()
{
	if (mOverQuotaPendingTime > 0)
	{
		int lastTime = SDL_GetTicks();
		if (lastTime - mOverQuotaPendingTime > mOverQuotaRetryDelay)
		{
			mOverQuotaPendingTime = 0;

			LOG(LogDebug) << "REQ_429_TOOMANYREQUESTS : Retrying";

			std::string url = mRequest->getUrl();
			delete mRequest;
			mRequest = new HttpReq(url, &mOptions);
		}

		return;
	}

	HttpReq::Status status = mRequest->status();

	// not ready yet
	if (status == HttpReq::REQ_IN_PROGRESS)
		return;

	if (status == HttpReq::REQ_SUCCESS)
	{
		std::string body = mRequest->getContent();
		mResponses[mDependencyId] = body;

		if (mDependencyId.empty())
			preProcess(body);

		if (!mDependencyQueue.empty())
		{
			auto item = mDependencyQueue.front();
			mDependencyQueue.pop();

			mDependencyId = item.first;
			std::string url = item.second;
			delete mRequest;
			mRequest = new HttpReq(url, &mOptions);
			return;
		}

		setStatus(ASYNC_DONE);   // if process() has an error, status will be changed to ASYNC_ERROR
		process(mResponses[""], mResults);
		return;
	}

	if (status == HttpReq::REQ_429_TOOMANYREQUESTS)
	{
		mRetryCount++;
		if (mRetryCount >= mOverQuotaRetryCount)
		{
			setStatus(ASYNC_DONE);   // Ignore error
			return;
		}

		auto retryDelay = mRequest->getResponseHeader("Retry-After");
		if (!retryDelay.empty())
			mOverQuotaRetryDelay = Utils::String::toInteger(retryDelay) * 1000;

		// a manual scrape does not wait more than 2 seconds: it shows the error
		if (!retryOn249() && mOverQuotaRetryDelay > 2000)
		{
			setError(429, _("Requests limit exceeded"));
			return;
		}

		setStatus(ASYNC_IN_PROGRESS);

		mOverQuotaPendingTime = SDL_GetTicks();
		LOG(LogDebug) << "REQ_429_TOOMANYREQUESTS : Retrying in " << mOverQuotaRetryDelay << " seconds";
		return;
	}

	// Ignored errors
	if (isNotFound(status) || status == HttpReq::REQ_IO_ERROR)
	{
		setStatus(ASYNC_DONE);
		return;
	}

	// Blocking errors
	if (status != HttpReq::REQ_SUCCESS)
	{
		setError(status, Utils::String::removeHtmlTags(mRequest->getErrorMsg()));
		return;
	}

	// everything else is some sort of error
	LOG(LogError) << "ScraperHttpRequest network error (status: " << status << ") - " << mRequest->getErrorMsg();
	setError(Utils::String::removeHtmlTags(mRequest->getErrorMsg()));
}

// A download handle owns the HTTP request and the target file path. The
// ScreenScraper URL is rewritten to request the configured image size.
ImageDownloadHandle::ImageDownloadHandle(const std::string& url, const std::string& path, int maxWidth, int maxHeight)
    : mSavePath(path), mMaxWidth(maxWidth), mMaxHeight(maxHeight)
{
	mRetryCount = 0;
	mOverQuotaPendingTime = 0;
	mOverQuotaRetryDelay = OVERQUOTA_RETRY_DELAY;
	mOverQuotaRetryCount = OVERQUOTA_RETRY_COUNT;

	mOptions.outputFilename = path;

	if (url.find("screenscraper") != std::string::npos && url.find("/medias/") != std::string::npos)
	{
		auto splits = Utils::String::split(url, '/', true);
		if (splits.size() > 1)
			mOptions.customHeaders.push_back("Referer: https://" + splits[1] + "/gameinfos.php?gameid=" + splits[splits.size() - 2] + "&action=onglet&zone=gameinfosmedias");
	}

	if (url.find("screenscraper") != std::string::npos && (path.find(".jpg") != std::string::npos || path.find(".png") != std::string::npos) && url.find("media=map") == std::string::npos)
	{
		Utils::Uri uri(url);

		if (maxWidth > 0)
		{
			uri.setArgument("maxwidth", std::to_string(maxWidth));
			uri.setArgument("maxheight", std::to_string(maxWidth));
		}
		else if (maxHeight > 0)
		{
			uri.setArgument("maxwidth", std::to_string(maxHeight));
			uri.setArgument("maxheight", std::to_string(maxHeight));
		}

		mRequest = new HttpReq(uri.toString(), &mOptions);
	}
	else
		mRequest = new HttpReq(url, &mOptions);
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

// Polls the request, retries quota errors and fixes the file extension from the
// Content-Type before optionally resizing the downloaded image.
void ImageDownloadHandle::update()
{
	if (mOverQuotaPendingTime > 0)
	{
		int lastTime = SDL_GetTicks();
		if (lastTime - mOverQuotaPendingTime > mOverQuotaRetryDelay)
		{
			mOverQuotaPendingTime = 0;

			LOG(LogDebug) << "REQ_429_TOOMANYREQUESTS : Retrying";

			std::string url = mRequest->getUrl();
			delete mRequest;
			mRequest = new HttpReq(url, &mOptions);
		}

		return;
	}

	HttpReq::Status status = mRequest->status();

	if (status == HttpReq::REQ_IN_PROGRESS)
		return;

	// ScreenScraper answers 429 with a Retry-After header. Retry a few times,
	// then give up without failing the whole scrape.
	if (status == HttpReq::REQ_429_TOOMANYREQUESTS)
	{
		mRetryCount++;
		if (mRetryCount >= mOverQuotaRetryCount)
		{
			setStatus(ASYNC_DONE);   // Ignore error
			return;
		}

		setStatus(ASYNC_IN_PROGRESS);

		auto retryDelay = mRequest->getResponseHeader("Retry-After");
		if (!retryDelay.empty())
		{
			mOverQuotaRetryCount = 1;
			mOverQuotaRetryDelay = Utils::String::toInteger(retryDelay) * 1000;
		}

		mOverQuotaPendingTime = SDL_GetTicks();
		LOG(LogDebug) << "REQ_429_TOOMANYREQUESTS : Retrying in " << mOverQuotaRetryDelay << " seconds";
		return;
	}

	// Ignored errors
	if (status == HttpReq::REQ_404_NOTFOUND || status == HttpReq::REQ_IO_ERROR)
	{
		setStatus(ASYNC_DONE);
		return;
	}

	// Blocking errors
	if (status != HttpReq::REQ_SUCCESS)
	{
		setError(status, Utils::String::removeHtmlTags(mRequest->getErrorMsg()));
		return;
	}

	if (status == HttpReq::REQ_SUCCESS && mStatus == ASYNC_IN_PROGRESS)
	{
		std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(mSavePath));

		// Make sure extension is the good one, according to the response 'Content-Type'
		std::string contentType = mRequest->getResponseHeader("Content-Type");
		if (!contentType.empty())
		{
			const std::string trueExtension = getExtension(contentType);
			if (!trueExtension.empty() && trueExtension != ext)
			{
				auto newFileName = Utils::FileSystem::changeExtension(mSavePath, trueExtension);
				if (Utils::FileSystem::renameFile(mSavePath, newFileName))
				{
					mSavePath = newFileName;
					ext = trueExtension;
				}
			}
		}

		// It's an image ?
		if (mSavePath.find("-fanart") == std::string::npos && mSavePath.find("-bezel") == std::string::npos && mSavePath.find("-map") == std::string::npos && (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".bmp" || ext == ".gif"))
		{
			try
			{
				resizeImage(mSavePath, mMaxWidth, mMaxHeight);
			}
			catch (...)
			{
			}
		}
	}

	setStatus(ASYNC_DONE);
}

// The extension of the files of this type, or nothing when it is not known: the file then keeps its name
std::string ImageDownloadHandle::getExtension(const std::string& contentType)
{
	static const std::map<std::string, std::string> extensions = {
		{ "image/avif", ".avif" },
		{ "image/bmp", ".bmp" },
		{ "image/gif", ".gif" },
		{ "image/jpeg", ".jpg" },
		{ "image/jpg", ".jpg" },
		{ "image/png", ".png" },
		{ "image/svg+xml", ".svg" },
		{ "image/webp", ".webp" },
		{ "video/mp4", ".mp4" },
		{ "video/quicktime", ".mov" },
		{ "video/webm", ".webm" },
		{ "video/x-matroska", ".mkv" },
		{ "video/x-msvideo", ".avi" },
	};

	// "image/svg+xml; charset=utf-8"
	const std::string type = Utils::String::toLower(Utils::String::trim(contentType.substr(0, contentType.find(';'))));
	const auto found = extensions.find(type);
	return found == extensions.cend() ? "" : found->second;
}

std::string savePlace(MetaDataId metadataId)
{
	std::string suffix = "image";
	std::string folder = "images";

	// The suffix keeps several assets of the same game from colliding; videos
	// and manuals also get a dedicated folder.
	switch (metadataId)
	{
	case MetaDataId::Thumbnail:
		suffix = "thumb";
		break;
	case MetaDataId::Marquee:
		suffix = "marquee";
		break;
	case MetaDataId::Video:
		suffix = "video";
		folder = "videos";
		break;
	case MetaDataId::FanArt:
		suffix = "fanart";
		break;
	case MetaDataId::BoxBack:
		suffix = "boxback";
		break;
	case MetaDataId::BoxArt:
		suffix = "box";
		break;
	case MetaDataId::Wheel:
		suffix = "wheel";
		break;
	case MetaDataId::TitleShot:
		suffix = "titleshot";
		break;
	case MetaDataId::Manual:
		suffix = "manual";
		folder = "manuals";
		break;
	case MetaDataId::Magazine:
		suffix = "magazine";
		folder = "magazines";
		break;
	case MetaDataId::Map:
		suffix = "map";
		break;
	case MetaDataId::Cartridge:
		suffix = "cartridge";
		break;
	case MetaDataId::Bezel:
		suffix = "bezel";
		break;
	default:
		break;
	}

	return folder + "/" + suffix;
}

std::string saveAsPath(const std::string& root, const std::string& gamePath, MetaDataId id, const std::string& extension)
{
	const std::string place = savePlace(id);
	const size_t slash = place.find('/');
	const std::string folder = place.substr(0, slash);
	const std::string suffix = place.substr(slash + 1);
	const std::string folderPath = root + "/" + folder + "/";
	return folderPath + Utils::FileSystem::getStem(gamePath) + "-" + suffix + extension;
}

std::string finishedPath(const std::string& path, const std::string& contentType)
{
	const std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(path));
	if (contentType.empty())
		return "";
	const std::string trueExtension = ImageDownloadHandle::getExtension(contentType);
	if (trueExtension.empty() || trueExtension == ext)
		return "";
	return Utils::FileSystem::changeExtension(path, trueExtension);
}

// es-app/src/scrapers/ScraperResolveHandle.cpp at tag v4.0.0 (991edc886), MDResolveHandle::start:
// const int width = place.isResized ? Settings::getInstance()->getInt("ScraperResizeWidth") : 0;
// const int height = place.isResized ? Settings::getInstance()->getInt("ScraperResizeHeight") : 0;
// place.isResized is the resize flag that the old download() below returns.
std::pair<int, int> resizeSize(MetaDataId id, int width, int height)
{
	const bool isResized = download(id).find(" resized") != std::string::npos;
	return { isResized ? width : 0, isResized ? height : 0 };
}

std::string download(MetaDataId id)
{
		bool resize = true;

		std::string suffix = "image";
		switch (id)
		{
		case MetaDataId::Video:
			suffix = "video";
			resize = false;
			break;
		case MetaDataId::FanArt:
			suffix = "fanart";
			resize = false;
			break;
		case MetaDataId::BoxBack:
			suffix = "boxback";
			resize = false;
			break;
		case MetaDataId::BoxArt:
			suffix = "box";
			resize = false;
			break;
		case MetaDataId::Wheel:
			suffix = "wheel";
			resize = false;
			break;
		case MetaDataId::TitleShot:
			suffix = "titleshot";
			break;
		case MetaDataId::Manual:
			suffix = "manual";
			resize = false;
			break;
		case MetaDataId::Magazine:
			suffix = "magazine";
			resize = false;
			break;
		case MetaDataId::Map:
			suffix = "map";
			resize = false;
			break;
		case MetaDataId::Cartridge:
			suffix = "cartridge";
			break;
		case MetaDataId::Bezel:
			suffix = "bezel";
			resize = false;
			break;
		default:
			break;
		}

		return suffix + (resize ? " resized" : "");
}

bool smaller(int w, int h, int& maxWidth, int& maxHeight)
{
	if (maxWidth == 0 && maxHeight == 0)
		return false;

	float width = (float)w;
	float height = (float)h;

	if (width == 0 || height == 0)
		return false;

	if (maxWidth == 0)
		maxWidth = (int)((maxHeight / height) * width);
	else if (maxHeight == 0)
		maxHeight = (int)((maxWidth / width) * height);

	return !(width <= maxWidth && height <= maxHeight);
}
}   // namespace OldScraper
