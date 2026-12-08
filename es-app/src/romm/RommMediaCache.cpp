// Size policy of the media cache: the free space of the partition, what the cache already uses,
// and the limit the setting allows without eating into the room ROM downloads need.
#include "romm/RommMediaCache.h"
#include "romm/RommMediaCacheInternal.h"

#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "utils/FileSystemUtil.h"

#include <algorithm>
#include <string>

#ifdef WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/statvfs.h>
#endif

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

// "auto" keeps the cache at a tenth of the partition (10 GB at most), a number is megabytes, and
// "unlimited" leaves the limit open. Whatever the setting, the smaller of 5 GB and a tenth of the
// partition stays free for ROM downloads, so a full disk never blocks an install.
unsigned long long mediaCacheLimit(const RommConfig& config, unsigned long long usageNow)
{
	unsigned long long total = 0, available = 0;
	std::string where = getCacheRoot();
	Utils::FileSystem::createDirectory(where);
	bool known = diskSpace(where, total, available);

	unsigned long long limit;
	if (config.cacheSize == "unlimited")
		limit = ~0ULL;
	else if (config.cacheSize == "auto" || config.cacheSize.empty() || atoll(config.cacheSize.c_str()) <= 0)
		limit = known ? std::min(total / 10, 10 * GB) : 2 * GB;
	else
		limit = (unsigned long long)atoll(config.cacheSize.c_str()) * MB;

	if (!known)
		return limit;

	// Free space for ROM downloads comes first
	unsigned long long keepFree = std::min(5 * GB, total / 10);
	unsigned long long room = available > keepFree ? available - keepFree : 0;
	return std::min(limit, usageNow + room);
}
}   // namespace Romm
