#include "HttpReq.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"

#include <chrono>
#include <thread>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;
using Utils::RustText::views;

namespace
{
	std::string cookiesPath()
	{
		return Utils::FileSystem::getGenericPath(Paths::getCachePath() + "/tmp");
	}

	std::string cookiesFile()
	{
		return Utils::FileSystem::getGenericPath(Utils::FileSystem::combine(cookiesPath(), "cookies.txt"));
	}

	void tell(bool isQuiet, int32_t status, EsText error)
	{
		if (isQuiet)
			LOG(LogDebug) << "HttpReq::onError (" << status << ") : " << text(error);
		else
			LOG(LogError) << "HttpReq::onError (" << status << ") : " << text(error);
	}

	EsHttpRequest* open(const std::string& url, const HttpReqOptions& options)
	{
		const std::string cookies = options.useCookieManager ? HttpReq::cookies() : "";
		const std::vector<EsText> headers = views(options.customHeaders);
		const EsHttpOptions request = {
			.file = view(options.outputFilename),
			.headers = { headers.data(), headers.size() },
			.content = view(options.dataToPost),
			.agent = view(options.userAgent),
			.cookies = view(cookies),
			.connectTimeout = options.connectTimeout,
			.isVerified = options.verifySsl,
			.isCompressed = options.acceptCompressed,
			.isQuiet = options.quietErrors,
			.useCache = Settings::UseFileCache(),
		};
		return es_http_open(view(url), &request, tell);
	}
}   // namespace

HttpReq::HttpReq(const std::string& url, const std::string& outputFilename)
    : mUrl(url), mRequest(open(url, HttpReqOptions(outputFilename)))
{
}

HttpReq::HttpReq(const std::string& url, HttpReqOptions* options)
    : mUrl(url), mRequest(open(url, options != nullptr ? *options : HttpReqOptions()))
{
}

void HttpReq::Close::operator()(EsHttpRequest* request) const
{
	es_http_close(request);
}

HttpReq::Status HttpReq::status()
{
	return static_cast<Status>(es_http_status(mRequest.get(), tell));
}

std::string HttpReq::getContent()
{
	std::string content;
	es_http_content(mRequest.get(), &content, append);
	return content;
}

std::string HttpReq::getErrorMsg()
{
	std::string error;
	es_http_error(mRequest.get(), &error, append);
	return error;
}

std::string HttpReq::getResponseHeader(const std::string& header)
{
	std::string value;
	es_http_header(mRequest.get(), view(header), &value, append);
	return value;
}

int HttpReq::getPercent()
{
	return es_http_percent(mRequest.get());
}

int64_t HttpReq::getPosition()
{
	return es_http_position(mRequest.get());
}

bool HttpReq::wait()
{
	while (status() == REQ_IN_PROGRESS)
		std::this_thread::sleep_for(std::chrono::milliseconds(20));

	return status() == REQ_SUCCESS;
}

std::string HttpReq::urlEncode(const std::string& s)
{
	std::string encoded;
	es_http_encode(view(s), &encoded, append);
	return encoded;
}

std::string HttpReq::cookies()
{
	Utils::FileSystem::createDirectory(cookiesPath());
	return cookiesFile();
}

void HttpReq::resetCookies()
{
	Utils::FileSystem::removeFile(cookiesFile());
}
