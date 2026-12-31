#pragma once
#ifndef ES_APP_ROMM_ROMM_SYNC_RUN_INTERNAL_H
#define ES_APP_ROMM_ROMM_SYNC_RUN_INTERNAL_H

#include "es_rust.h"
#include "romm/RommSyncInternal.h"
#include "utils/RustText.h"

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
