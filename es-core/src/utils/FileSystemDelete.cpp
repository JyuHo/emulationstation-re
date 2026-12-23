// Deletion of the content of a folder: temporary files, downloads, old themes. A link in the folder can lead
// to the ROMs of the user, so the links are never followed.
#include "utils/FileSystemCache.h"
#include "utils/FileSystemUtil.h"

#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace Utils
{
	namespace FileSystem
	{
		// Removes what a folder contains. Its links are removed, never what they lead to
		static void removeContent(const std::filesystem::path& folder)
		{
			// the whole list first: some disks forget entries while others are removed
			std::vector<std::filesystem::path> entries;
			std::error_code error;
			for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
				entries.push_back(it->path());

			for (const auto& entry : entries)
			{
				if (std::filesystem::is_directory(std::filesystem::symlink_status(entry, error)))
					removeContent(entry);

				std::filesystem::remove(entry, error);
				FileCache::remove(entry.string());
			}
		}

		void deleteDirectoryFiles(const std::string& path, bool deleteDirectory)
		{
			const std::string folder = getGenericPath(path);
			std::error_code error;
			const auto status = std::filesystem::symlink_status(folder, error);
			const bool isLink = std::filesystem::is_symlink(status);

			// a link that must be removed is removed alone
			if (!isLink || !deleteDirectory)
				removeContent(folder);

			if (deleteDirectory && (isLink || std::filesystem::is_directory(status)))
				std::filesystem::remove(folder, error);

			FileCache::remove(folder);
		}
	}   // namespace FileSystem
}   // namespace Utils
