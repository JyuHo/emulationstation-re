// Size of the media cache: the free space of the partition, and what the cache already uses. The limit and
// the ranking of the medias are in Rust (rust/es-utils/src/romm_media_cache.rs).
#include "romm/RommMediaCache.h"
#include "es_rust.h"
#include "romm/RommMediaCacheInternal.h"

#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <optional>
#include <string>

#ifdef WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/statvfs.h>
#endif

using Utils::RustText::view;

namespace Romm
{
	// ---------------------------------------------------------------------------------------------
	// Size
	// ---------------------------------------------------------------------------------------------

	bool diskSpace(const std::string& path, unsigned long long& total, unsigned long long& available)
	{
#ifdef WIN32
	ULARGE_INTEGER freeToCaller, totalBytes, freeBytes;
	if (!GetDiskFreeSpaceExA(path.c_str(), &freeToCaller, &totalBytes, &freeBytes))
		return false;

	total = totalBytes.QuadPart;
	available = freeToCaller.QuadPart;
	return true;
#else
	struct statvfs st;
	if (statvfs(path.c_str(), &st) != 0)
		return false;

	total = (unsigned long long)st.f_blocks * st.f_frsize;
	available = (unsigned long long)st.f_bavail * st.f_frsize;
	return true;
#endif
	}

unsigned long long mediaCacheUsage(const std::string& baseUrl)
{
	unsigned long long usage = 0;
	for (auto& m : allMedia())
	{
		std::string dir = getMediaCacheDir(baseUrl, m.type);
		if (Utils::FileSystem::isDirectory(dir))
			for (const auto& file : Utils::FileSystem::getDirContent(dir, false, false))
				usage += Utils::FileSystem::getFileSize(file);
	}

	return usage;
}

// The disk that holds the cache, or nothing if it is not known
std::optional<EsRommDisk> cacheDisk()
{
	unsigned long long total = 0, available = 0;
	std::string where = getCacheRoot();
	Utils::FileSystem::createDirectory(where);
	if (!diskSpace(where, total, available))
		return std::nullopt;

	return EsRommDisk{ total, available };
}

unsigned long long mediaCacheLimit(const RommConfig& config, unsigned long long usageNow)
{
	const std::optional<EsRommDisk> disk = cacheDisk();
	return es_romm_media_limit(view(config.cacheSize), disk ? &*disk : nullptr, usageNow);
}

int shownImage(const RommConfig& config)
{
	Media image;
	return config.imageMedia(image) ? (int)mediaIndex(image) : -1;
}

int mediaTier(Media type, const RommConfig& config)
{
	return es_romm_media_tier((int)type, shownImage(config));
}
}   // namespace Romm
