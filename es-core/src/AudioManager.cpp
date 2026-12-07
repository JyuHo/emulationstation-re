#include "FavoriteMusicManager.h"
#include "AudioManager.h"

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

// batocera
// Size of last played music history as a percentage of file total
#define LAST_PLAYED_SIZE 0.4

AudioManager* AudioManager::sInstance = NULL;
std::vector<std::shared_ptr<Sound>> AudioManager::sSoundVector;

AudioManager::AudioManager() : mCurrentMusic(false), mInitialized(false), mMusicVolume(Audio::MAX_VOLUME), mVideoPlaying(false)
{
	init();
}

AudioManager::~AudioManager()
{
	deinit();
}

AudioManager* AudioManager::getInstance()
{
	// check if an AudioManager instance is already created, if not create one
	if (sInstance == nullptr)
		sInstance = new AudioManager();

	return sInstance;
}

bool AudioManager::isInitialized()
{
	if (sInstance == nullptr)
		return false;

	return sInstance->mInitialized;
}

void AudioManager::init()
{
	if (mInitialized)
		return;

	mSongNameChanged = false;
	mPlayingSystemThemeSong = "none";
	std::deque<std::string> mLastPlayed;

#ifdef __linux__
	SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "pipewire,pulseaudio,alsa");
#endif

	if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
	{
		LOG(LogError) << "Error initializing SDL audio!\n"
		              << SDL_GetError();
		return;
	}

	// Open the audio device and pause
	if (!Audio::Mixer::getInstance().open())
	{
		mMusicVolume = 0;
		LOG(LogError) << "MUSIC Error - Unable to open the audio mixer: " << SDL_GetError();
	}
	else
	{
		LOG(LogInfo) << "SDL AUDIO Initialized";
		mInitialized = true;

		// Reload known sounds
		for (unsigned int i = 0; i < sSoundVector.size(); i++)
			sSoundVector[i]->init();

		mMusicVolume = getMaxMusicVolume();
		Audio::Mixer::getInstance().setMusicVolume((int)mMusicVolume);
	}
}

void AudioManager::deinit()
{
	if (!mInitialized)
		return;

	LOG(LogDebug) << "AudioManager::deinit";

	mInitialized = false;

	// stop all playback
	stop();
	stopMusic();

	// Free known sounds from memory
	for (unsigned int i = 0; i < sSoundVector.size(); i++)
		sSoundVector[i]->deinit();

	// completely tear down SDL audio. else SDL hogs audio resources and emulators might fail to start...
	Audio::Mixer::getInstance().close();
	SDL_QuitSubSystem(SDL_INIT_AUDIO);

	LOG(LogInfo) << "SDL AUDIO Deinitialized";
}

void AudioManager::registerSound(std::shared_ptr<Sound>& sound)
{
	getInstance();
	sSoundVector.push_back(sound);
}

void AudioManager::unregisterSound(std::shared_ptr<Sound>& sound)
{
	getInstance();
	for (unsigned int i = 0; i < sSoundVector.size(); i++)
	{
		if (sSoundVector.at(i) == sound)
		{
			sSoundVector[i]->stop();
			sSoundVector.erase(sSoundVector.cbegin() + i);
			return;
		}
	}
	LOG(LogWarning) << "AudioManager Error - tried to unregister a sound that wasn't registered!";
}

void AudioManager::play()
{
	getInstance();
}

void AudioManager::stop()
{
	// Stop playing all Sounds
	for (unsigned int i = 0; i < sSoundVector.size(); i++)
		if (sSoundVector.at(i)->isPlaying())
			sSoundVector[i]->stop();
}

void AudioManager::setSongName(const std::string& song)
{
	if (song == mCurrentSong)
		return;

	mCurrentSong = song;
	mSongNameChanged = true;
}

