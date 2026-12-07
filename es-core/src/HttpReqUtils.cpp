#include "HttpReq.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Paths.h"

#include <SDL3/SDL.h>
#include <unistd.h>

std::string HttpReq::urlEncode(const std::string& s)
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

bool HttpReq::isUrl(const std::string& str)
{
	// the worst guess
	return (!str.empty() && !Utils::FileSystem::exists(str) &&
	    (str.find("http://") != std::string::npos || str.find("https://") != std::string::npos || str.find("www.") != std::string::npos));
}

std::string getCookiesContainerPath(bool createDirectory = true)
{
	std::string cookiesPath = Utils::FileSystem::getGenericPath(Paths::getCachePath() + std::string("/tmp"));
	if (createDirectory)
		Utils::FileSystem::createDirectory(cookiesPath);

	return Utils::FileSystem::getGenericPath(Utils::FileSystem::combine(cookiesPath, "cookies.txt"));
}

void HttpReq::resetCookies()
{
	auto path = getCookiesContainerPath(false);
	Utils::FileSystem::removeFile(path);
}

HttpReq::HttpReq(const std::string& url, const std::string& outputFilename)
    : mHandle(NULL), mStatus(REQ_IN_PROGRESS), mFile(NULL)   // NOLINT
{
	HttpReqOptions options;
	options.outputFilename = outputFilename;
	performRequest(url, &options);
}

HttpReq::HttpReq(const std::string& url, HttpReqOptions* options)
    : mHandle(NULL), mStatus(REQ_IN_PROGRESS), mFile(NULL)   // NOLINT
{
	performRequest(url, options);
}
