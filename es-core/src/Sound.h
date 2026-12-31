#pragma once
#ifndef ES_CORE_SOUND_H
#define ES_CORE_SOUND_H

#include "audio/AudioMixer.h"
#include <map>
#include <memory>
#include <string>

class ThemeData;
struct EsSoundState;

class Sound
{
	EsSoundState* mState;
	Audio::SamplePtr mSampleData;

  public:
	static std::shared_ptr<Sound> get(const std::string& path);
	static std::shared_ptr<Sound> getFromTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& elem);

	~Sound();

	void init();
	void deinit();

	void loadFile(const std::string& path);

	void play();
	bool isPlaying() const;
	void stop();

private:
  Sound(const std::string& path = "");
  Sound(const Sound&) = delete;
  Sound& operator=(const Sound&) = delete;

  static std::map<std::string, std::shared_ptr<Sound>> sMap;
};

#endif // ES_CORE_SOUND_H
