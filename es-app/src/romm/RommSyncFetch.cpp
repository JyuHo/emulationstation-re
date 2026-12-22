#include "romm/RommSyncInternal.h"
#include "romm/RommSyncStoredMedia.h"

#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommPlatforms.h"
#include "romm/RommSync.h"
#include "romm/RommWork.h"

#include "LocaleES.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <rapidjson/document.h>

#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace Romm
{
	// ---------------------------------------------------------------------------------------------
	// Reading the server side of a synchronization
	//
	// These stages run on the synchronization thread, in order: platforms give the mapping, the
	// previous snapshot gives the change notification its reference point, and the library is then
	// fetched page by page. Only fetchLibrary spreads over several workers; the others keep the
	// requests sequential so that a slow server does not multiply its load.
	// ---------------------------------------------------------------------------------------------

	static const int PAGE_SIZE = 500;

	// Platforms, their ES systems, and which ones have games. A server with no matching system is
	// an error only when it has platforms at all: an empty library is synchronized as such.
	bool RommSync::syncPlatforms(SyncContext& ctx)
	{
		RommClient& client = ctx.client;
		std::map<int, std::string>& mapping = ctx.mapping;
		std::vector<int>& platformsToFetch = ctx.platformsToFetch;

		// 1. Platforms. At startup the network may not be up yet: retry for a few seconds.
		// The loop stops early on an authorization error or a cancellation: retrying cannot help.
		HttpResult res;
		for (int attempt = 0; attempt < 6 && !sCancel; attempt++)
		{
			res = client.get("/api/platforms", &sCancel);
			if (res.ok() || res.unauthorized() || res.cancelled)
				break;

			for (int w = 0; w < 10 && !sCancel; w++)
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}

		if (sCancel)
		{
			setStatus(_("SYNCHRONIZATION CANCELLED"));
			return false;
		}

		if (!res.ok())
		{
			setStatus(res.unauthorized() ? _("AUTHORIZATION REJECTED, PAIR THIS DEVICE AGAIN")
			                             : std::string(_("SERVER UNREACHABLE")) + " (" + errorDetail(res) + ")");
			return false;
		}

		rapidjson::Document platforms;
		platforms.Parse(res.body.c_str());
		if (platforms.HasParseError() || !platforms.IsArray())
		{
			setStatus(_("INVALID SERVER RESPONSE"));
			return false;
		}

		// 2. Server-side platform bindings (optional). A binding maps a RomM platform folder to an
		// ES system and wins over the slug tables; an old server without /api/config still works.
		std::map<std::string, std::string> bindings;
		HttpResult cfg = client.get("/api/config", &sCancel);
		if (cfg.ok())
		{
			rapidjson::Document doc;
			doc.Parse(cfg.body.c_str());
			if (!doc.HasParseError() && doc.IsObject())
			{
				auto it = doc.FindMember("PLATFORMS_BINDING");
				if (it != doc.MemberEnd() && it->value.IsObject())
				{
					for (auto m = it->value.MemberBegin(); m != it->value.MemberEnd(); ++m)
						if (m->value.IsString())
							bindings[m->name.GetString()] = m->value.GetString();
				}
			}
		}

		// 3. Map RomM platforms to ES systems. A platform that maps to no system is skipped, but
		// counted in the error above when no platform maps at all: the user then has nothing to see.
		std::set<std::string> esSystems = RommCatalog::getDefinedSystems();
		if (esSystems.empty())
		{
			setStatus(_("NO EMULATIONSTATION SYSTEM CONFIGURED"));
			return false;
		}

		for (auto& p : platforms.GetArray())
		{
			int id = (int)Json::integer(p, "id", 0);
			std::string system = mapPlatformToSystem(Json::str(p, "slug"), Json::str(p, "fs_slug"), bindings, esSystems);

			if (id <= 0 || system.empty())
			{
				if (id > 0 && Json::integer(p, "rom_count", 0) > 0)
					LOG(LogInfo) << "RomM: platform " << Json::str(p, "slug") << " has no matching system, skipped";

				continue;
			}

			mapping[id] = system;

			if (Json::integer(p, "rom_count", 0) > 0)
				platformsToFetch.push_back(id);
		}

		if (!platforms.Empty() && mapping.empty())
		{
			setStatus(_("NO MATCHING EMULATIONSTATION SYSTEM"));
			return false;
		}

		return true;
	}

	// The snapshot from the previous run, used only to tell the user what changed. The files are
	// read back through the same reader as the game lists, so an unreadable file simply contributes
	// nothing: the next full synchronization replaces it.
	void RommSync::loadSnapshot(SyncContext& ctx)
	{
		// 4. Previous snapshot, for the change notification
		ctx.cacheDir = getServerCacheDir(ctx.baseUrl);
		ctx.libraryDir = getLibraryDir(ctx.baseUrl);
		ctx.statePath = ctx.cacheDir + "/state.json";

		std::unordered_map<int, CatalogRecord>& previous = ctx.previous;

		if (Utils::FileSystem::isDirectory(ctx.libraryDir))
		{
			for (const auto& file : Utils::FileSystem::getDirContent(ctx.libraryDir, false, false))
			{
				if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) != ".xml")
					continue;

				std::vector<CatalogRecord> records;
				readSnapshotFile(file, records);
				for (auto& r : records)
					previous[r.romId] = r;
			}
		}
	}

	// Fetches every game of the platforms that have some, one page at a time. A worker per platform
	// keeps the large libraries from being read platform after platform; the records map and the
	// error are protected because several workers can finish at once. Any failure stops the other
	// workers at their next page, and the run keeps the previous snapshots.
	bool RommSync::fetchLibrary(SyncContext& ctx)
	{
		RommClient& client = ctx.client;
		const std::map<int, std::string>& mapping = ctx.mapping;
		std::unordered_map<int, CatalogRecord>& records = ctx.records;
		const std::vector<int>& platformsToFetch = ctx.platformsToFetch;
		long long& maxUpdated = ctx.maxUpdated;

		std::mutex recordsMutex;
		std::atomic<int> received(0);
		std::atomic<bool> failed(false);
		std::atomic<bool> stopFetch(false);
		std::mutex errorMutex;
		std::string lastError;
		StoredMediaFetcher storedMedia(client);

		auto fetchPlatform = [&](int platformId)
		{
			int offset = 0;
			int pageSize = PAGE_SIZE;

			while (!sCancel && !stopFetch)
			{
				waitWhileGameRunning(sCancel);
				if (sCancel || stopFetch)
					return;

				std::string query = "/api/roms?platform_ids=" + std::to_string(platformId) +
				    "&order_by=id&order_dir=asc&limit=" + std::to_string(pageSize) + "&offset=" + std::to_string(offset) +
				    "&with_files=true&with_char_index=false&with_filter_values=false&with_rom_id_index=false";

				// A page that fails transiently is retried a few times before the whole sync fails.
				HttpResult page;
				for (int attempt = 0; attempt < 3 && !sCancel; attempt++)
				{
					page = client.get(query, &sCancel);
					if (page.ok() || page.cancelled || page.unauthorized())
						break;

					for (int w = 0; w < 10 && !sCancel; w++)
						std::this_thread::sleep_for(std::chrono::milliseconds(100));
				}

				if (sCancel)
					return;

				if (!page.ok())
				{
					std::unique_lock<std::mutex> lock(errorMutex);
					lastError = errorDetail(page);
					failed = true;
					stopFetch = true;
					return;
				}

				rapidjson::Document doc;
				doc.Parse(page.body.c_str());
				if (doc.HasParseError() || !doc.IsObject() || !doc.HasMember("items") || !doc["items"].IsArray())
				{
					std::unique_lock<std::mutex> lock(errorMutex);
					lastError = "invalid server response";
					failed = true;
					stopFetch = true;
					return;
				}

				const rapidjson::Value& items = doc["items"];
				int count = (int)items.Size();

				// What the server stores for these games, asked before taking the lock (requests)
				std::unordered_map<int, StoredMedia> stored;
				bool knownMedia = storedMedia.fetch(items, stored, sCancel);
				static const StoredMedia NO_MEDIA;

				{
					// Convert the page while holding the lock: toRecord reads the mapping, and the
					// records map is what the media stage reads once every worker has finished.
					std::unique_lock<std::mutex> lock(recordsMutex);

					for (auto& rom : items.GetArray())
					{
						CatalogRecord r;
						long long updated = -1;
						const StoredMedia* media = nullptr;
						if (knownMedia)
						{
							// a game the answer leaves out has nothing stored that the caller can see
							auto game = stored.find((int)Json::integer(rom, "id", 0));
							media = game != stored.cend() ? &game->second : &NO_MEDIA;
						}

						if (toRecord(rom, mapping, r, updated, media))
							records[r.romId] = r;

						if (updated > maxUpdated)
							maxUpdated = updated;
					}

					received += count;
				}

				setStatus(std::string(_("SYNCHRONIZING...")) + " " + std::to_string(received.load()));

				// Without a total (older server), a short page is the last one.
				long long total = Json::integer(doc, "total", -1);
				offset += count;

				if (count == 0 || (total >= 0 ? offset >= total : count < pageSize))
					return;
			}
		};

		if (!platformsToFetch.empty())
		{
			runInBackground(platformsToFetch.size(), backgroundWorkers(), [&](size_t i)
			    { fetchPlatform(platformsToFetch[i]); }, stopFetch);
		}

		if (sCancel)
		{
			setStatus(_("SYNCHRONIZATION CANCELLED"));
			return false;
		}

		if (failed)
		{
			std::string error;
			{
				std::unique_lock<std::mutex> lock(errorMutex);
				error = lastError;
			}

			setStatus(std::string(_("SYNC FAILED")) + " (" + error + ")");
			return false;
		}

		return true;
	}
}   // namespace Romm
