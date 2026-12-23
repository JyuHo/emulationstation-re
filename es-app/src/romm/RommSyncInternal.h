#pragma once
#ifndef ES_APP_ROMM_ROMM_SYNC_INTERNAL_H
#define ES_APP_ROMM_ROMM_SYNC_INTERNAL_H

#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommJson.h"

#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace Romm
{
	// What the stages of one synchronization share: the server, the local snapshot being built, and
	// what an incremental run compares against. Each stage (RommSyncFetch.cpp, RommSyncSnapshot.cpp,
	// RommSyncMedia.cpp) reads and fills the fields it owns, in the order RommSync::run calls them.
	struct SyncContext
	{
		explicit SyncContext(const RommConfig& cfg)
		    : config(cfg), client(cfg), baseUrl(cfg.baseUrl()) {}

		RommConfig config;     // settings read at the start of the run
		RommClient client;     // requests of the sequential stages (workers create their own)
		std::string baseUrl;   // server URL, without a trailing slash

		// Paths under the server cache (filled by loadSnapshot)
		std::string cacheDir;
		std::string libraryDir;
		std::string statePath;

		std::map<int, std::string> mapping;   // RomM platform id -> ES system
		std::vector<int> platformsToFetch;    // platforms that have at least one game

		std::unordered_map<int, CatalogRecord> previous;   // snapshot written by the previous run
		std::unordered_map<int, CatalogRecord> records;    // games fetched and kept by this run

		long long maxUpdated = -1;   // newest RomM updated_at seen, the next run's watermark
		bool collectionsChanged = false;
		int added = 0;     // games gained since the previous snapshot
		int removed = 0;   // games lost since the previous snapshot
	};

	// ---------------------------------------------------------------------------------------------
	// Helpers shared by the stages (implemented in RommSyncData.cpp, RommSyncParts.cpp and
	// RommSyncRecord.cpp)
	// ---------------------------------------------------------------------------------------------

	// "2026-10-16T10:11:12[.ffffff][Z|+00:00]" -> seconds since epoch (UTC). -1 if not parsable.
	long long parseIsoUtc(const std::string& iso);

	// RomM first_release_date (milliseconds) -> ES date "YYYYMMDDTHHMMSS"
	std::string formatEsDate(long long milliseconds);

	// Local time as "YYYY-MM-DD HH:MM", stored in state.json
	std::string localTimeString();

	// Extension of a server path (before any query string), or defaultExt when it has none that
	// looks valid. Used to name a cached media file after the rom it belongs to.
	std::string mediaExtension(const std::string& url, const std::string& defaultExt);

	// True when the media of two versions of a record differ (URL or cached file name)
	bool mediaChanged(const CatalogRecord& a, const CatalogRecord& b);

	// Multi-file helpers, shared by the record parsing (RommSyncRecord.cpp)
	std::string lowerExtension(const std::string& name);
	bool safeRelativePath(const std::string& path);
	bool buildMultiFile(const Utils::Json::Value& rom, const Utils::Json::Value& files, CatalogRecord& r,
	    Utils::Json::Value& firstFile);
#ifdef BATOCERA
	bool buildPsn(const Utils::Json::Value& rom, const Utils::Json::Value& files, CatalogRecord& r,
	    Utils::Json::Value& baseFile);
	void addSwitchAddons(const Utils::Json::Value& files, CatalogRecord& r);
#endif

	// The media files RomM stores for a game (GET /api/roms/media): resource path -> size in bytes
	typedef std::unordered_map<std::string, long long> StoredMedia;

	// A resource path as /api/roms/media gives it: no /assets/romm/resources/ prefix, no query
	std::string resourceKey(const std::string& url);

	// One RomM rom as a snapshot record. False: not shown (unmapped platform, unsupported multi-file
	// game, missing file...). updatedEpoch receives its updated_at as seconds since epoch. stored: the
	// game's media on the server when known, nullptr to keep every path RomM records.
	bool toRecord(const Utils::Json::Value& rom, const std::map<int, std::string>& mapping, CatalogRecord& r,
	    long long& updatedEpoch, const StoredMedia* stored = nullptr);

	// RomM file categories that come with a game but are not a version of it (as in Grout)
	extern const std::set<std::string> NOT_PLAYABLE;

	// ---------------------------------------------------------------------------------------------
	// state.json: what the next synchronization starts from (format, watermark, game count)
	// ---------------------------------------------------------------------------------------------

	struct SyncState
	{
		std::string server;
		std::string mapping;
		long long watermark = -1;
		int games = 0;
		int format = 1;
		std::string lastSync;
	};

	bool writeState(const std::string& path, const SyncState& state);
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_SYNC_INTERNAL_H
