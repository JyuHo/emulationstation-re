// The C++ code that es-utils/src/steam*.rs replaced.
// Pictures of the SteamGridDB API: what to ask for, and which one of the answer to take.
#include "SteamGridDBData.h"
#include "SteamStoreInternal.h"

using namespace OldSteamStoreDetail;
using rapidjson::Value;

namespace
{
	const int FULL_HD_WIDTH = 1920;

	// Only pictures of the site itself, in a format ES reads.
	bool isUsableUrl(const std::string& url)
	{
		const std::string scheme = "https://";
		const std::string domain = ".steamgriddb.com";
		if (url.compare(0, scheme.size(), scheme) != 0)
			return false;

		const std::string host = url.substr(scheme.size(), url.find('/', scheme.size()) - scheme.size());
		if (host.size() <= domain.size() || host.compare(host.size() - domain.size(), domain.size(), domain) != 0)
			return false;

		const std::string path = url.substr(0, url.find('?'));
		const auto dot = path.rfind('.');
		const std::string extension = dot == std::string::npos ? "" : path.substr(dot);
		return extension == ".png" || extension == ".jpg" || extension == ".jpeg";
	}
}   // namespace

std::string OldSteamGridDB::imagesPath(Kind kind, const std::string& reference)
{
	const std::string filters = "types=static&nsfw=false&humor=false&mimes=image/png";

	if (kind == Kind::Box)
		return "grids/" + reference + "?" + filters + ",image/jpeg&dimensions=600x900,660x930,342x482";

	if (kind == Kind::Logo)
		return "logos/" + reference + "?" + filters;

	return "heroes/" + reference + "?" + filters + ",image/jpeg";
}

std::string OldSteamGridDB::parseImage(const std::string& json, Kind kind)
{
	rapidjson::Document document;
	document.Parse(json.c_str(), json.size());

	const Value& images = member(document, "data");
	if (!images.IsArray())
		return "";

	std::string best;
	for (const auto& image : images.GetArray())
	{
		const std::string url = text(image, "url");
		if (!isUsableUrl(url))
			continue;

		if (kind != Kind::FanArt || number(image, "width", 0) <= FULL_HD_WIDTH)
			return url;

		if (best.empty())
			best = url;
	}

	return best;
}
