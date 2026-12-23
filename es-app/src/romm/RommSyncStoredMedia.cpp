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
#include "utils/JsonDocument.h"

#include <algorithm>
#include <string>
#include <vector>

namespace Romm
{
	static void readStoredMedia(const Utils::Json::Value& games, std::unordered_map<int, StoredMedia>& stored)
	{
		for (const Utils::Json::Value& game : games.children())
		{
			StoredMedia& files = stored[Json::smallInteger(game, "rom_id", 0)];
			const Utils::Json::Value media = game["media"];
			if (!media.isArray())
				continue;

			for (const Utils::Json::Value& file : media.children())
				files[resourceKey(Json::str(file, "path"))] = Json::integer(file, "size_bytes", 0);
		}
	}

	bool StoredMediaFetcher::fetch(const Utils::Json::Value& items, std::unordered_map<int, StoredMedia>& stored, const std::atomic<bool>& cancel)
	{
		if (!mEndpoint || items.size() == 0)
			return false;

		std::vector<int> ids;
		for (const Utils::Json::Value& rom : items.children())
		{
			int id = Json::smallInteger(rom, "id", 0);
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

			Utils::Json::Document doc;
			if (!doc.parse(res.body) || !doc.root()["items"].isArray())
				return false;

			readStoredMedia(doc.root()["items"], stored);
		}

		return !cancel;
	}
}   // namespace Romm
