#include "AudioManager.h"

#include "Log.h"
#include "Settings.h"
#include "es_rust_core_audio.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

void AudioManager::playMusic(const std::string& path)
{
	const EsPlayMusicPlan plan = es_audio_play_music_plan(mState, Settings::BackgroundMusic());
	if (plan.stop)
		Audio::Mixer::getInstance().stopMusic();
	if (!plan.play)
		return;

	// load a new music
	if (!Audio::Mixer::getInstance().playMusic(path, 1000))
		return;

	es_audio_music_started(mState, view(path));
}

void AudioManager::replayThemeMusic()
{
	std::string song;
	es_audio_playing_theme_song(mState, &song, append);
	playMusic(song);
}

void AudioManager::stopMusic(bool fadeOut)
{
	const EsStopMusicPlan plan = es_audio_stop_music(mState, fadeOut);
	if (plan.action == 1)
		Audio::Mixer::getInstance().stopMusic();   // Fade-out is nicer !
	else if (plan.action == 2)
		Audio::Mixer::getInstance().fadeOutMusic(plan.fadeMs);
}

std::string AudioManager::getCurrentSongPath() const
{
	std::string path;
	es_audio_current_music_path(mState, &path, append);
	return path;
}
