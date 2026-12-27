// The C++ code of Utils::FileSystem that es-utils/src/disk.rs replaced.
#include "FileSystemDisk.h"
#include "Settings.h"

#include <dirent.h>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>

namespace Reference
{
	namespace FileSystem
	{
		using Utils::FileSystem::getAbsolutePath;
		using Utils::FileSystem::getFileName;
		using Utils::FileSystem::getGenericPath;
		using Utils::FileSystem::getParent;

		std::string resolveSymlink(const std::string& _path)
		{
			std::string path = getGenericPath(_path);
			std::string resolved;

			struct stat info;

			// check if lstat succeeded
			if (lstat(path.c_str(), &info) == 0)
			{
				resolved.resize(4096);

				int cnt = readlink(path.c_str(), (char*)resolved.data(), resolved.size());
				if (cnt > 0)
				{
					resolved.resize(cnt);

					if (resolved[0] == '/')
						resolved = getGenericPath(resolved);
					else
						resolved = getAbsolutePath(resolved, getParent(path));
				}
			}

			// return resolved path
			return resolved;

		}

// Stat cache shared by the directory and path helpers. Kept in an .inl so the
// public header only carries the include and the namespace.

// Stat cache shared by the directory/path helpers. Entries are keyed by a
// hash of the generic path, and negative results are cached too so probing
// an absent file does not hit the disk repeatedly. A parent wildcard entry
// records directories that have already been enumerated.
struct FileCache
{
	FileCache()
	{
		_directory = false;
		_exists = false;
		_hidden = false;
		_symlink = false;
	}

	FileCache(bool exists, bool dir, bool symLink = false)
	{
		_directory = dir;
		_exists = exists;
		_hidden = false;
		_symlink = symLink;
	}

	static int fromStat64(const std::string& key, struct stat64* info)
	{
		int ret = stat64(key.c_str(), info);

		FileCache cache(ret == 0, false);
		if (cache._exists)
		{
			cache._directory = S_ISDIR(info->st_mode);
			cache._symlink = S_ISLNK(info->st_mode);
			if (cache._symlink)
			{
				struct stat64 si;
				if (stat64(resolveSymlink(key).c_str(), &si) == 0)
					cache._directory = S_ISDIR(si.st_mode);
			}
		}

		std::unique_lock<std::shared_mutex> guard(mFileCacheMutex);
		mFileCache[hashPath(key)] = cache;

		return ret;
	}

	static void add(const std::string& key, bool exists, bool dir, bool symlink = false)
	{
		if (!Settings::UseFileCache())
			return;

		std::unique_lock<std::shared_mutex> guard(mFileCacheMutex);
		auto [it, inserted] = mFileCache.try_emplace(hashPath(key), exists, dir, symlink);
		if (!inserted)
		{
			it->second._exists = exists;
			it->second._directory = dir;
			it->second._symlink = symlink;
		}
	}

	static void remove(const std::string& key)
	{
		if (!Settings::UseFileCache())
			return;

		std::unique_lock<std::shared_mutex> guard(mFileCacheMutex);

		mFileCache.erase(hashPath(key));

		auto parent = getParent(key);
		while (!parent.empty())
		{
			mFileCache.erase(hashPath(parent + "/*"));
			parent = getParent(parent);
		}
	}

	template <typename Func>
	static std::optional<bool> queryCacheEntry(const std::string& key, Func func)
	{
		if (!Settings::UseFileCache())
			return std::nullopt;

		auto hash = hashPath(key);
		{
			std::shared_lock<std::shared_mutex> lock(mFileCacheMutex);
			if (auto* e = getCacheEntry(key, hash))
				return func(e);
		}

		auto fetched = statKey(key);
		std::unique_lock<std::shared_mutex> lock(mFileCacheMutex);
		return func(&insertEntry(hash, key, fetched));
	}

	static std::optional<bool> exists(const std::string& key)
	{
		return queryCacheEntry(key, [](const FileCache* e)
		    { return std::optional<bool>(e->_exists); });
	}

