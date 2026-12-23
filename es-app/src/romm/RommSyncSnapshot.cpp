#include "romm/RommSyncInternal.h"

#include "romm/RommBios.h"
#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommCollections.h"
#include "romm/RommConfig.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSync.h"

#include "LocaleES.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Romm
{
	// Increment when the snapshot gains or changes a field, or when the rules deciding which games are
	// kept change: a different format makes the next synchronization a full one.
	static const int SNAPSHOT_FORMAT = 18;

	bool RommSync::writeSnapshots(SyncContext& ctx)
	{
		const std::string& libraryDir = ctx.libraryDir;
		const std::unordered_map<int, CatalogRecord>& records = ctx.records;

		// 6. Write one snapshot per system, and remove systems that no longer have games
		std::map<std::string, std::vector<CatalogRecord>> bySystem;
		for (auto& item : records)
			if (!item.second.system.empty())
				bySystem[item.second.system].push_back(item.second);

		Utils::FileSystem::createDirectory(libraryDir);

		bool writeOk = true;
		std::set<std::string> written;
		for (auto& system : bySystem)
		{
			if (!writeSnapshotFile(libraryDir + "/" + system.first + ".xml", system.first, system.second))
			{
				writeOk = false;
				break;
			}

			written.insert(system.first);
		}

		if (!writeOk)
		{
			setStatus(_("UNABLE TO WRITE THE LIBRARY SNAPSHOT"));
			return false;
		}

		for (const auto& file : Utils::FileSystem::getDirContent(libraryDir, false, false))
		{
			if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) != ".xml")
				continue;

			if (written.find(Utils::FileSystem::getStem(file)) == written.cend())
				Utils::FileSystem::removeFile(file);
		}

		return true;
	}

	void RommSync::syncCollections(SyncContext& ctx)
	{
		RommClient& client = ctx.client;
		const std::string& baseUrl = ctx.baseUrl;
		const std::string& cacheDir = ctx.cacheDir;
		const std::unordered_map<int, CatalogRecord>& records = ctx.records;
		bool& collectionsChanged = ctx.collectionsChanged;

		// 7. Collections (regular and smart), resolved to ES system + file name
		{
			std::unordered_map<int, std::pair<std::string, std::string>> romFiles;
			for (auto& r : records)
				romFiles[r.first] = std::make_pair(r.second.system, r.second.fileName);

			std::vector<RommCollection> collections;
			bool collectionsOk = true;

			// Our user id, to recognize our own favorites collection (others may be public)
			long long myUserId = -1;
			{
				HttpResult me = client.get("/api/users/me", &sCancel);
				if (me.ok())
				{
					Utils::Json::Document doc;
					doc.parse(me.body);
					myUserId = Json::integer(doc.root(), "id", -1);
				}
			}

			const char* const endpoints[] = { "/api/collections", "/api/collections/smart" };
			for (int kind = 0; kind < 2 && collectionsOk && !sCancel; kind++)
			{
				bool smart = (kind == 1);

				HttpResult res = client.get(endpoints[kind], &sCancel);
				if (!res.ok())
				{
					if (smart && res.status == 404)
						continue;   // server without smart collections

					collectionsOk = false;
					break;
				}

				Utils::Json::Document doc;
				if (!doc.parse(res.body) || !doc.root().isArray())
				{
					collectionsOk = false;
					break;
				}

				for (const Utils::Json::Value& item : doc.root().children())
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
					// Unknown user id (/api/users/me failed): label nothing rather than everything
					c.mine = myUserId < 0 || Json::integer(item, "user_id", myUserId) == myUserId;

					const Utils::Json::Value ids = item["rom_ids"];
					if (ids.isArray())
					{
						for (const Utils::Json::Value& v : ids.children())
						{
							if (!v.isInteger() || !std::in_range<int>(v.integer()))
								continue;

							auto game = romFiles.find(static_cast<int>(v.integer()));
							if (game != romFiles.cend())   // only games ES can show
								c.games.push_back(game->second);
						}
					}

					std::sort(c.games.begin(), c.games.end());
					collections.push_back(c);
				}
			}

			if (collectionsOk && !sCancel)
			{
				Utils::FileSystem::createDirectory(cacheDir);

				std::string path = getCollectionsSnapshotPath(baseUrl);
				std::string before = Utils::FileSystem::exists(path, false) ? Utils::FileSystem::readAllText(path) : "";

				writeCollectionsSnapshot(path, collections);
				collectionsChanged = Utils::FileSystem::readAllText(path) != before;

				LOG(LogInfo) << "RomM: " << collections.size() << " collections on the server";
			}
			else if (!sCancel)
			{
				LOG(LogWarning) << "RomM: unable to read collections, keeping the previous ones";
			}
		}
	}

	void RommSync::syncFirmware(SyncContext& ctx)
	{
		RommClient& client = ctx.client;
		const std::string& baseUrl = ctx.baseUrl;
		const std::map<int, std::string>& mapping = ctx.mapping;

		// 7b. Firmware (BIOS files offered at launch). One request for every platform.
		if (!sCancel)
		{
			HttpResult fw = client.get("/api/firmware", &sCancel);
			if (fw.ok())
			{
				Utils::Json::Document doc;
				if (doc.parse(fw.body) && doc.root().isArray())
				{
					std::vector<FirmwareRecord> firmware;
					for (const Utils::Json::Value& item : doc.root().children())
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

					writeFirmwareSnapshot(getFirmwareSnapshotPath(baseUrl), firmware);
					LOG(LogInfo) << "RomM: " << firmware.size() << " firmware files on the server";
				}
			}
			else if (!fw.cancelled)
			{
				LOG(LogWarning) << "RomM: unable to read firmware, keeping the previous list (" << errorDetail(fw) << ")";
			}
		}
	}

	void RommSync::writeStateAndNotify(SyncContext& ctx)
	{
		const std::string& baseUrl = ctx.baseUrl;
		const std::string& statePath = ctx.statePath;
		const std::unordered_map<int, CatalogRecord>& previous = ctx.previous;
		const std::unordered_map<int, CatalogRecord>& records = ctx.records;
		long long maxUpdated = ctx.maxUpdated;
		bool collectionsChanged = ctx.collectionsChanged;

		// 8. State and change notification
		SyncState state;
		state.server = baseUrl;
		state.watermark = maxUpdated;
		state.games = (int)records.size();
		state.format = SNAPSHOT_FORMAT;
		state.lastSync = localTimeString();
		writeState(statePath, state);

		int added = 0;
		int removed = 0;
		bool mediaChangedFlag = false;

		for (auto& r : records)
		{
			auto old = previous.find(r.first);
			if (old == previous.cend())
				added++;
			else if (mediaChanged(old->second, r.second))
				mediaChangedFlag = true;
		}

		for (auto& old : previous)
			if (records.find(old.first) == records.cend())
				removed++;

		bool changed = added > 0 || removed > 0 || mediaChangedFlag || collectionsChanged;
		if (changed)
			sPendingChanges = true;

		if (changed && added + removed > 0)
		{
			notify(std::string(_("ROMM LIBRARY UPDATED")) + " (+" + std::to_string(added) + " / -" + std::to_string(removed) + ")");
		}
		else if (collectionsChanged)
		{
			notify(_("ROMM COLLECTIONS UPDATED"));
		}

		// Play sessions queued while the server could not be reached
		if (!sCancel)
			RommPlaySessions::flush();

		ctx.added = added;
		ctx.removed = removed;
	}
}   // namespace Romm
