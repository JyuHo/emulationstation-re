#include "updates/ReleaseList.h"

// Reads the tags of the list, and keeps the newest one. Those that are not versions are left out:
// the tag becomes a part of the address of the download.

#include "updates/Release.h"

#include <rapidjson/document.h>

#include <regex>

namespace selfupdate
{
	namespace
	{
		std::string tagOf(const rapidjson::Value& release)
		{
			if (!release.IsObject())
				return "";
			auto tag = release.FindMember("tag_name");
			return tag != release.MemberEnd() && tag->value.IsString() ? tag->value.GetString() : "";
		}
	}   // namespace

	std::string newestTag(const std::string& json)
	{
		rapidjson::Document doc;
		doc.Parse(json.c_str());
		if (doc.HasParseError() || !doc.IsArray())
			return "";

		static const std::regex version("^v[0-9]+([.][0-9]+)*(-[0-9A-Za-z.]+)?$");
		std::string newest;
		for (auto& release : doc.GetArray())
		{
			const std::string tag = tagOf(release);
			if (std::regex_match(tag, version) && (newest.empty() || compareVersions(tag, newest) > 0))
				newest = tag;
		}
		return newest;
	}
}   // namespace selfupdate
