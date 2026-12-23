// The C++ code that es-utils/src/steam*.rs replaced.
// Requests of the Steam scraper: the ids found by a search by name, and the question that asks the
// store to describe them.
#include "SteamStoreInternal.h"

using namespace OldSteamStoreDetail;
using rapidjson::Value;

std::vector<uint32_t> OldSteamStore::parseSearch(const std::string& json, const std::string& title, bool keepOthers, size_t maxCount)
{
	std::vector<uint32_t> exact;
	std::vector<uint32_t> others;

	rapidjson::Document doc;
	doc.Parse(json.c_str());
	const Value& items = member(doc, "items");
	if (doc.HasParseError() || !items.IsArray())
		return exact;

	for (const auto& item : items.GetArray())
	{
		const Value& id = member(item, "id");
		if (!id.IsUint() || id.GetUint() == 0 || text(item, "type") != "app")
			continue;

		(isSameTitle(title, text(item, "name")) ? exact : others).push_back(id.GetUint());
	}

	if (keepOthers)
		exact.insert(exact.end(), others.cbegin(), others.cend());

	if (exact.size() > maxCount)
		exact.resize(maxCount);

	return exact;
}

std::string OldSteamStore::itemsRequest(const std::vector<uint32_t>& appIds, const std::string& language)
{
	std::string ids;
	for (const uint32_t id : appIds)
		ids += (ids.empty() ? "" : ",") + ("{\"appid\":" + std::to_string(id) + "}");

	return "{\"ids\":[" + ids + "],\"context\":{\"language\":\"" + language +
	    "\",\"country_code\":\"US\"},\"data_request\":{\"include_assets\":true,\"include_release\":true,\"include_trailers\":true,"
	    "\"include_basic_info\":true,\"include_screenshots\":true,\"include_reviews\":true,\"include_tag_count\":20}}";
}
