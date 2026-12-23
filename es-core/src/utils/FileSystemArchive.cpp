#include "utils/FileSystemUtil.h"
#include "utils/FileSystemCache.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"
#include "utils/md5.h"
#include "utils/Platform.h"
#include "Settings.h"
#include "Paths.h"

#include <sys/stat.h>
#include <string.h>
#include <algorithm>
#include <set>
#include <thread>
#include <dirent.h>
#include <unistd.h>
#include <mutex>
#include <fstream>
#include <sstream>
#include <optional>
#include <climits>

namespace Utils
{
	namespace FileSystem
	{

		// renameFile, copyFile and deleteDirectoryFiles: thin wrappers over the
		// POSIX calls with an overwrite flag and cache invalidation on success.
		bool renameFile(const std::string& src, const std::string& dst, bool overWrite)
		{
			std::string path = getGenericPath(src);
			if (!exists(path, false))
				return true;

			if (overWrite && exists(dst, false))
				removeFile(dst);

			FileCache::remove(path);
			FileCache::remove(dst);

			return std::rename(src.c_str(), dst.c_str()) == 0;
		}

		bool copyFile(const std::string& src, const std::string& dst)
		{
			std::string path = getGenericPath(src);
			std::string pathD = getGenericPath(dst);

			// don't remove if it doesn't exists
			if (!exists(path, false))
				return true;

			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(pathD));

			const bool copied = es_file_copy(RustText::view(path), RustText::view(pathD));

			FileCache::remove(path);
			FileCache::remove(pathD);

			return copied;
		}

		void deleteDirectoryFiles(const std::string& path, bool deleteDirectory)
		{
			std::vector<std::string> directories;

			auto files = Utils::FileSystem::getDirContent(path, true, true);
			std::reverse(std::begin(files), std::end(files));
			for (auto file : files)   // NOLINT
			{
				if (Utils::FileSystem::isDirectory(file))
					directories.push_back(file);
				else
					Utils::FileSystem::removeFile(file);
			}

			for (auto file : directories)   // NOLINT
				removeDirectory(file);

			if (deleteDirectory)
				removeDirectory(path);
		}

	}   // namespace FileSystem
}   // namespace Utils
