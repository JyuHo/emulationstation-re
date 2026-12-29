#pragma once

// How the list of the themes and the description of a repository of GitHub were read, before their Rust version

#include "es_rust.h"
#include "utils/JsonDocument.h"
#include "utils/JsonLoose.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace old_downloads
{
	struct Theme
	{
		std::string name;
		std::string url;
		std::string author;
		std::string lastUpdate;
		std::string image;
		int upToDate;
		int size;

		bool operator==(const Theme&) const = default;
	};

	inline std::vector<Theme> themes(const std::string& json, const std::string& url)
	{
		std::vector<Theme> res;
		Utils::Json::Document doc;
		if (!doc.parse(json))
			return res;

		for (const Utils::Json::Value& item : doc.root()["data"].children())
		{
			Theme bt;
			bt.name = Utils::Json::looseText(item["theme"]);
			bt.url = Utils::Json::looseText(item["theme_url"]);
			bt.author = Utils::Json::looseText(item["author"]);
			bt.lastUpdate = Utils::Json::looseText(item["last_update"]);
			bt.upToDate = Utils::Json::looseInt(item["up_to_date"]);
			bt.size = Utils::Json::looseInt(item["size"]);

			// A path relative to the list, or a full URL
			auto screenShot = Utils::Json::looseText(item["screenshot"]);
			if (Utils::String::startsWith(screenShot, "https://") || Utils::String::startsWith(screenShot, "http://"))
				bt.image = screenShot;
			else if (!screenShot.empty())
				bt.image = Utils::RustText::text(es_path_parent(Utils::RustText::view(url))) + "/" + screenShot;

			res.push_back(bt);
		}
		return res;
	}

	inline std::string defaultBranch(const std::string& content)
	{
		std::string ret = "master";
		const std::string default_branch = "\"default_branch\": ";
		auto pos = content.find(default_branch);
		if (pos != std::string::npos)
		{
			auto end = content.find(",", pos);
			if (end != std::string::npos)
				ret = Utils::String::replace(content.substr(pos + default_branch.length(), end - pos - default_branch.length()), "\"", "");
		}
		return ret;
	}

	inline int64_t size(const std::string& content)
	{
		auto pos = content.find("\"size\": ");
		if (pos != std::string::npos)
		{
			auto end = content.find(",", pos);
			if (end != std::string::npos)
				return atoi(content.substr(pos + 8, end - pos - 8).c_str()) * 1024LL;
		}
		return 0;
	}
}   // namespace old_downloads
