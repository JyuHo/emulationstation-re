#pragma once
#ifndef ES_RUST_CORE_AUDIO_H
#define ES_RUST_CORE_AUDIO_H

// The rules of the sound of ES (es-utils/src/core_audio.rs): background music, mixer voices, decoder choice,
// volumes, sound effects and screen reader. SDL, espeak, PulseAudio, ALSA, the files and the translations stay in C++.

#include "es_rust_sound.h"

extern "C"
{
	struct EsAudioState;    // what AudioManager keeps between two calls
	struct EsMusic;         // the songs to choose from, see es_rust_music.h
	struct EsVoices;        // the voices of the mixer
	struct EsSoundState;    // what Sound keeps: its path and its channel
	struct EsTextToSpeech;  // what the screen reader keeps: availability, initialization and enablement

	struct EsSamplesList
	{
		const EsSamples* items;
		size_t count;
	};

	// Background music

	EsAudioState* es_audio_state_new();
	void es_audio_state_free(EsAudioState* state);
	void es_audio_reset_for_init(EsAudioState* state);
	void es_audio_set_initialized(EsAudioState* state, bool initialized);
	bool es_audio_is_initialized(const EsAudioState* state);
	float es_audio_music_volume(const EsAudioState* state);
	void es_audio_set_music_volume(EsAudioState* state, float volume);
	bool es_audio_update_volume(EsAudioState* state, int32_t loudest, int32_t milliseconds);
	void es_audio_set_video_playing(EsAudioState* state, bool playing, bool backgroundMusic, bool videoLowersMusic, bool videoAudio);

	void es_audio_play_song(EsAudioState* state, EsText song);   // the title of a song, from its tags or its name
	void es_audio_current_song(const EsAudioState* state, void* out, EsAppend append);
	bool es_audio_song_name_changed(const EsAudioState* state);
	void es_audio_reset_song_name_changed(EsAudioState* state);
	void es_audio_current_music_path(const EsAudioState* state, void* out, EsAppend append);
	void es_audio_playing_theme_song(const EsAudioState* state, void* out, EsAppend append);
	bool es_audio_is_song_playing(const EsAudioState* state);

	struct EsStopMusicPlan
	{
		uint8_t action;   // 0 nothing, 1 stop now, 2 fade out
		int32_t fadeMs;
	};
	EsStopMusicPlan es_audio_stop_music(EsAudioState* state, bool fadeOut);

	struct EsPlayMusicPlan
	{
		bool stop;
		bool play;
	};
	EsPlayMusicPlan es_audio_play_music_plan(EsAudioState* state, bool backgroundMusic);
	void es_audio_music_started(EsAudioState* state, EsText path);
	uint8_t es_audio_music_finished(EsAudioState* state, bool backgroundMusic);   // 0 none, 1 theme, 2 random

	bool es_audio_change_playlist_start(EsAudioState* state, EsText systemFolder, bool force);
	typedef bool (*EsAudioPathExists)(void* context, EsText path);
	typedef void (*EsAudioCanonicalPath)(void* context, EsText path, void* out, EsAppend append);
	// 0 nothing, 1 the same song, 2 the theme sound, 3 a random song
	uint8_t es_audio_choose_playlist(EsAudioState* state, bool force, bool themeMusic, bool perSystem, const EsText* directoryPath, const EsText* bgsoundPath, void* context, EsAudioPathExists exists, EsAudioCanonicalPath canonical);

	bool es_audio_find_songs(EsAudioState* state, EsMusic* music, EsText userMusicPath, EsText esMusicPath, bool perSystem, bool useCache);

	bool es_audio_random_allowed(const EsAudioState* state, bool continueIfPlaying);
	bool es_audio_random_retry(const EsAudioState* state);

	struct EsFavoriteChoice
	{
		uint8_t action;   // 0 none and turn favorites off, 1 already playing, 2 play index
		size_t index;
	};
	typedef int32_t (*EsAudioRandom)(int32_t count);
	EsFavoriteChoice es_audio_favorite_action(const EsAudioState* state, size_t count, bool continueIfPlaying, EsAudioRandom random);
	void es_audio_song_started(EsAudioState* state, EsMusic* music, EsText song, size_t count);
	void es_audio_favorite_folder(EsText userMusicPath, EsText esMusicPath, void* out, EsAppend append);

	// Mixer voices

	EsVoices* es_audio_voices_new();
	void es_audio_voices_free(EsVoices* voices);
	void es_audio_voices_clear(EsVoices* voices);
	struct EsVoiceAdded
	{
		int32_t id;
		bool droppedOldest;
	};
	EsVoiceAdded es_audio_voice_add(EsVoices* voices);
	bool es_audio_voice_is_playing(const EsVoices* voices, int32_t id);
	uint32_t es_audio_voice_stop(EsVoices* voices, int32_t id);   // bits of the removed places
	uint32_t es_audio_voices_mix(EsVoices* voices, float* out, size_t count, EsSamplesList sounds);   // bits of the places still playing

	struct EsMusicMixEnd
	{
		bool destroy;
		bool finished;
	};
	EsMusicMixEnd es_audio_music_mix_end(bool fadedOut, bool decoderDone, int32_t gotFrames, int32_t frames, int32_t available);

	// Decoders: 0 wav, 1 vorbis, 2 flac, 3 mp3
	enum EsAudioDecoderKind : uint8_t
	{
		ES_AUDIO_DECODER_WAV = 0,
		ES_AUDIO_DECODER_VORBIS = 1,
		ES_AUDIO_DECODER_FLAC = 2,
		ES_AUDIO_DECODER_MP3 = 3,
	};
	size_t es_audio_decoder_order(EsText path, uint8_t* out, size_t capacity);

	// Volumes

	int32_t es_audio_clamp_volume(int32_t volume);
	int32_t es_audio_alsa_percent(int64_t raw, int64_t min, int64_t max);
	int64_t es_audio_alsa_raw(int32_t volume, int64_t min, int64_t max);
	int32_t es_audio_pulse_percent(uint32_t raw);
	uint32_t es_audio_pulse_volume(int32_t volume);
	int32_t es_audio_initial_pulse_volume(EsText value);
	bool es_audio_mixer_control_usable(bool hasPlaybackVolume, bool isActive);
	void es_audio_setting_override(EsText current, EsText setting, void* out, EsAppend append);

	// Sound effects

	EsSoundState* es_audio_sound_new();
	void es_audio_sound_free(EsSoundState* sound);
	void es_audio_sound_set_path(EsSoundState* sound, EsText path);
	void es_audio_sound_path(const EsSoundState* sound, void* out, EsAppend append);
	typedef bool (*EsSoundExists)(void* context, EsText path);
	bool es_audio_sound_should_load(const EsSoundState* sound, bool audioInitialized, bool enableSounds, void* context, EsSoundExists exists);
	bool es_audio_sound_can_play(const EsSoundState* sound, bool hasSample, bool enableSounds);
	int32_t es_audio_sound_channel(const EsSoundState* sound);
	void es_audio_sound_set_channel(EsSoundState* sound, int32_t channel);
	typedef bool (*EsVoicePlaying)(void* context, int32_t channel);
	bool es_audio_sound_is_playing(const EsSoundState* sound, void* context, EsVoicePlaying voicePlaying);
	int32_t es_audio_sound_take_channel(EsSoundState* sound);   // -1 when it is not playing

	// Screen reader

	EsTextToSpeech* es_audio_tts_new();
	void es_audio_tts_free(EsTextToSpeech* tts);
	bool es_audio_tts_available(const EsTextToSpeech* tts);
	bool es_audio_tts_enabled(const EsTextToSpeech* tts);
	bool es_audio_tts_initialized(const EsTextToSpeech* tts);

	// The callbacks of the screen reader may be null.
	typedef bool (*EsTtsInitialize)(void* context);
	typedef void (*EsTtsSetVoice)(void* context, EsText language, EsText voice);
	typedef void (*EsTtsTerminate)(void* context);
	typedef void (*EsTtsSayMessage)(void* context, bool enabled);
	typedef bool (*EsTtsIsPlaying)(void* context);
	typedef void (*EsTtsCancel)(void* context);
	typedef void (*EsTtsSynth)(void* context, EsText text);

	void es_audio_tts_init(EsTextToSpeech* tts, void* context, EsTtsInitialize initialize, EsTtsSetVoice setVoice);
	void es_audio_tts_deinit(EsTextToSpeech* tts, void* context, EsTtsTerminate terminate);
	void es_audio_tts_enable(EsTextToSpeech* tts, bool value, bool playSay, void* context, EsTtsInitialize initialize, EsTtsSetVoice setVoice, EsTtsTerminate terminate, EsTtsSayMessage sayMessage);
	bool es_audio_tts_toggle_target(const EsTextToSpeech* tts);
	void es_audio_tts_say(EsTextToSpeech* tts, EsText text, bool expand, EsText language, void* context, EsTtsSetVoice setVoice, EsTtsIsPlaying isPlaying, EsTtsCancel cancel, EsTtsSynth synth);
}

#endif   // ES_RUST_CORE_AUDIO_H
