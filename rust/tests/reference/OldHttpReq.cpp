#include "reference/OldHttpReq.h"

#include "Log.h"
#include "Paths.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"

#include <chrono>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <thread>

static std::mutex mMutex;

std::string OldHttpReq::urlEncode(const std::string& s)
{
	const std::string unreserved = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.~";

	std::string escaped = "";
	for (size_t i = 0; i < s.length(); i++)
	{
		if (unreserved.find_first_of(s[i]) != std::string::npos)
		{
			escaped.push_back(s[i]);
		}
		else
		{
			escaped.append("%");
			char buf[3];
			sprintf(buf, "%.2X", (unsigned char)s[i]);
			escaped.append(buf);
		}
	}
	return escaped;
}

static std::string getCookiesContainerPath(bool createDirectory = true)
{
	std::string cookiesPath = Utils::FileSystem::getGenericPath(Paths::getCachePath() + std::string("/tmp"));
	if (createDirectory)
		Utils::FileSystem::createDirectory(cookiesPath);

	return Utils::FileSystem::getGenericPath(Utils::FileSystem::combine(cookiesPath, "cookies.txt"));
}

void OldHttpReq::resetCookies()
{
	auto path = getCookiesContainerPath(false);
	Utils::FileSystem::removeFile(path);
}

OldHttpReq::OldHttpReq(const std::string& url, const std::string& outputFilename)
    : mHandle(NULL), mStatus(REQ_IN_PROGRESS), mFile(NULL)   // NOLINT
{
	HttpReqOptions options;
	options.outputFilename = outputFilename;
	performRequest(url, &options);
}

OldHttpReq::OldHttpReq(const std::string& url, HttpReqOptions* options)
    : mHandle(NULL), mStatus(REQ_IN_PROGRESS), mFile(NULL)   // NOLINT
{
	performRequest(url, options);
}

std::string OldHttpReq::decodeBody(const std::string& content) const
{
	const bool gzipMagic = content.size() > 2 && (uint8_t)content[0] == 0x1F && (uint8_t)content[1] == 0x8B;
	if (!gzipMagic)
		return content;

	for (const auto& header : mResponseHeaders)
	{
		if (header.first != "content-encoding")
			continue;

		std::string inflated;
		if (Utils::String::toLower(header.second).find("gzip") != std::string::npos && Utils::Zip::ZipFile::gunzip(content, inflated))
			return inflated;

		break;
	}

	return content;
}

void OldHttpReq::performRequest(const std::string& url, HttpReqOptions* options)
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
		for (const auto& header : options->customHeaders)
			mHeaders = curl_slist_append(mHeaders, header.c_str());

		curl_easy_setopt(mHandle, CURLOPT_HTTPHEADER, mHeaders);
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
	err = curl_easy_setopt(mHandle, CURLOPT_WRITEFUNCTION, &OldHttpReq::write_content);
	if (err != CURLE_OK)
	{
		mStatus = REQ_IO_ERROR;
		onError(curl_easy_strerror(err));
		return;
	}

	// give curl a pointer to this OldHttpReq so we know where to write the data *to* in our write function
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

	curl_easy_setopt(mHandle, CURLOPT_HEADERFUNCTION, &OldHttpReq::header_callback);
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

		// The file of before stays until the new one is whole
		mPosition = 0;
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

// Asynchronous HTTP client built on the curl multi interface. One shared multi
// handle drives every request; s_requests maps the easy handle back to the
// OldHttpReq so status polling and completion can be dispatched without blocking
// the frontend. Request setup lives in HttpReqPerform.cpp, URL/cookie helpers
// in HttpReqUtils.cpp, and this file owns state transitions and callbacks.
CURLM* OldHttpReq::s_multi_handle = curl_multi_init();

std::map<CURL*, OldHttpReq*> OldHttpReq::s_requests;

void OldHttpReq::closeStream()
{
	if (mFile)
	{
		fflush(mFile);
		fclose(mFile);
		mFile = nullptr;
	}
}

OldHttpReq::~OldHttpReq()
{
	std::unique_lock<std::mutex> lock(mMutex);

	closeStream();

	if (!mTempStreamPath.empty())
		Utils::FileSystem::removeFile(mTempStreamPath);

	if (mHandle)
	{
		s_requests.erase(mHandle);

		CURLMcode merr = curl_multi_remove_handle(s_multi_handle, mHandle);

		if (merr != CURLM_OK)
			LOG(LogError) << "Error removing curl_easy handle from curl_multi: " << curl_multi_strerror(merr);

		curl_easy_cleanup(mHandle);
	}
	curl_slist_free_all(mHeaders);
}

