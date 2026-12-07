#include "HttpReq.h"

#include <mutex>

extern std::mutex mMutex;
extern std::string getCookiesContainerPath(bool createDirectory = true);

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Paths.h"

#include <SDL3/SDL.h>
#include <unistd.h>

void HttpReq::performRequest(const std::string& url, HttpReqOptions* options)
{
	mUrl = url;
	mQuietErrors = options != nullptr && options->quietErrors;

	std::string outputFilename;

	if (options != nullptr && !options->outputFilename.empty())
		outputFilename = options->outputFilename;

	mFilePath = outputFilename;
	mPosition = -1;
	mPercent = -1;
	mHandle = curl_easy_init();

	if (mHandle == NULL)   // NOLINT
	{
		mStatus = REQ_IO_ERROR;
		onError("curl_easy_init failed");
		return;
	}

	// set the url
	CURLcode err = curl_easy_setopt(mHandle, CURLOPT_URL, url.c_str());
	if (err != CURLE_OK)
	{
		mStatus = REQ_IO_ERROR;
		onError(curl_easy_strerror(err));
		return;
	}

	err = curl_easy_setopt(mHandle, CURLOPT_BUFFERSIZE, 102400L);   // Batocera - 100kB instead of 16
	if (err != CURLE_OK)
	{
		mStatus = REQ_IO_ERROR;
		onError(curl_easy_strerror(err));
		return;
	}

	if (options != nullptr && !options->dataToPost.empty())
	{
		curl_easy_setopt(mHandle, CURLOPT_POST, 1L);
		curl_easy_setopt(mHandle, CURLOPT_POSTFIELDSIZE, options->dataToPost.length());
		curl_easy_setopt(mHandle, CURLOPT_COPYPOSTFIELDS, options->dataToPost.c_str());
	}

	if (options != nullptr && options->customHeaders.size() > 0)
	{
		struct curl_slist* hs = nullptr;

		for (auto header : options->customHeaders)   // NOLINT
			hs = curl_slist_append(hs, header.c_str());

		curl_easy_setopt(mHandle, CURLOPT_HTTPHEADER, hs);
	}

	// set curl to handle redirects
	err = curl_easy_setopt(mHandle, CURLOPT_FOLLOWLOCATION, 1L);
	if (err != CURLE_OK)
	{
		mStatus = REQ_IO_ERROR;
		onError(curl_easy_strerror(err));
		return;
	}

	// Ignore expired SSL certificates, unless the caller explicitly asked for verification
	if (options != nullptr && options->verifySsl)
	{
		curl_easy_setopt(mHandle, CURLOPT_SSL_VERIFYPEER, 1L);
		curl_easy_setopt(mHandle, CURLOPT_SSL_VERIFYHOST, 2L);
	}
	else
		curl_easy_setopt(mHandle, CURLOPT_SSL_VERIFYPEER, 0L);

	if (options != nullptr && options->acceptCompressed)
		curl_easy_setopt(mHandle, CURLOPT_ACCEPT_ENCODING, "");

	// set curl to connection timeout
	err = curl_easy_setopt(mHandle, CURLOPT_CONNECTTIMEOUT_MS, options != nullptr ? options->connectTimeout : 10000L);
	if (err != CURLE_OK)
	{
		mStatus = REQ_IO_ERROR;
		onError(curl_easy_strerror(err));
		return;
	}

	// set curl max redirects
	err = curl_easy_setopt(mHandle, CURLOPT_MAXREDIRS, 2L);
	if (err != CURLE_OK)
	{
		mStatus = REQ_IO_ERROR;
		onError(curl_easy_strerror(err));
		return;
	}

	// set curl restrict redirect protocols
#if CURL_AT_LEAST_VERSION(7, 85, 0)
	err = curl_easy_setopt(mHandle, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
#else
	err = curl_easy_setopt(mHandle, CURLOPT_REDIR_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
#endif

	if (err != CURLE_OK)
	{
		mStatus = REQ_IO_ERROR;
		onError(curl_easy_strerror(err));
		return;
	}

	// tell curl how to write the data
	err = curl_easy_setopt(mHandle, CURLOPT_WRITEFUNCTION, &HttpReq::write_content);
	if (err != CURLE_OK)
	{
		mStatus = REQ_IO_ERROR;
		onError(curl_easy_strerror(err));
		return;
	}

	// give curl a pointer to this HttpReq so we know where to write the data *to* in our write function
	err = curl_easy_setopt(mHandle, CURLOPT_WRITEDATA, this);
	if (err != CURLE_OK)
	{
		mStatus = REQ_IO_ERROR;
		onError(curl_easy_strerror(err));
		return;
	}

	// Set user agent
	std::string userAgent = options ? options->userAgent : HTTP_REQ_USERAGENT;
	if (!userAgent.empty())
	{
		err = curl_easy_setopt(mHandle, CURLOPT_USERAGENT, userAgent.c_str());
		if (err != CURLE_OK)
		{
			mStatus = REQ_IO_ERROR;
			onError(curl_easy_strerror(err));
			return;
		}
	}

	if (options == nullptr || options->useCookieManager)
	{
		std::string cookiesFile = getCookiesContainerPath();

		curl_easy_setopt(mHandle, CURLOPT_COOKIEFILE, cookiesFile.c_str());
		curl_easy_setopt(mHandle, CURLOPT_COOKIEJAR, cookiesFile.c_str());
	}

	curl_easy_setopt(mHandle, CURLOPT_HEADERFUNCTION, &HttpReq::header_callback);
	curl_easy_setopt(mHandle, CURLOPT_HEADERDATA, this);

	std::unique_lock<std::mutex> lock(mMutex);

	if (!mFilePath.empty())
	{
		mTempStreamPath = outputFilename + ".tmp";

		Utils::FileSystem::removeFile(mTempStreamPath);

		mFile = fopen(mTempStreamPath.c_str(), "wb");

		if (mFile == nullptr)
		{
			mStatus = REQ_IO_ERROR;
			onError("IO Error (disk is Readonly ?)");
			return;
		}

		mPosition = 0;
		Utils::FileSystem::removeFile(outputFilename);
	}

	// add the handle to our multi
	CURLMcode merr = curl_multi_add_handle(s_multi_handle, mHandle);
	if (merr != CURLM_OK)
	{
		closeStream();

		mStatus = REQ_IO_ERROR;
		onError(curl_multi_strerror(merr));
		return;
	}

	s_requests[mHandle] = this;
}
