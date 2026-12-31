#include "AudioManager.h"

#include "Log.h"
#include "Settings.h"
#include "Sound.h"
#include <SDL3/SDL.h>
#include "ThemeData.h"
#include "es_rust_core_audio.h"
#include "es_rust_music.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

AudioManager* AudioManager::sInstance = NULL;
std::vector<std::shared_ptr<Sound>> AudioManager::sSoundVector;

AudioManager::AudioManager()
    : mState(es_audio_state_new()), mSongs(es_music_new())
{
	init();
}

AudioManager::~AudioManager()
{
	deinit();
	es_audio_state_free(mState);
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
	return sInstance != nullptr && es_audio_is_initialized(sInstance->mState);
}

void AudioManager::init()
{
	if (es_audio_is_initialized(mState))
		return;

	es_audio_reset_for_init(mState);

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
		es_audio_set_music_volume(mState, 0);
		LOG(LogError) << "MUSIC Error - Unable to open the audio mixer: " << SDL_GetError();
	}
	else
	{
		LOG(LogInfo) << "SDL AUDIO Initialized";
		es_audio_set_initialized(mState, true);

		// Reload known sounds
		for (unsigned int i = 0; i < sSoundVector.size(); i++)
			sSoundVector[i]->init();

		es_audio_set_music_volume(mState, static_cast<float>(getMaxMusicVolume()));
		Audio::Mixer::getInstance().setMusicVolume((int)es_audio_music_volume(mState));
	}
}

void AudioManager::deinit()
{
	if (!es_audio_is_initialized(mState))
		return;

	LOG(LogDebug) << "AudioManager::deinit";

	es_audio_set_initialized(mState, false);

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

std::string AudioManager::getSongName() const
{
	std::string song;
	es_audio_current_song(mState, &song, append);
	return song;
}

bool AudioManager::songNameChanged() const
{
	return es_audio_song_name_changed(mState);
}

void AudioManager::resetSongNameChangedFlag()
{
	es_audio_reset_song_name_changed(mState);
}

bool AudioManager::isSongPlaying() const
{
	return es_audio_is_song_playing(mState);
}

void AudioManager::changePlaylist(const std::shared_ptr<ThemeData>& theme, bool force)
{
	if (theme == nullptr)
		return;

	const std::string systemFolder = theme->getSystemThemeFolder();
	if (!es_audio_change_playlist_start(mState, view(systemFolder), force))
		return;

	if (!Settings::BackgroundMusic())
		return;

	const ThemeData::ThemeElement* elem = theme->getElement("system", "directory", "sound");
	std::string directoryPath;
	const bool hasDirectory = elem && elem->has("path");
	if (hasDirectory)
		directoryPath = elem->get<std::string>("path");

	const bool themeMusic = Settings::getInstance()->getBool("audio.thememusics");

	std::string bgsoundPath;
	bool hasBgsound = false;
	if (themeMusic)
	{
		elem = theme->getElement("system", "bgsound", "sound");
		if (elem && elem->has("path"))
		{
			bgsoundPath = elem->get<std::string>("path");
			hasBgsound = true;
		}
	}

	const EsText directoryText = view(directoryPath);
	const EsText bgsoundText = view(bgsoundPath);
	const uint8_t action = es_audio_choose_playlist(
	    mState, force, themeMusic, Settings::getInstance()->getBool("audio.persystem"),
	    hasDirectory ? &directoryText : nullptr,
	    hasBgsound ? &bgsoundText : nullptr,
	    nullptr,
	    [](void*, EsText path)
	    { return Utils::FileSystem::exists(Utils::RustText::text(path)); },
	    [](void*, EsText path, void* out, EsAppend add)
	    {
		    const std::string canonical = Utils::FileSystem::getCanonicalPath(Utils::RustText::text(path));
		    add(out, reinterpret_cast<const uint8_t*>(canonical.data()), canonical.size());
	    });

	if (action == 2)
	{
		std::string song;
		es_audio_playing_theme_song(mState, &song, append);
		playMusic(song);
	}
	else if (action == 3)
		playRandomMusic(false);
}

void AudioManager::setVideoPlaying(bool state)
{
	if (sInstance == nullptr)
		return;

	es_audio_set_video_playing(sInstance->mState, state, Settings::BackgroundMusic(),
	    Settings::getInstance()->getBool("VideoLowersMusic"),
	    Settings::getInstance()->getBool("VideoAudio"));
}

int AudioManager::getMaxMusicVolume()
{
	return es_music_volume(Settings::getInstance()->getInt("MusicVolume"));
}

void AudioManager::update(int deltaTime)
{
	if (sInstance == nullptr || !es_audio_is_initialized(sInstance->mState))
		return;

	// The mixer only flags the end of a song : chain the next one here, on the main thread
	if (Audio::Mixer::getInstance().takeMusicFinished())
	{
		const uint8_t action = es_audio_music_finished(sInstance->mState, Settings::BackgroundMusic());
		if (action == 1)
			sInstance->replayThemeMusic();
		else if (action == 2)
			sInstance->playRandomMusic(false);
	}

	if (!Settings::BackgroundMusic())
		return;

	if (es_audio_update_volume(sInstance->mState, getMaxMusicVolume(), deltaTime))
		Audio::Mixer::getInstance().setMusicVolume((int)es_audio_music_volume(sInstance->mState));
}
