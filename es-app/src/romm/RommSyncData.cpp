#include "romm/RommSyncInternal.h"

#include "romm/RommCatalog.h"
#include "romm/RommSync.h"

#include "utils/JsonDocument.h"
#include "utils/RustText.h"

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

	std::string formatEsDate(long long milliseconds)
	{
		std::string date;
		es_romm_release_date(milliseconds, &date, append);
		return date;
	}

	std::string localTimeString()
	{
		time_t now = time(nullptr);
		struct tm tmv;
#ifdef WIN32
		localtime_s(&tmv, &now);
#else
		localtime_r(&now, &tmv);
#endif
		char buf[32];
		strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmv);
		return buf;
	}

	std::string coverPath(const std::string& coverUrl)
	{
		std::string path;
		es_romm_resource(view(coverUrl), &path, append);
		return path;
	}

	std::string resourceKey(const std::string& url)
	{
		return Utils::RustText::text(es_romm_resource_key(view(url)));
	}

	std::string mediaExtension(const std::string& url, const std::string& defaultExt)
	{
		std::string extension;
		es_romm_media_extension(view(url), &extension, append);
		return extension.empty() ? defaultExt : extension;
	}

	// True when the media of two runs differ: a new URL means the server file changed, so the cached
	// copy has to be dropped before it is downloaded again.
	bool mediaChanged(const CatalogRecord& a, const CatalogRecord& b)
	{
		for (size_t i = 0; i < (size_t)Media::Count; i++)
			if (a.mediaUrl[i] != b.mediaUrl[i] || a.mediaFile[i] != b.mediaFile[i])
				return true;

		return false;
	}

	// state.json, read by the next run to decide whether an incremental synchronization can start
	// from the previous snapshots. Written through a temporary file, so a crash leaves the old one.
	bool writeState(const std::string& path, const SyncState& state)
	{
		Utils::Json::Document doc;
		const Utils::Json::Value root = doc.root();
		root.getOrAdd("version").setInteger(1);
		root.getOrAdd("server").setText(state.server);
		root.getOrAdd("mapping").setText(state.mapping);
		root.getOrAdd("watermark").setInteger(state.watermark);
		root.getOrAdd("games").setInteger(state.games);
		root.getOrAdd("last_sync").setText(state.lastSync);
		root.getOrAdd("format").setInteger(state.format);

		return writeFileAtomic(path, doc.toString(4));
	}

}   // namespace Romm
