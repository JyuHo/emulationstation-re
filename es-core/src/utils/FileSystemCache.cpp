#include "utils/FileSystemCache.h"

namespace Utils
{
	namespace FileSystem
	{
		std::unordered_map<size_t, FileCache> FileCache::mFileCache;
		std::shared_mutex FileCache::mFileCacheMutex;

		void FileSystemCache::reset()
		{
			FileCache::resetCache();
		}

		void FileSystemCache::reset(const std::string& file)
		{
			FileCache::remove(file);
		}
	}   // namespace FileSystem
}   // namespace Utils
