#include "scrapers/Scraper.h"

#include "utils/StringUtil.h"

#include <map>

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
