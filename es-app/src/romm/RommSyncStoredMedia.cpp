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
#include "es_rust.h"
#include "utils/JsonDocument.h"
#include "utils/RustText.h"

#include <algorithm>
#include <string>
#include <vector>

namespace Romm
{
	static void addStoredMedia(void* out, int32_t rom, EsText path, int64_t size) noexcept
	{
		(*static_cast<std::unordered_map<int, StoredMedia>*>(out))[rom][Utils::RustText::text(path)] = size;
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
			std::string query;
			es_romm_stored_media_request(ids.data() + start, end - start, &query, Utils::RustText::append);

			HttpResult res = mClient.get(query, &cancel, 0, true);
			if (!res.ok())
			{
				const uint8_t failure = es_romm_stored_media_failure(res.status, res.cancelled);
				// An older RomM has no such route: /api/roms/{id} rejects "media" (422), or 404/405
				if (failure == 1)
				{
					if (mEndpoint.exchange(false))
						LOG(LogInfo) << "RomM: server without /api/roms/media, media taken as recorded";
				}
				else if (failure == 2 && ++mFailures >= 3 && mEndpoint.exchange(false))
					LOG(LogWarning) << "RomM: /api/roms/media failing (" << errorDetail(res) << "), media taken as recorded for this sync";

				return false;
			}

			Utils::Json::Document doc;
			if (!doc.parse(res.body) || !doc.root()["items"].isArray())
				return false;

			const Utils::Json::Value items = doc.root()["items"];
			es_romm_stored_media_read(items.document(), items.index(), &stored, addStoredMedia);
		}

		return !cancel;
	}
}   // namespace Romm
