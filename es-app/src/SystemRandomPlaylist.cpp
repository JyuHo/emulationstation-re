#include "SystemRandomPlaylist.h"
#include "es_rust.h"
#include "utils/RustText.h"

// Random background playlist: caches the artwork and video paths of one system and returns a
// random, still existing item, avoiding the need to rescan the gamelist for every transition.
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "SystemData.h"
#include "FileData.h"

///////////// SystemRandomPlaylist ///////////// 

static std::random_device mRandomDevice;
std::map<std::string, std::vector<std::string>> SystemRandomPlaylist::mFileCache;

SystemRandomPlaylist::SystemRandomPlaylist(SystemData* system, PlaylistType type) : mMt19937(mRandomDevice())
{
	mFirstRun = true;
	mSystem = system;
	mType = type;
}

void SystemRandomPlaylist::resetCache()
{
	mFileCache.clear();
}

std::string SystemRandomPlaylist::getNextItem()
{
	using Utils::RustText::view;

	if (mFirstRun)
	{
		std::string key;
		es_random_playlist_key(view(mSystem->getName()), static_cast<uint8_t>(mType), &key, Utils::RustText::append);

		auto it = mFileCache.find(key);
		if (it != mFileCache.cend())
			mPaths = it->second;
		else
		{
			std::vector<FileData*> files = mSystem->getRootFolder()->getFilesRecursive(GAME, false);

			for (auto file : files)
			{
				std::string path;

				switch (mType)
				{
				case IMAGE:
					path = file->getImagePath();
					break;
				case THUMBNAIL:
					path = file->getThumbnailPath();
					break;
				case MARQUEE:
					path = file->getMarqueePath();
					break;
				case FANART:
					path = file->getMetadata(MetaDataId::FanArt);
					break;
				case TITLESHOT:
					path = file->getMetadata(MetaDataId::TitleShot);
					break;
				case VIDEO:
					path = file->getVideoPath();
					break;
				}

				if (!path.empty())
					mPaths.push_back(path);
			}

			if (mType == FANART && mPaths.size() == 0)
			{
				for (auto file : files)
				{
					std::string path = file->getThumbnailPath();
					if (!path.empty())
						mPaths.push_back(path);
				}
			}

			mFileCache[key] = mPaths;
		}

		if (mPaths.size() > 0)
			mUniformDistribution = std::uniform_int_distribution<int>(0, mPaths.size() - 1);

		mFirstRun = false;
	}

	if (mPaths.size() > 0)
	{
		const int idx = mUniformDistribution(mMt19937);
		if (idx >= 0 && idx < (int)mPaths.size())
		{
			std::vector<EsText> paths;
			paths.reserve(mPaths.size());
			for (const std::string& path : mPaths)
				paths.push_back(view(path));

			const auto exists = [](void*, EsText path)
			{ return Utils::FileSystem::exists(Utils::RustText::text(path)); };
			const int32_t found = es_random_playlist_next({ paths.data(), paths.size() }, static_cast<size_t>(idx), nullptr, exists);
			if (found >= 0 && found < (int32_t)mPaths.size())
				return mPaths[static_cast<size_t>(found)];
		}
	}

	return "";
}
