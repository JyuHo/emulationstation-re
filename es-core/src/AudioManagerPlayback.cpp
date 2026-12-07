#include "AudioManager.h"

#include "Log.h"
#include "Sound.h"
#include <SDL3/SDL.h>
#include "utils/StringUtil.h"
#include "Settings.h"

void AudioManager::playMusic(const std::string& path)
{
	if (!mInitialized)
		return;

	// free the previous music
	stopMusic(false);

	if (!Settings::BackgroundMusic())
		return;

	// load a new music
	if (!Audio::Mixer::getInstance().playMusic(path, 1000))
		return;

	mCurrentMusic = true;
	mCurrentMusicPath = path;
}

void AudioManager::musicEnd_callback()
{
	if (!AudioManager::getInstance()->mPlayingSystemThemeSong.empty())
	{
		AudioManager::getInstance()->playMusic(AudioManager::getInstance()->mPlayingSystemThemeSong);
		return;
	}

	AudioManager::getInstance()->playRandomMusic(false);
}

void AudioManager::stopMusic(bool fadeOut)
{
	if (!mCurrentMusic)
		return;

	if (fadeOut)
		Audio::Mixer::getInstance().fadeOutMusic(500);   // Fade-out is nicer !
	else
		Audio::Mixer::getInstance().stopMusic();

	mCurrentMusicPath = "";
	mCurrentMusic = false;
}

std::string AudioManager::getCurrentSongPath() const
{
	return mCurrentMusicPath;
}
