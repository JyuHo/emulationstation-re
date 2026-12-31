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
struct EsAudioState;
struct EsMusic;
class ThemeData;

class AudioManager
{
  private:
	AudioManager();

	static std::vector<std::shared_ptr<Sound>> sSoundVector;
	static AudioManager* sInstance;

	void playMusic(const std::string& path);
	void replayThemeMusic();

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
	void stopMusic(bool fadeOut = true);

	std::string getSongName() const;

	bool songNameChanged() const;
	void resetSongNameChangedFlag();

	bool isSongPlaying() const;

	void changePlaylist(const std::shared_ptr<ThemeData>& theme, bool force = false);

	virtual ~AudioManager();

	static void setVideoPlaying(bool state);
	static void update(int deltaTime);

	static int getMaxMusicVolume();

private:
  void songStarted(const std::string& song, size_t count);
  bool findSongs();
  bool playFavorite(bool continueIfPlaying);

  EsAudioState* mState;

  struct FreeMusic
  {
	  void operator()(EsMusic* music) const;
  };
	std::unique_ptr<EsMusic, FreeMusic> mSongs;   // to choose from, and the last ones played
};

#endif // ES_CORE_AUDIO_MANAGER_H
