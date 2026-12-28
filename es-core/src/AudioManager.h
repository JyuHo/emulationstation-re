#pragma once
#ifndef ES_CORE_AUDIO_MANAGER_H
#define ES_CORE_AUDIO_MANAGER_H

#include <SDL3/SDL_audio.h>
#include <memory>
#include <vector>
#include "audio/AudioMixer.h"
#include <string>
#include <iostream>
#include <math.h>

class Sound;
struct EsMusic;
class ThemeData;

class AudioManager
{	
private:
	AudioManager();

	static std::vector<std::shared_ptr<Sound>> sSoundVector;
	static AudioManager* sInstance;

	bool mCurrentMusic;   // a song is loaded in the mixer
	void playMusic(const std::string& path);
	static void musicEnd_callback();	

	std::string mSystemName;			// Per system music folder
	std::string mCurrentSong;			// Song name displayed in pop-ups
	std::string mCurrentThemeMusicDirectory;
	std::string mCurrentMusicPath;   //  Stores the full path of the currently playing song

	bool		mInitialized;
	std::string	mPlayingSystemThemeSong;

public:
	static AudioManager* getInstance();
	static bool isInitialized();
	
	void init();
	void deinit();

	void registerSound(std::shared_ptr<Sound>& sound);

	void play();
	std::string getCurrentSongPath() const;
	void stop();

	void playRandomMusic(bool continueIfPlaying = true);
	void stopMusic(bool fadeOut=true);
	
	inline const std::string getSongName() const { return mCurrentSong; }

	bool songNameChanged() { return mSongNameChanged; }
	void resetSongNameChangedFlag() { mSongNameChanged = false; }
	
	inline bool isSongPlaying() { return mCurrentMusic; }

	void changePlaylist(const std::shared_ptr<ThemeData>& theme, bool force = false);

	virtual ~AudioManager();

	float mMusicVolume;
	int mVideoPlaying;

	static void setVideoPlaying(bool state);
	static void update(int deltaTime);

	static int getMaxMusicVolume();

	//  New function to get the full path of the currently playing song

private:
	void playSong(const std::string& song);
	void setSongName(const std::string& song);
	bool findSongs();
	bool playFavorite(bool continueIfPlaying);
	void songStarted(const std::string& song, size_t count);

	bool mSongNameChanged;

	struct FreeMusic
	{
		void operator()(EsMusic* music) const;
	};
	std::unique_ptr<EsMusic, FreeMusic> mSongs;   // to choose from, and the last ones played
};

#endif // ES_CORE_AUDIO_MANAGER_H
