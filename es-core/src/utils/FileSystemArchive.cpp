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
#include <cerrno>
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

		// renameFile and copyFile: thin wrappers over the POSIX calls with an
		// overwrite flag and cache invalidation.
		bool renameFile(const std::string& src, const std::string& dst, bool overWrite)
		{
			std::string path = getGenericPath(src);
			if (!exists(path, false))
				return true;

			// The new file takes the place of the old one at once: nothing is lost if this fails, on another
			// disk for example. Only a file and an empty folder cannot replace each other
			bool renamed = std::rename(src.c_str(), dst.c_str()) == 0;
			if (!renamed && overWrite && (errno == EISDIR || errno == ENOTDIR))
				renamed = removeFile(dst) && std::rename(src.c_str(), dst.c_str()) == 0;

			FileCache::remove(path);
			FileCache::remove(getGenericPath(dst));

			return renamed;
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

			bool copied = true;
			while (copied && (size = fread(buf, 1, 512, source)) > 0)
				copied = fwrite(buf, 1, size, dest) == size;

			copied = ferror(source) == 0 && copied;
			copied = fclose(dest) == 0 && copied;   // a full disk is often only noticed here
			fclose(source);

			FileCache::remove(path);
			FileCache::remove(pathD);

			return copied;
		}   // removeFile

	}   // namespace FileSystem
}   // namespace Utils
