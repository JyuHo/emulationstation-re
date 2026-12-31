#pragma once
#ifndef ES_APP_ROMM_ROMM_SYNC_RUN_INTERNAL_H
#define ES_APP_ROMM_ROMM_SYNC_RUN_INTERNAL_H

#include "es_rust.h"
#include "romm/RommSyncInternal.h"
#include "utils/RustText.h"

#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace Romm
{
	// Converts the snapshot records of C++ to the texts that Rust compares. The backing vectors keep
	// the texts alive for the time of the call.
	namespace SyncRun
	{
		struct RecordBacking
		{
			std::string system;
			std::string fileName;
			std::vector<EsText> mediaUrl;
			std::vector<EsText> mediaFiles;
			EsRommSyncSnapshotRecord native{};
		};

		inline void setRecord(const CatalogRecord& record, RecordBacking& backing)
		{
			backing.system = record.system;
			backing.fileName = record.fileName;
			backing.mediaUrl.clear();
			backing.mediaFiles.clear();
			backing.mediaUrl.reserve(static_cast<size_t>(Media::Count));
			backing.mediaFiles.reserve(static_cast<size_t>(Media::Count));
			for (size_t i = 0; i < static_cast<size_t>(Media::Count); i++)
			{
				backing.mediaUrl.push_back(Utils::RustText::view(record.mediaUrl[i]));
				backing.mediaFiles.push_back(Utils::RustText::view(record.mediaFile[i]));
			}
			backing.native.romId = record.romId;
			backing.native.system = Utils::RustText::view(backing.system);
			backing.native.fileName = Utils::RustText::view(backing.fileName);
			backing.native.inPlaylist = record.inPlaylist;
			backing.native.mediaUrl = { backing.mediaUrl.data(), backing.mediaUrl.size() };
			backing.native.mediaFiles = { backing.mediaFiles.data(), backing.mediaFiles.size() };
		}

		inline bool mediaChanged(const CatalogRecord& a, const CatalogRecord& b)
		{
			std::vector<EsText> urlsA, filesA, urlsB, filesB;
			for (size_t i = 0; i < static_cast<size_t>(Media::Count); i++)
			{
				urlsA.push_back(Utils::RustText::view(a.mediaUrl[i]));
				filesA.push_back(Utils::RustText::view(a.mediaFile[i]));
				urlsB.push_back(Utils::RustText::view(b.mediaUrl[i]));
				filesB.push_back(Utils::RustText::view(b.mediaFile[i]));
			}
			return es_romm_sync_media_changed({ urlsA.data(), urlsA.size() }, { filesA.data(), filesA.size() },
			    { urlsB.data(), urlsB.size() }, { filesB.data(), filesB.size() });
		}

		// Drops the cached medias whose URL changed and picks the games whose medias the cache may hold.
		void removeStaleMedia(const std::unordered_map<int, CatalogRecord>& previous,
		    const std::unordered_map<int, CatalogRecord>& records, const std::string& baseUrl);
		void selectMediaGames(const std::unordered_map<int, CatalogRecord>& records,
		    const std::set<std::string>& hiddenSystems, const std::set<std::string>& collections,
		    const std::string& snapshotPath, std::vector<const CatalogRecord*>& games, std::set<int>& pinned);

		inline std::vector<EsRommSyncSnapshotRecord> nativeRecords(const std::unordered_map<int, CatalogRecord>& records,
		    std::vector<RecordBacking>& backing)
		{
			backing.resize(records.size());
			std::vector<EsRommSyncSnapshotRecord> native;
			native.reserve(records.size());
			size_t index = 0;
			for (const auto& item : records)
			{
				setRecord(item.second, backing[index]);
				native.push_back(backing[index].native);
				index++;
			}
			return native;
		}
	}   // namespace SyncRun
}   // namespace Romm

#endif
