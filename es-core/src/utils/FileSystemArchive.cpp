#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "Settings.h"

#include <string>

namespace Utils
{
	namespace FileSystem
	{
		// The new file takes the place of the old one at once: nothing is lost if the renaming fails.
		// A source that does not exist is a success.
		bool renameFile(const std::string& src, const std::string& dst, bool overWrite)
		{
			return es_disk_rename(RustText::view(src), RustText::view(dst), overWrite, Settings::UseFileCache());
		}

		bool copyFile(const std::string& src, const std::string& dst)
		{
			return es_disk_copy(RustText::view(src), RustText::view(dst), Settings::UseFileCache());
		}

		// The links in the folder are removed, never what they lead to
		void deleteDirectoryFiles(const std::string& path, bool deleteDirectory)
		{
			if (deleteDirectory)
				es_disk_remove_all(RustText::view(path), Settings::UseFileCache());
			else
				es_disk_empty_folder(RustText::view(path), Settings::UseFileCache());
		}
	}   // namespace FileSystem
}   // namespace Utils