void AudioManager::changePlaylist(const std::shared_ptr<ThemeData>& theme, bool force)
{
	if (theme == nullptr)
		return;

	if (!force && mSystemName == theme->getSystemThemeFolder())
		return;

	mSystemName = theme->getSystemThemeFolder();
	mCurrentThemeMusicDirectory = "";

	if (!Settings::BackgroundMusic())
		return;

	const ThemeData::ThemeElement* elem = theme->getElement("system", "directory", "sound");

	if (Settings::getInstance()->getBool("audio.thememusics"))
	{
		if (elem && elem->has("path") && !Settings::getInstance()->getBool("audio.persystem"))
			mCurrentThemeMusicDirectory = elem->get<std::string>("path");

		std::string bgSound;

		elem = theme->getElement("system", "bgsound", "sound");
		if (elem && elem->has("path") && Utils::FileSystem::exists(elem->get<std::string>("path")))
		{
			bgSound = Utils::FileSystem::getCanonicalPath(elem->get<std::string>("path"));
			if (bgSound == mCurrentMusicPath)
				return;
		}

		// Found a music for the system
		if (!bgSound.empty())
		{
			mPlayingSystemThemeSong = bgSound;
			playMusic(bgSound);
			return;
		}
	}

	if (force || !mPlayingSystemThemeSong.empty() || Settings::getInstance()->getBool("audio.persystem"))
		playRandomMusic(false);
}

void AudioManager::setVideoPlaying(bool state)
{
	if (sInstance == nullptr || !sInstance->mInitialized || !Settings::BackgroundMusic())
		return;

	if (state && (!Settings::getInstance()->getBool("VideoLowersMusic") || !Settings::getInstance()->getBool("VideoAudio")))
	{
		sInstance->mVideoPlaying = false;
		return;
	}

	sInstance->mVideoPlaying = state;
}

int AudioManager::getMaxMusicVolume()
{
	int linearVolume = Settings::getInstance()->getInt("MusicVolume");
	double logarithmicVolume = (linearVolume == 0) ? 0 : std::pow(10.0, (linearVolume - 100) / 40.0) * Audio::MAX_VOLUME;
	int ret = static_cast<int>(logarithmicVolume);
	if (ret > Audio::MAX_VOLUME)
		return Audio::MAX_VOLUME;

	if (ret < 0)
		return 0;

	return ret;
}

void AudioManager::update(int deltaTime)
{
	if (sInstance == nullptr || !sInstance->mInitialized)
		return;

	// The mixer only flags the end of a song : chain the next one here, on the main thread
	if (Audio::Mixer::getInstance().takeMusicFinished())
	{
		sInstance->mCurrentMusic = false;
		sInstance->mCurrentMusicPath = "";

		if (Settings::BackgroundMusic())
			musicEnd_callback();
	}

	if (!Settings::BackgroundMusic())
		return;

	float deltaVol = deltaTime / 8.0f;

	//	#define MINVOL 5

	int maxVol = getMaxMusicVolume();
	int minVol = maxVol / 20;
	if (maxVol > 0 && minVol == 0)
		minVol = 1;

	if (sInstance->mVideoPlaying && sInstance->mMusicVolume != minVol)
	{
		if (sInstance->mMusicVolume > minVol)
		{
			sInstance->mMusicVolume -= deltaVol;
			if (sInstance->mMusicVolume < minVol)
				sInstance->mMusicVolume = minVol;
		}

		Audio::Mixer::getInstance().setMusicVolume((int)sInstance->mMusicVolume);
	}
	else if (!sInstance->mVideoPlaying && sInstance->mMusicVolume != maxVol)
	{
		if (sInstance->mMusicVolume < maxVol)
		{
			sInstance->mMusicVolume += deltaVol;
			if (sInstance->mMusicVolume > maxVol)
				sInstance->mMusicVolume = maxVol;
		}
		else
			sInstance->mMusicVolume = maxVol;

		Audio::Mixer::getInstance().setMusicVolume((int)sInstance->mMusicVolume);
	}
}
