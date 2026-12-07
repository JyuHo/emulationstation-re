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

		auto parent = Utils::FileSystem::getParent(key);
		while (!parent.empty())
		{
			mFileCache.erase(hashPath(parent + "/*"));
			parent = Utils::FileSystem::getParent(parent);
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
		return func(&insertEntry(hash, key, std::move(fetched)));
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
		return mFileCache.count(hashPath(Utils::FileSystem::getParent(key) + "/*")) > 0;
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

		it = mFileCache.find(hashPath(Utils::FileSystem::getParent(key) + "/*"));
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

		it = mFileCache.find(hashPath(Utils::FileSystem::getParent(key) + "/*"));
		if (it != mFileCache.cend())
			return mFileCache.try_emplace(hash, false, false).first->second;

		return mFileCache.try_emplace(hash, std::move(fetched)).first->second;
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
