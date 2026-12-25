#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "Settings.h"

#include <string>

namespace Utils
{
	namespace FileSystem
	{

		// Nothing to remove, or a folder that exists already, is a success
		bool removeDirectory(const std::string& _path)
		{
			return es_disk_remove_folder(RustText::view(_path), Settings::UseFileCache());
		}

		// A link is removed, never what it leads to
		bool removeFile(const std::string& _path)
		{
			return es_disk_remove(RustText::view(_path), Settings::UseFileCache());
		}

		bool createDirectory(const std::string& _path)
		{
			return es_disk_create_folder(RustText::view(_path), Settings::UseFileCache());
		}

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
