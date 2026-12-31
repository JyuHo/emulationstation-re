#include "es_rust.h"
#include "romm/RommSyncInternal.h"

#include "romm/RommCatalog.h"
#include "romm/RommSync.h"

#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <ctime>

namespace Romm
{
	using Utils::RustText::append;
	using Utils::RustText::view;

	// The rules for dates and addresses are in Rust: rust/es-utils/src/romm.rs.

	long long parseIsoUtc(const std::string& iso)
	{
		return es_romm_seconds(view(iso));
	}

	std::string localTimeString()
	{
		time_t now = time(nullptr);
		struct tm tmv;
		localtime_r(&now, &tmv);
		char buf[32];
		strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmv);
		return buf;
	}

	std::string coverPath(const std::string& coverUrl)
	{
		std::string path;
		es_romm_media_path(view(coverUrl), &path, append);
		return path;
	}

	std::string resourceKey(const std::string& url)
	{
		return Utils::RustText::text(es_romm_resource_key(view(url)));
	}

	// True when the media of two runs differ: a new URL means the server file changed, so the cached
	// copy has to be dropped before it is downloaded again.
	bool mediaChanged(const CatalogRecord& a, const CatalogRecord& b)
	{
		std::vector<EsText> urlsA, filesA, urlsB, filesB;
		for (size_t i = 0; i < (size_t)Media::Count; i++)
		{
			urlsA.push_back(view(a.mediaUrl[i]));
			filesA.push_back(view(a.mediaFile[i]));
			urlsB.push_back(view(b.mediaUrl[i]));
			filesB.push_back(view(b.mediaFile[i]));
		}
		return es_romm_sync_media_changed({ urlsA.data(), urlsA.size() }, { filesA.data(), filesA.size() },
		    { urlsB.data(), urlsB.size() }, { filesB.data(), filesB.size() });
	}

	// state.json, read by the next run to decide whether an incremental synchronization can start
	// from the previous snapshots. Written through a temporary file, so a crash leaves the old one.
	bool writeState(const std::string& path, const SyncState& state)
	{
		std::string json;
		es_romm_sync_state_json(view(state.server), view(state.mapping), state.watermark, state.games, view(state.lastSync), state.format, &json, append);
		return writeFileAtomic(path, json);
	}

}   // namespace Romm
