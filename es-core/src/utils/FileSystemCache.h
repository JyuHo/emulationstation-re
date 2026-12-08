#pragma once
#ifndef ES_CORE_UTILS_FILE_SYSTEM_CACHE_H
#define ES_CORE_UTILS_FILE_SYSTEM_CACHE_H

#include "utils/FileSystemUtil.h"
#include "Settings.h"

#include <algorithm>
#include <functional>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <sys/stat.h>
#include <unordered_map>

namespace Utils
{
	namespace FileSystem
	{
#include "utils/FileSystemCache.inl"

	}
}   // namespace Utils

#endif   // ES_CORE_UTILS_FILE_SYSTEM_CACHE_H
