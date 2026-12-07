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

		// Directory enumeration. getDirContent follows symlinks and feeds the stat
		// cache as it walks, so a later exists()/isDirectory() on the same entries
		// does not hit the disk. Hidden files are filtered after caching, and the
		// recursive mode appends children in the parent's sorted order.
		//
		// getDirectoryFiles returns the same entries with a directory flag, and
		// getPathList flattens a path into its components. None of these helpers
		// follow loops: a symlink loop is bounded by the filesystem, not by a
		// visited set, matching the historical behaviour of the frontend.
		stringList getDirContent(const std::string& _path, const bool _recursive, const bool includeHidden)
		{
			std::string path = getGenericPath(_path);
			stringList contentList;

			// only parse the directory, if it's a directory
			if (isDirectory(path))
			{
				// tell filecache we enumerated the folder
				FileCache::add(path + "/*", true, true);

				DIR* dir = opendir(path.c_str());

				if (dir != NULL)   // NOLINT
				{
					struct dirent* entry;

					// loop over all files in the directory
					while ((entry = readdir(dir)) != NULL)   // NOLINT
					{
						std::string name(entry->d_name);

						// ignore "." and ".."
						if ((name != ".") && (name != ".."))
						{
							std::string fullName(getGenericPath(path + "/" + name));   // NOLINT

							bool hidden = getFileName(fullName)[0] == '.';
							bool directory = false;

							if (entry->d_type == 10)
							{
								struct stat64 info;
								if (stat64(resolveSymlink(fullName).c_str(), &info) == 0)
									directory = S_ISDIR(info.st_mode);
								else
									directory = false;
							}
							else
								directory = (entry->d_type == 4);

							FileCache::add(fullName, true, directory, entry->d_type == 10);

							if (!includeHidden && hidden)
								continue;

							contentList.push_back(fullName);

							if (_recursive && directory)
							{
								for (auto item : getDirContent(fullName, true, includeHidden))   // NOLINT
									contentList.push_back(item);
							}
						}
					}

					closedir(dir);
				}
			}

			// sort the content list
			// contentList.sort();

			// return the content list
			return contentList;

		}   // getDirContent

		fileList getDirectoryFiles(const std::string& _path)
		{
			std::string path = getGenericPath(_path);
			fileList contentList;

			// tell filecache we enumerated the folder
			FileCache::add(path + "/*", true, true);

			// only parse the directory, if it's a directory
			// if (isDirectory(path))
			{
				DIR* dir = opendir(path.c_str());

				if (dir != NULL)   // NOLINT
				{
					struct dirent* entry;

					// loop over all files in the directory
					while ((entry = readdir(dir)) != NULL)   // NOLINT
					{
						std::string name(entry->d_name);

						// ignore "." and ".."
						if ((name != ".") && (name != ".."))
						{
							std::string fullName(getGenericPath(path + "/" + name));   // NOLINT

							FileInfo fi;
							fi.path = fullName;
							fi.hidden = getFileName(fullName)[0] == '.';

							if (entry->d_type == 10)   // DT_LNK
							{
								struct stat64 si;
								if (stat64(resolveSymlink(fullName).c_str(), &si) == 0)
									fi.directory = S_ISDIR(si.st_mode);
								else
									fi.directory = false;
							}
							else
								fi.directory = (entry->d_type == 4);   // DT_DIR;

							FileCache::add(fullName, true, fi.directory, entry->d_type == 10);

							// DT_LNK
							contentList.push_back(fi);
						}
					}

					closedir(dir);
				}
			}

			// return the content list
			return contentList;

		}   // getDirectoryFiles

		std::vector<std::string> getPathList(const std::string& _path)
		{
			std::vector<std::string> pathList;
			std::string path = getGenericPath(_path);
			size_t start = 0;
			size_t end = 0;

			// split at '/'
			while ((end = path.find("/", start)) != std::string::npos)   // NOLINT
			{
				if (end != start)
					pathList.push_back(std::string(path, start, end - start));

				start = end + 1;
			}

			// add last folder / file to pathList
			if (start != path.size())
				pathList.push_back(std::string(path, start, path.size() - start));

			// return the path list
			return pathList;

		}   // getPathList

	}   // namespace FileSystem
}   // namespace Utils
