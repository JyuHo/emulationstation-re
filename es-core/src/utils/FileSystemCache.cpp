#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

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
			es_disk_forget(RustText::view(file));   // even if the cache is not used: it can be used again
		}
	}   // namespace FileSystem
}   // namespace Utils
