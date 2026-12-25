#pragma once
#ifndef ES_REFERENCE_OLD_ROMM_LISTS_H
#define ES_REFERENCE_OLD_ROMM_LISTS_H

#include "romm/RommCollectionsData.h"
#include "romm/RommFirmwareList.h"
#include "romm/RommJson.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

// The C++ code that es-utils/src/romm_collections.rs replaced, with the reading of the BIOS files (romm_bios.rs).
namespace OldRommLists
{
	using namespace Romm;

	inline void readCollections(const Utils::Json::Value& root, bool smart, long long myUserId, const CollectionGames& romFiles, std::vector<RommCollection>& collections)
	{
		for (const Utils::Json::Value& item : root.children())
		{
			long long id = Json::integer(item, "id", 0);
			if (id <= 0)
				continue;

			RommCollection c;
			c.key = std::string(smart ? "s" : "c") + std::to_string(id);
			c.smart = smart;
			c.name = Json::str(item, "name");
			c.updatedAt = Json::str(item, "updated_at");
			c.favorite = !smart && myUserId >= 0 && Json::boolean(item, "is_favorite", false) && Json::integer(item, "user_id", -2) == myUserId;
			c.owner = Json::str(item, "owner_username");
			c.mine = myUserId < 0 || Json::integer(item, "user_id", myUserId) == myUserId;

			const Utils::Json::Value ids = item["rom_ids"];
			if (ids.isArray())
			{
				for (const Utils::Json::Value& v : ids.children())
				{
					if (!v.isInteger() || !std::in_range<int>(v.integer()))
						continue;

					auto game = romFiles.find(static_cast<int>(v.integer()));
					if (game != romFiles.cend())
						c.games.push_back(game->second);
				}
			}

			std::sort(c.games.begin(), c.games.end());
			collections.push_back(c);
		}
	}

	inline std::vector<FirmwareRecord> readFirmware(const Utils::Json::Value& root, const std::map<int, std::string>& mapping)
	{
		std::vector<FirmwareRecord> firmware;
		for (const Utils::Json::Value& item : root.children())
		{
			if (Json::boolean(item, "missing_from_fs", false))
				continue;

			FirmwareRecord f;
			f.id = Json::smallInteger(item, "id", 0);
			f.platformId = Json::smallInteger(item, "platform_id", 0);
			f.fileName = Utils::FileSystem::getFileName(Json::str(item, "file_name"));
			f.md5 = Utils::String::toLower(Json::str(item, "md5_hash"));
			f.size = Json::integer(item, "file_size_bytes", 0);

			auto sys = mapping.find(f.platformId);
			if (sys != mapping.cend())
				f.system = sys->second;

			if (f.id > 0 && !f.fileName.empty())
				firmware.push_back(f);
		}
		return firmware;
	}

	inline std::string collectionDisplayName(const RommCollection& collection)
	{
		if (collection.mine)
			return collection.name;

		return collection.name + " (" + (collection.owner.empty() ? std::string("shared") : collection.owner) + ")";
	}

	inline std::string sanitizeCollectionName(const std::string& name)
	{
		static const std::string forbidden = "/\\:*?\"<>|,";

		std::string ret;
		for (unsigned char c : name)
		{
			if (c < 0x20 || forbidden.find((char)c) != std::string::npos)
				ret += '-';
			else
				ret += (char)c;
		}

		ret = Utils::String::trim(ret);
		while (!ret.empty() && ret[0] == '.')
			ret = ret.substr(1);

		return ret;
	}

	inline std::string freeCollectionName(const RommCollection& c, const std::function<bool(const std::string& name)>& isTaken)
	{
		std::string base = OldRommLists::sanitizeCollectionName(OldRommLists::collectionDisplayName(c));
		if (base.empty())
			base = "RomM";

		std::string esName = base;
		for (int n = 1;; n++)
		{
			if (!isTaken(esName))
				break;

			esName = base + (n == 1 ? " (RomM)" : " (RomM " + std::to_string(n) + ")");
		}
		return esName;
	}
}   // namespace OldRommLists

#endif   // ES_REFERENCE_OLD_ROMM_LISTS_H
