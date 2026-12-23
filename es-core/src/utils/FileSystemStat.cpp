#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "Settings.h"

#include <string>
#include <sys/stat.h>
#include <unistd.h>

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

			FileSystemCache::reset(path);
			return (rmdir(path.c_str()) == 0);
		}

		bool removeFile(const std::string& _path)
		{
			std::string path = getGenericPath(_path);

			// don't remove if it doesn't exists
			if (!exists(path, false))
				return true;

			FileSystemCache::reset(path);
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

			FileSystemCache::reset(path);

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

		static EsDiskState getState(const std::string& _path, bool refresh = false)
		{
			return es_disk_state(RustText::view(_path), Settings::UseFileCache(), refresh);
		}

		bool exists(const std::string& _path, bool enableCache)
		{
			return getState(_path, !enableCache).exists;
		}

		bool isRegularFile(const std::string& _path)
		{
			return getState(_path).isFile;
		}

		bool isDirectory(const std::string& _path)
		{
			return getState(_path).isFolder;
		}

		bool isSymlink(const std::string& _path)
		{
			return getState(_path).isLink;
		}

		bool isHidden(const std::string& _path)
		{
			return es_disk_is_hidden(RustText::view(_path)) && (!Settings::UseFileCache() || exists(_path));
		}

	}   // namespace FileSystem
}   // namespace Utils
