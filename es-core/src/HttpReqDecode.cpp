#include "HttpReq.h"

#include "utils/StringUtil.h"
#include "utils/ZipFile.h"

#include <cstdint>

std::string HttpReq::decodeBody(const std::string& content) const
{
	const bool gzipMagic = content.size() > 2 && (uint8_t)content[0] == 0x1F && (uint8_t)content[1] == 0x8B;
	if (!gzipMagic)
		return content;

	for (const auto& header : mResponseHeaders)
	{
		if (Utils::String::toLower(header.first) != "content-encoding")
			continue;

		std::string inflated;
		if (Utils::String::toLower(header.second).find("gzip") != std::string::npos && Utils::Zip::ZipFile::gunzip(content, inflated))
			return inflated;

		break;
	}

	return content;
}
