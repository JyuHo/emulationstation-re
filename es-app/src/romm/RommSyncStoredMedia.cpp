// The media RomM stores for a page of games (GET /api/roms/media, RomM after 5.5.2).
//
// RomM records media paths that may be missing from its disk (a provider that failed, a file deleted
// by hand): ES would then ask for each of them and get a 404. The endpoint lists the files that are
// really there, with their size, so the sync skips the missing ones and the media cache plans its
// space with the real sizes instead of estimates. include_shadowed asks for every copy, not only the
// one RomM shows: ES picks its own candidate for each media slot.
#include "romm/RommSyncStoredMedia.h"

#include "romm/RommClient.h"

#include "Log.h"

#include <rapidjson/document.h>

#include <algorithm>
#include <string>
#include <vector>

namespace Romm
{
	std::string resourceKey(const std::string& url)
	{
		static const std::string prefix = "/assets/romm/resources/";

		std::string path = url.substr(0, url.find('?'));
		size_t at = path.find(prefix);
		if (at != std::string::npos)
			path = path.substr(at + prefix.size());

		size_t start = path.find_first_not_of('/');
		return start == std::string::npos ? std::string() : path.substr(start);
	}

	static void readStoredMedia(const rapidjson::Value& games, std::unordered_map<int, StoredMedia>& stored)
	{
		for (auto& game : games.GetArray())
		{
			StoredMedia& files = stored[(int)Json::integer(game, "rom_id", 0)];
			auto media = game.FindMember("media");
			if (media == game.MemberEnd() || !media->value.IsArray())
				continue;

			for (auto& file : media->value.GetArray())
				files[resourceKey(Json::str(file, "path"))] = Json::integer(file, "size_bytes", 0);
		}
	}

	bool StoredMediaFetcher::fetch(const rapidjson::Value& items, std::unordered_map<int, StoredMedia>& stored, const std::atomic<bool>& cancel)
	{
		if (!mEndpoint || items.Size() == 0)
			return false;

		std::vector<int> ids;
		for (auto& rom : items.GetArray())
		{
			int id = (int)Json::integer(rom, "id", 0);
			if (id > 0)
				ids.push_back(id);
		}

		const size_t BATCH = 100;   // ids in one query string
		for (size_t start = 0; start < ids.size() && !cancel; start += BATCH)
		{
			size_t end = std::min(ids.size(), start + BATCH);
			std::string query = "/api/roms/media?include_shadowed=true&limit=" + std::to_string(end - start);
			for (size_t k = start; k < end; k++)
				query += "&rom_ids=" + std::to_string(ids[k]);

			HttpResult res = mClient.get(query, &cancel, 0, true);
			if (!res.ok())
			{
				// An older RomM has no such route: /api/roms/{id} rejects "media" (422), or 404/405
				if (res.status == 404 || res.status == 405 || res.status == 422)
				{
					if (mEndpoint.exchange(false))
						LOG(LogInfo) << "RomM: server without /api/roms/media, media taken as recorded";
				}
				else if (!res.cancelled && ++mFailures >= 3 && mEndpoint.exchange(false))
					LOG(LogWarning) << "RomM: /api/roms/media failing (" << errorDetail(res) << "), media taken as recorded for this sync";

				return false;
			}

			rapidjson::Document doc;
			doc.Parse(res.body.c_str());
			if (doc.HasParseError() || !doc.IsObject() || !doc.HasMember("items") || !doc["items"].IsArray())
				return false;

			readStoredMedia(doc["items"], stored);
		}

		return !cancel;
	}
}   // namespace Romm
