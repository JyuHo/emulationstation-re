// Media selection of the screensaver: the games with a video or an image are collected once, then
// picked at random and removed from the list until it is empty. A custom folder setting bypasses
// the game list and reads the configured directory instead.
#include "SystemScreenSaver.h"
#include "SystemScreenSaverInternal.h"

#include "FileData.h"
#include "Log.h"
#include "PowerSaver.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "views/ViewController.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/VideoVlcComponent.h"
#include "math/Vector2i.h"
#include "utils/FileSystemUtil.h"
#include "utils/Randomizer.h"
#include "views/gamelist/IGameListView.h"

#include <algorithm>
#include <string>
#include <unordered_set>
#include <vector>

#include "Paths.h"
unsigned long SystemScreenSaver::countGameListNodes(bool video)
{
	if (video && mGamesWithVideosLoaded)
		return mGamesWithVideos.size();

	if (!video && mGamesWithImagesLoaded)
		return mGamesWithImages.size();

	unsigned long nodeCount = 0;

	if (video)
	{
		mGamesWithVideosLoaded = true;
		mGamesWithVideos.clear();
	}
	else
	{
		mGamesWithImagesLoaded = true;
		mGamesWithImages.clear();
	}

	std::unordered_set<FileData*> seen;

	for (auto system : SystemData::sSystemVector)
	{
		// We only want nodes from game systems that are not collections
		if (!system->isGameSystem() || system->isCollection() || system->hasPlatformId(PlatformIds::IMAGEVIEWER) || system->hasPlatformId(PlatformIds::PLATFORM_IGNORE))
			continue;

		auto games = system->getRootFolder()->getFilesRecursive(GAME, true);
		for (auto game : games)
		{
			if (!seen.insert(game).second)
				continue;

			if (video && !game->getVideoPath().empty())
			{
				mGamesWithVideos.push_back(game);
				nodeCount++;
			}
			else if (!video && !game->getImagePath().empty())
			{
				mGamesWithImages.push_back(game);
				nodeCount++;
			}
		}
	}

	return nodeCount;
}

std::string SystemScreenSaver::selectGameMedia(FileData* game, bool video)
{
	std::string path = video ? game->getVideoPath() : game->getImagePath();
	if (!Utils::FileSystem::exists(path))
		return "";

	mSystemName = game->getSourceFileData()->getSystem()->getFullName();
	mGameName = game->getSourceFileData()->getSystem()->getName();
	mCurrentGame = game;

	return path;
}

std::string SystemScreenSaver::pickRandomGameMedia(bool video)
{
	mCurrentGame = nullptr;

	int count = countGameListNodes(video);
	if (count == 0)
		return "";

	std::vector<FileData*>* games = video ? &mGamesWithVideos : &mGamesWithImages;

	int index = Randomizer::random(count) % count;

	while (!games->empty())
	{
		auto path = selectGameMedia(games->at(index), video);
		games->erase(games->begin() + index);

		if (!path.empty())
		{
			if (games->empty())
			{
				(video ? mGamesWithVideosLoaded : mGamesWithImagesLoaded) = false;
				if (video)
					LOG(LogDebug) << "VideoScreenSaver::pickRandomGameMedia - All videos used, resetting list.";
				else
					LOG(LogDebug) << "ImageScreenSaver::pickRandomGameMedia - All images used, resetting list.";
			}
			return path;
		}

		// move index one step backward with wrap-around
		index = (index + games->size() - 1) % games->size();
	}

	return "";
}

std::string SystemScreenSaver::pickRandomCustomImage(bool video)
{
	std::string path;

	std::string imageDir = Settings::getInstance()->getString(video ? "SlideshowScreenSaverVideoDir" : "SlideshowScreenSaverImageDir");
	if (imageDir.empty())
		imageDir = Paths::getScreenShotPath();

	if (Utils::FileSystem::isDirectory(imageDir))
	{
		std::string imageFilter = Settings::getInstance()->getString(video ? "SlideshowScreenSaverVideoFilter" : "SlideshowScreenSaverImageFilter");
		std::vector<std::string> matchingFiles;
		Utils::FileSystem::stringList dirContent = Utils::FileSystem::getDirContent(imageDir, Settings::getInstance()->getBool(video ? "SlideshowScreenSaverVideoRecurse" : "SlideshowScreenSaverRecurse"));

		for (Utils::FileSystem::stringList::const_iterator it = dirContent.cbegin(); it != dirContent.cend(); ++it)
		{
			if (Utils::FileSystem::isRegularFile(*it))
			{
				// If the image filter is empty, or the file extension is in the filter string,
				//  add it to the matching files list
				if ((imageFilter.length() <= 0) ||
				    (imageFilter.find(Utils::FileSystem::getExtension(*it)) != std::string::npos))
				{
					matchingFiles.push_back(*it);
				}
			}
		}

		int fileCount = (int)matchingFiles.size();
		if (fileCount > 0)
		{
			// get a random index in the range 0 to fileCount (exclusive)
			int randomIndex = Randomizer::random(fileCount);   // rand() % fileCount;
			path = matchingFiles[randomIndex];
		}
		else
		{
			LOG(LogError) << "Slideshow Screensaver - No image files found\n";
		}
	}
	else
	{
		LOG(LogError) << "Slideshow Screensaver - Image directory does not exist: " << imageDir << "\n";
	}

	return path;
}
