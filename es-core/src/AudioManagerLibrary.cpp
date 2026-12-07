#include "AudioManager.h"
#include "FavoriteMusicManager.h"

// Size of the last-played history as a fraction of the music library.
#define LAST_PLAYED_SIZE 0.4

#include "Log.h"
#include "Settings.h"
#include "Sound.h"
#include <SDL3/SDL.h>
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/Randomizer.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "Paths.h"
#include "id3v2lib/include/id3v2lib.h"

#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <algorithm>
#include <unistd.h>

void AudioManager::getMusicIn(const std::string& path, std::vector<std::string>& all_matching_files)
{
	if (!Utils::FileSystem::isDirectory(path))
		return;

	bool anySystem = !Settings::getInstance()->getBool("audio.persystem");

	auto dirContent = Utils::FileSystem::getDirContent(path);
	for (auto it = dirContent.cbegin(); it != dirContent.cend(); ++it)
	{
		if (Utils::FileSystem::isDirectory(*it))
		{
			if (*it == "." || *it == "..")
				continue;

			if (anySystem || mSystemName == Utils::FileSystem::getFileName(*it))
				getMusicIn(*it, all_matching_files);
		}
		else if (Utils::FileSystem::isAudio(*it))
			all_matching_files.push_back(*it);
	}
}

// batocera
// Add the current song to the last played history, truncating as needed
void AudioManager::addLastPlayed(const std::string& newSong, int totalMusic)
{
	int historySize = std::floor(totalMusic * LAST_PLAYED_SIZE);
	if (historySize < 1)
	{
		// Number of songs is too small to bother with
		return;
	}

	while ((int)mLastPlayed.size() > historySize)
		mLastPlayed.pop_back();

	mLastPlayed.push_front(newSong);

	LOG(LogDebug) << "Adding " << newSong << " to last played, " << mLastPlayed.size() << " in history";
}

// batocera
// Check if current song exists in last played history
bool AudioManager::songWasPlayedRecently(const std::string& song)
{
	for (std::string i : mLastPlayed)   // NOLINT
	{
		if (song == i)
		{
			return true;
		}
	}
	return false;
}

void AudioManager::playRandomMusic(bool continueIfPlaying)
{
	if (!Settings::BackgroundMusic())
		return;

	if (Settings::getInstance()->getBool("audio.useFavoriteMusic"))
	{
		std::string favoritesFile = FavoriteMusicManager::getFavoriteMusicFilePath();
		auto favorites = FavoriteMusicManager::loadFavoriteSongs(favoritesFile);

		if (favorites.empty())
		{
			LOG(LogInfo) << "No favorite music found in " << favoritesFile;
			Settings::getInstance()->setBool("audio.useFavoriteMusic", false);
			Settings::getInstance()->saveFile();
		}
		else
		{
			// Normal favorite playback logic
			int randomIndex = Randomizer::random(favorites.size());
			std::string chosenSongPath = favorites[randomIndex].first;

			if (mCurrentMusic && continueIfPlaying)
				return;

			LOG(LogInfo) << "Playing favorite music: " << favorites[randomIndex].second
			             << " (" << chosenSongPath << ")";
			playMusic(chosenSongPath);
			playSong(chosenSongPath);
			addLastPlayed(chosenSongPath, favorites.size());
			mPlayingSystemThemeSong = "";
			return;
		}
	}

	if (mCurrentMusic && continueIfPlaying)
		return;

	std::vector<std::string> musics;

	if (!mCurrentThemeMusicDirectory.empty())
		getMusicIn(mCurrentThemeMusicDirectory, musics);

	if (musics.empty())
		getMusicIn(Paths::getUserMusicPath(), musics);

	if (musics.empty())
		getMusicIn(Paths::getMusicPath(), musics);

	if (musics.empty())
		return;
retry:

	int randomIndex = Randomizer::random(musics.size());

	int maxRecent = musics.size() - 1;   // Security for retry goto
	while (maxRecent > 0 && songWasPlayedRecently(musics[randomIndex]))
	{
		LOG(LogDebug) << "Music "
		                 " << musics.at(randomIndex) << "
		                 " was played recently, trying again";
		randomIndex = Randomizer::random(musics.size());

		maxRecent--;
	}

	std::string path = musics[randomIndex];
	playMusic(path);

	if (mInitialized && !mCurrentMusic && Settings::BackgroundMusic() && musics.size() > 1)
	{
		musics.erase(std::remove(musics.begin(), musics.end(), path), musics.end());
		goto retry;
	}

	playSong(path);
	addLastPlayed(path, musics.size());
	mPlayingSystemThemeSong = "";
}
