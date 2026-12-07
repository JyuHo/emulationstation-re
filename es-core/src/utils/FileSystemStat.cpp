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

		bool removeDirectory(const std::string& _path)
		{
			std::string path = getGenericPath(_path);

			// don't remove if it doesn't exists
			if (!exists(path, false))
				return true;

			FileCache::remove(path);
			return (rmdir(path.c_str()) == 0);
		}

		bool removeFile(const std::string& _path)
		{
			std::string path = getGenericPath(_path);

			// don't remove if it doesn't exists
			if (!exists(path, false))
				return true;

			FileCache::remove(path);
			if (isDirectory(_path))
				return (rmdir(path.c_str()) == 0);

			// try to remove file
			return (unlink(path.c_str()) == 0);

		}   // removeFile

		bool createDirectory(const std::string& _path)
		{
			std::string path = getGenericPath(_path);

			// don't create if it already exists
			if (exists(path, false))
				return true;

			FileCache::remove(path);

			// try to create directory
			if (mkdir(path.c_str(), 0755) == 0)
				return true;

			// failed to create directory, try to create the parent
			std::string parent = getParent(path);

			// only try to create parent if it's not identical to path
			if (parent != path)
				createDirectory(parent);

			// try to create directory again now that the parent should exist
			if (mkdir(path.c_str(), 0755) == 0)
				return true;

			return false;
		}   // createDirectory

		bool exists(const std::string& _path, bool enableCache)
		{
			if (_path.empty())
				return false;

			if (enableCache)
			{
				auto val = FileCache::exists(_path);
				if (val)
					return *val;
			}

			std::string path = getGenericPath(_path);
			struct stat64 info;

			return FileCache::fromStat64(path, &info) == 0;
		}   // exists

		bool isAbsolute(const std::string& _path)
		{
			if (_path.size() >= 2 && _path[0] == ':' && _path[1] == '/')
				return true;

			std::string path = getGenericPath(_path);

			return ((path.size() > 0) && (path[0] == '/'));

		}   // isAbsolute

		bool isRegularFile(const std::string& _path)
		{
			auto it = FileCache::isRegularFile(_path);
			if (it)
				return *it;

			std::string path = getGenericPath(_path);
			struct stat64 info;

			// check if stat64 succeeded
			if (FileCache::fromStat64(path, &info) != 0)   // if(stat64(path.c_str(), &info) != 0)
				return false;

			// check for S_IFREG attribute
			return (S_ISREG(info.st_mode));

		}   // isRegularFile

		bool isDirectory(const std::string& _path)
		{
			auto it = FileCache::isDirectory(_path);
			if (it)
				return *it;

			std::string path = getGenericPath(_path);
			struct stat64 info;

			// check if stat succeeded
			if (FileCache::fromStat64(path, &info) != 0)   // if(stat64(path.c_str(), &info) != 0)
				return false;

			if (S_ISLNK(info.st_mode))
			{
				if (FileCache::fromStat64(resolveSymlink(path), &info) != 0)   // if(stat64(path.c_str(), &info) != 0)
					return false;
			}

			// check for S_IFDIR attribute
			return (S_ISDIR(info.st_mode));
		}   // isDirectory

		bool isSymlink(const std::string& _path)
		{
			auto it = FileCache::isSymlink(_path);
			if (it)
				return *it;

			std::string path = getGenericPath(_path);

			struct stat64 info;

			// check if lstat succeeded
			if (FileCache::fromStat64(path, &info) != 0)   // if(stat64(path.c_str(), &info) != 0)
				return false;

			// check for S_IFLNK attribute
			return (S_ISLNK(info.st_mode));

		}   // isSymlink

		bool isHidden(const std::string& _path)
		{
			auto it = FileCache::isHidden(_path);
			if (it)
				return *it;

			std::string path = getGenericPath(_path);

			// Filenames starting with . are hidden in linux, we do this check for windows as well
			if (getFileName(path)[0] == '.')
				return true;

			return false;
		}

	}   // namespace FileSystem
}   // namespace Utils
