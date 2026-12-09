#include "HttpReq.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"
#include "Log.h"
#include <assert.h>
#include <thread>

#include <SDL3/SDL.h>
#include "Paths.h"

#include <unistd.h>

#include <mutex>
std::mutex mMutex;

// Asynchronous HTTP client built on the curl multi interface. One shared multi
// handle drives every request; s_requests maps the easy handle back to the
// HttpReq so status polling and completion can be dispatched without blocking
// the frontend. Request setup lives in HttpReqPerform.cpp, URL/cookie helpers
// in HttpReqUtils.cpp, and this file owns state transitions and callbacks.
CURLM* HttpReq::s_multi_handle = curl_multi_init();

std::map<CURL*, HttpReq*> HttpReq::s_requests;

void HttpReq::closeStream()
{
	if (mFile)
	{
		fflush(mFile);
		fclose(mFile);
		mFile = nullptr;
	}
}

HttpReq::~HttpReq()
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
}

HttpReq::Status HttpReq::status()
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
				HttpReq* req = s_requests[msg->easy_handle];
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
					int http_status_code;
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

std::string HttpReq::getContent()
{
	if (mFilePath.empty())
	{
		std::string content = mContent.str();

		// Inflate a gzip body libcurl did not decode: the server compressed it without being asked,
		// or the request did not opt in to acceptCompressed
		if (content.size() > 2 && (uint8_t)content[0] == 0x1F && (uint8_t)content[1] == 0x8B)
		{
			for (const auto& header : mResponseHeaders)
			{
				if (Utils::String::toLower(header.first) != "content-encoding")
					continue;

				std::string inflated;
				if (Utils::String::toLower(header.second).find("gzip") != std::string::npos && Utils::Zip::ZipFile::gunzip(content, inflated))
					return inflated;

				break;
			}
		}

		return content;
	}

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

void HttpReq::onError(const char* msg)
{
	mErrorMsg = msg;
	if (mQuietErrors)
		LOG(LogDebug) << "HttpReq::onError (" + std::to_string(mStatus) << ") : " + mErrorMsg;
	else
		LOG(LogError) << "HttpReq::onError (" + std::to_string(mStatus) << ") : " + mErrorMsg;
}

std::string HttpReq::getErrorMsg()
{
	return mErrorMsg;
}

std::string HttpReq::getResponseHeader(const std::string& header)
{
	auto it = mResponseHeaders.find(header);
	if (it != mResponseHeaders.cend())
		return it->second;

	return "";
}

size_t HttpReq::header_callback(char* buffer, size_t size, size_t nitems, void* userdata)
{
	HttpReq* request = ((HttpReq*)userdata);

	std::string data = Utils::String::trim(buffer);
	if (!data.empty() && !Utils::String::startsWith(data, "HTTP/"))
	{
		auto splitPost = data.find(':');
		if (splitPost != std::string::npos)
			request->mResponseHeaders[Utils::String::trim(data.substr(0, splitPost))] = Utils::String::trim(data.substr(splitPost + 1));
		else
			request->mResponseHeaders[data] = "";
	}

	return nitems * size;
}

// used as a curl callback
// size = size of an element, nmemb = number of elements
// return value is number of elements successfully read
size_t HttpReq::write_content(void* buff, size_t size, size_t nmemb, void* req_ptr)
{
	HttpReq* request = ((HttpReq*)req_ptr);

	if (request->mFilePath.empty())
	{
		((HttpReq*)req_ptr)->mContent.write((char*)buff, size * nmemb);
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

bool HttpReq::wait()
{
	while (status() == HttpReq::REQ_IN_PROGRESS)
		std::this_thread::sleep_for(std::chrono::milliseconds(20));

	return status() == HttpReq::REQ_SUCCESS;
}