	// Non-blocking probe: returns true if the key's existence is already
	// recorded in the cache (either exists or known-not-to-exist).
	// Never calls stat64 — safe to call from the render thread.
	static bool isCached(const std::string& key)
	{
		if (!Settings::UseFileCache())
			return false;

		auto hash = hashPath(key);
		std::shared_lock<std::shared_mutex> lock(mFileCacheMutex);
		if (mFileCache.count(hash))
			return true;
		return mFileCache.count(hashPath(getParent(key) + "/*")) > 0;
	}

	static std::optional<bool> isRegularFile(const std::string& key)
	{
		return queryCacheEntry(key, [](const FileCache* e)
		    { return std::optional<bool>(e->_exists && !e->_directory && !e->_symlink); });
	}

	static std::optional<bool> isDirectory(const std::string& key)
	{
		return queryCacheEntry(key, [](const FileCache* e)
		    { return std::optional<bool>(e->_exists && e->_directory); });
	}

	static std::optional<bool> isSymlink(const std::string& key)
	{
		return queryCacheEntry(key, [](const FileCache* e)
		    { return std::optional<bool>(e->_exists && e->_symlink); });
	}

	static std::optional<bool> isHidden(const std::string& key)
	{
		return queryCacheEntry(key, [&key](const FileCache* e)
		    { return std::optional<bool>(e->_exists && (e->_hidden || getFileName(key)[0] == '.')); });
	}

	static void resetCache()
	{
		std::unique_lock<std::shared_mutex> guard(mFileCacheMutex);
		mFileCache.clear();
	}

  private:
	// Looks up key in the cache. MUST be called under at least a shared_lock.
	// Returns pointer to the entry if found (including parent-wildcard hits,
	// which return a static "not exists" sentinel), or nullptr if not cached.
	static const FileCache* getCacheEntry(const std::string& key, size_t hash)
	{
		if (mFileCache.empty())
			return nullptr;

		auto it = mFileCache.find(hash);
		if (it != mFileCache.cend())
			return &it->second;

		it = mFileCache.find(hashPath(getParent(key) + "/*"));
		if (it != mFileCache.cend())
		{
			static const FileCache notExists(false, false);
			return &notExists;
		}

		return nullptr;
	}

	// Performs filesystem I/O with NO lock held — safe to call concurrently.
	static FileCache statKey(const std::string& key)
	{
		struct stat64 info;
		int ret = stat64(key.c_str(), &info);

		bool exists = ret == 0;
		bool directory = exists && S_ISDIR(info.st_mode);
		bool symlink = exists && S_ISLNK(info.st_mode);
		if (symlink)
		{
			struct stat64 si;
			if (stat64(resolveSymlink(key).c_str(), &si) == 0)
				directory = S_ISDIR(si.st_mode);
		}

		return FileCache(exists, directory, symlink);
	}

	// Inserts a pre-computed entry. MUST be called with exclusive lock held.
	// Double-checks for races: returns the authoritative entry (ours or a
	// concurrent thread's insert, whichever arrived first).
	static const FileCache& insertEntry(size_t hash, const std::string& key, FileCache fetched)
	{
		auto it = mFileCache.find(hash);
		if (it != mFileCache.cend())
			return it->second;

		it = mFileCache.find(hashPath(getParent(key) + "/*"));
		if (it != mFileCache.cend())
			return mFileCache.try_emplace(hash, false, false).first->second;

		return mFileCache.try_emplace(hash, fetched).first->second;
	}

	bool _exists;
	bool _directory;
	bool _hidden;
	bool _symlink;

	static std::unordered_map<size_t, FileCache> mFileCache;
	static std::shared_mutex mFileCacheMutex;

	static size_t hashPath(const std::string& path)
	{
		return std::hash<std::string>{}(getGenericPath(path));
	}
};

		std::unordered_map<size_t, FileCache> FileCache::mFileCache;
		std::shared_mutex FileCache::mFileCacheMutex;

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

							bool hidden = name[0] == '.';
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
								for (const auto& item : getDirContent(fullName, true, includeHidden))   // NOLINT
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
							fi.hidden = name[0] == '.';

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


		void forget(const std::string& path)
		{
			FileCache::remove(path);
		}

		void forgetAll()
		{
			FileCache::resetCache();
		}
	}   // namespace FileSystem
}   // namespace Reference
