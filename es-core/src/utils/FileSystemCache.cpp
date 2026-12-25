#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "Settings.h"

namespace Utils
{
	namespace FileSystem
	{
		void FileSystemCache::reset()
		{
			es_disk_forget_all();
		}

		void FileSystemCache::reset(const std::string& file)
		{
			if (Settings::UseFileCache())
				es_disk_forget(RustText::view(file));
		}
	}   // namespace FileSystem
}   // namespace Utils
