#include "utils/FileSystemUtil.h"
#include "utils/FileSystemCache.h"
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

			char buf[512];
			size_t size;

			FILE* source = fopen(path.c_str(), "rb");
			if (source == nullptr)
				return false;

			FILE* dest = fopen(pathD.c_str(), "wb");
			if (dest == nullptr)
			{
				fclose(source);
				return false;
			}

			while ((size = fread(buf, 1, 512, source)))   // NOLINT
				fwrite(buf, 1, size, dest);

			fclose(dest);
			fclose(source);

			FileCache::remove(path);
			FileCache::remove(pathD);

			return true;
		}   // removeFile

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
