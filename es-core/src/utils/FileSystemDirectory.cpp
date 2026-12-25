#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "Settings.h"

#include <string>

namespace Utils
{
	namespace FileSystem
	{
		// Directory enumeration. It feeds the cache, so a later exists() or isDirectory() on the same entries
		// does not hit the disk. Links to folders are followed.
		stringList getDirContent(const std::string& _path, const bool _recursive, const bool includeHidden)
		{
			stringList contentList;
			if (!isDirectory(_path))
				return contentList;

			auto add = [](void* out, EsText path, bool /*isFolder*/, bool /*isHidden*/)
			{ static_cast<stringList*>(out)->push_back(RustText::text(path)); };
			auto addVisible = [](void* out, EsText path, bool /*isFolder*/, bool isHidden)
			{
				if (!isHidden)
					static_cast<stringList*>(out)->push_back(RustText::text(path));
			};

			if (_recursive)
				es_disk_walk(RustText::view(_path), includeHidden, Settings::UseFileCache(), &contentList, add);
			else if (includeHidden)
				es_disk_list(RustText::view(_path), Settings::UseFileCache(), &contentList, add);
			else
				es_disk_list(RustText::view(_path), Settings::UseFileCache(), &contentList, addVisible);

			return contentList;
		}

		fileList getDirectoryFiles(const std::string& _path)
		{
			fileList contentList;
			es_disk_list(RustText::view(_path), Settings::UseFileCache(), &contentList, [](void* out, EsText path, bool isFolder, bool isHidden)
			    { static_cast<fileList*>(out)->push_back({ RustText::text(path), isHidden, isFolder }); });
			return contentList;
		}
	}   // namespace FileSystem
}   // namespace Utils