OldHttpReq::Status OldHttpReq::status()
{
	if (mStatus == REQ_IN_PROGRESS)
	{
		std::unique_lock<std::mutex> lock(mMutex);

		int handle_count;
		CURLMcode merr = curl_multi_perform(s_multi_handle, &handle_count);
		if (merr != CURLM_OK && merr != CURLM_CALL_MULTI_PERFORM)
		{
			closeStream();

			mStatus = REQ_IO_ERROR;
			onError(curl_multi_strerror(merr));
			return mStatus;
		}

		int msgs_left;
		CURLMsg* msg;
		while ((msg = curl_multi_info_read(s_multi_handle, &msgs_left)) != nullptr)
		{
			if (msg->msg == CURLMSG_DONE)
			{
				OldHttpReq* req = s_requests[msg->easy_handle];
				if (req == NULL)
				{
					LOG(LogError) << "Cannot find easy handle!";
					continue;
				}

				req->closeStream();

				if (req->mStatus == REQ_FILESTREAM_ERROR)
				{
					std::string err = "File stream error (disk full ?)";
					req->onError(err.c_str());
				}
				else if (msg->data.result == CURLE_OK)
				{
					long http_status_code = 0;   // curl writes a long
					curl_easy_getinfo(msg->easy_handle, CURLINFO_RESPONSE_CODE, &http_status_code);

					if (http_status_code < 200 || http_status_code > 299)
					{
						std::string err;

						if (http_status_code >= 400 && http_status_code <= 503)
						{
							if (req->mFilePath.empty())
							{
								auto content = req->getContent();
								if (!content.empty() && content.find("<body") != std::string::npos)
								{
									// Parse response HTML & extract body
									auto body = Utils::String::extractString(content, "<body", "</body>", true);
									body = Utils::String::replace(body, "\r", "");
									body = Utils::String::replace(body, "\n", "");
									body = Utils::String::replace(body, "</p>", "\r\n");
									body = Utils::String::replace(body, "<br>", "\r\n");
									body = Utils::String::replace(body, "<hr>", "\r\n");
									body = Utils::String::removeHtmlTags(body);

									if (!body.empty())
										err = "HTTP status " + std::to_string(http_status_code) + "\r\n" + body;
								}
								else
									err = content;
							}

							if (http_status_code > 500)
								req->mStatus = REQ_IO_ERROR;
							else
								req->mStatus = (Status)http_status_code;
						}
						else
							req->mStatus = REQ_IO_ERROR;

						if (err.empty())
							err = "HTTP status " + std::to_string(http_status_code);

						req->onError(err.c_str());
					}
					else
					{
						if (!req->mFilePath.empty())
						{
							bool renamed = Utils::FileSystem::renameFile(req->mTempStreamPath.c_str(), req->mFilePath.c_str());
							if (!renamed)
							{
								// Strange behaviour on Windows : sometimes std::rename fails if it's done too early after closing stream
								// Copy file instead & try to delete it
								if (Utils::FileSystem::copyFile(req->mTempStreamPath, req->mFilePath))
									renamed = true;
							}

							if (renamed)
								req->mStatus = REQ_SUCCESS;
							else
							{
								req->mStatus = REQ_IO_ERROR;
								req->onError("file rename failed");
							}
						}
						else
							req->mStatus = REQ_SUCCESS;
					}
				}
				else
				{
					req->mStatus = REQ_IO_ERROR;
					req->onError(curl_easy_strerror(msg->data.result));
				}
			}
		}
	}

	return mStatus;
}

std::string OldHttpReq::getContent()
{
	if (mFilePath.empty())
		return decodeBody(mContent.str());

	try
	{
		closeStream();

		if (!Utils::FileSystem::exists(mTempStreamPath))
			return "";

		std::ifstream ifs(mTempStreamPath, std::ios_base::in | std::ios_base::binary);
		if (ifs.bad())
			return "";

		std::stringstream ofs;
		ofs << ifs.rdbuf();
		ifs.close();

		return ofs.str();
	}
	catch (...)
	{
		LOG(LogError) << "Error getting Http request content";
	}

	return "";
}

void OldHttpReq::onError(const char* msg)
{
	mErrorMsg = msg;
	if (mQuietErrors)
		LOG(LogDebug) << "HttpReq::onError (" + std::to_string(mStatus) << ") : " + mErrorMsg;
	else
		LOG(LogError) << "HttpReq::onError (" + std::to_string(mStatus) << ") : " + mErrorMsg;
}

std::string OldHttpReq::getErrorMsg()
{
	return mErrorMsg;
}

std::string OldHttpReq::getResponseHeader(const std::string& header)
{
	auto it = mResponseHeaders.find(Utils::String::toLower(header));
	if (it != mResponseHeaders.cend())
		return it->second;

	return "";
}

size_t OldHttpReq::header_callback(char* buffer, size_t size, size_t nitems, void* userdata)
{
	OldHttpReq* request = ((OldHttpReq*)userdata);

	std::string data = Utils::String::trim(std::string(buffer, size * nitems));
	if (!data.empty() && !Utils::String::startsWith(data, "HTTP/"))
	{
		auto splitPost = data.find(':');
		if (splitPost != std::string::npos)
			request->mResponseHeaders[Utils::String::toLower(Utils::String::trim(data.substr(0, splitPost)))] = Utils::String::trim(data.substr(splitPost + 1));
		else
			request->mResponseHeaders[data] = "";
	}

	return nitems * size;
}

// used as a curl callback
// size = size of an element, nmemb = number of elements
// return value is number of elements successfully read
size_t OldHttpReq::write_content(void* buff, size_t size, size_t nmemb, void* req_ptr)
{
	OldHttpReq* request = ((OldHttpReq*)req_ptr);

	if (request->mFilePath.empty())
	{
		((OldHttpReq*)req_ptr)->mContent.write((char*)buff, size * nmemb);
		return size * nmemb;
	}

	FILE* file = request->mFile;
	if (file == nullptr)
		return 0;

	size_t rs = size * nmemb;
	fwrite(buff, 1, rs, file);
	if (ferror(file))
	{
		request->closeStream();
		request->mStatus = REQ_FILESTREAM_ERROR;
		request->mErrorMsg = "IO ERROR (DISK FULL?)";

		return 0;
	}

	curl_off_t cl = 0;
	if (!curl_easy_getinfo(request->mHandle, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &cl))
	{
		request->mPosition += rs;

		if (cl <= 0)
			request->mPercent = -1;
		else
			request->mPercent = (int)(request->mPosition * 100LL / cl);
	}

	return nmemb;
}

bool OldHttpReq::wait()
{
	while (status() == OldHttpReq::REQ_IN_PROGRESS)
		std::this_thread::sleep_for(std::chrono::milliseconds(20));

	return status() == OldHttpReq::REQ_SUCCESS;
}
