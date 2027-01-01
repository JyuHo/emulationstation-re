// Compares the audio core rules and state of es-utils/src/core_audio.rs (through es_rust_core_audio.h) with
// the C++ code that commit 40f87d235 replaced: AudioManager.cpp, AudioManagerLibrary.cpp, AudioManagerPlayback.cpp,
// AudioManagerTags.cpp, FavoriteMusicManager.cpp, Sound.cpp, TextToSpeech.cpp, VolumeControl.cpp,
// VolumeControlPulse.cpp, audio/AudioDecoder.cpp and audio/AudioMixer.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "es_rust_core_audio.h"
#include "es_rust_music.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include <unistd.h>

namespace
{
	std::mt19937_64 generator(20261231);   // always the same data, so a failure can be reproduced
	size_t checks = 0;
	size_t failures = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	bool yes()
	{
		return (generator() & 1) != 0;
	}

	void check(bool same, const std::string& what)
	{
		++checks;
		if (!same && ++failures <= 20)
			printf("FAILED %s\n", what.c_str());
	}

	EsText view(const std::string& text)
	{
		return { reinterpret_cast<const uint8_t*>(text.data()), text.size() };
	}

	std::string text(const EsText& text)
	{
		if (text.length == 0)
			return std::string();
		return std::string(reinterpret_cast<const char*>(text.data), text.length);
	}

	void append(void* out, const uint8_t* data, size_t length)
	{
		if (length != 0)
			static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	std::string currentSong(const EsAudioState* state)
	{
		std::string out;
		es_audio_current_song(state, &out, append);
		return out;
	}

	std::string currentMusicPath(const EsAudioState* state)
	{
		std::string out;
		es_audio_current_music_path(state, &out, append);
		return out;
	}

	std::string playingThemeSong(const EsAudioState* state)
	{
		std::string out;
		es_audio_playing_theme_song(state, &out, append);
		return out;
	}

	std::string favoriteFolder(const std::string& user, const std::string& es)
	{
		std::string out;
		const EsText userText = view(user);
		const EsText esText = view(es);
		es_audio_favorite_folder(userText, esText, &out, append);
		return out;
	}

	std::string settingOverride(const std::string& current, const std::string& setting)
	{
		std::string out;
		const EsText currentText = view(current);
		const EsText settingText = view(setting);
		es_audio_setting_override(currentText, settingText, &out, append);
		return out;
	}

	std::string soundPath(const EsSoundState* sound)
	{
		std::string out;
		es_audio_sound_path(sound, &out, append);
		return out;
	}

	std::string ttsVoice(const std::string& language)
	{
		return text(es_text_to_speech_voice(view(language)));
	}

	// The text of a music file, read by the old code through es_song_title (song.rs), which did not move here.
	std::string songTitle(const std::string& path)
	{
		std::string out;
		es_song_title(view(path), &out, append);
		return out;
	}

	//////////////////////////////////////////////////////////////////////////
	// The old C++ rules, copied from the files listed at the top of this file.

	namespace OldAudio
	{
		struct State
		{
			bool currentMusic = false;
			bool initialized = false;
			std::string currentSong;
			bool songNameChanged = false;
			std::string systemName;
			std::string currentThemeMusicDirectory;
			std::string currentMusicPath;
			std::string playingSystemThemeSong = "none";
			bool videoPlaying = false;
			float musicVolume = 128.0f;
		};

		struct StopPlan
		{
			uint8_t action = 0;   // 0 nothing, 1 stop now, 2 fade out
			int32_t fadeMs = 0;
		};

		struct PlayPlan
		{
			bool stop = false;
			bool play = false;
		};

		struct FavoriteChoice
		{
			uint8_t action = 0;   // 0 disabled, 1 already playing, 2 play index
			size_t index = 0;
		};

		void setSongName(State& state, const std::string& song)
		{
			if (song == state.currentSong)
				return;
			state.currentSong = song;
			state.songNameChanged = true;
		}

		// AudioManagerTags.cpp
		void playSong(State& state, const std::string& song)
		{
			if (song == state.currentSong)
				return;

			if (song.empty())
			{
				state.songNameChanged = true;
				state.currentSong.clear();
				return;
			}

			setSongName(state, songTitle(song));
		}

		// The two assignments at the beginning of AudioManager::init()
		void resetForInit(State& state)
		{
			state.songNameChanged = false;
			state.playingSystemThemeSong = "none";
		}

		// AudioManager::setVideoPlaying()
		void setVideoPlaying(State& state, bool playing, bool backgroundMusic, bool videoLowersMusic, bool videoAudio)
		{
			if (!state.initialized || !backgroundMusic)
				return;

			if (playing && (!videoLowersMusic || !videoAudio))
			{
				state.videoPlaying = false;
				return;
			}

			state.videoPlaying = playing;
		}

		// AudioManager::update(), before switching the mixer volume: the old code called es_music_next_volume.
		bool updateVolume(State& state, int32_t loudest, int32_t milliseconds)
		{
			return es_music_next_volume(&state.musicVolume, loudest, state.videoPlaying, milliseconds);
		}

		// AudioManager::stopMusic()
		StopPlan stopMusic(State& state, bool fadeOut)
		{
			if (!state.currentMusic)
				return {};

			state.currentMusicPath.clear();
			state.currentMusic = false;
			if (fadeOut)
				return { 2, 500 };
			return { 1, 0 };
		}

		// AudioManager::playMusic() up to the mixer calls
		PlayPlan playMusicPlan(State& state, bool backgroundMusic)
		{
			if (!state.initialized)
				return {};

			const bool stop = state.currentMusic;
			if (stop)
			{
				state.currentMusicPath.clear();
				state.currentMusic = false;
			}

			if (!backgroundMusic)
				return { stop, false };
			return { stop, true };
		}

		// AudioManager::playMusic() after Audio::Mixer::playMusic() succeeded
		void musicStarted(State& state, const std::string& path)
		{
			state.currentMusic = true;
			state.currentMusicPath = path;
		}

		// AudioManager::update() + AudioManager::musicEnd_callback()
		uint8_t musicFinished(State& state, bool backgroundMusic)
		{
			state.currentMusic = false;
			state.currentMusicPath.clear();
			if (!backgroundMusic)
				return 0;
			if (!state.playingSystemThemeSong.empty())
				return 1;
			return 2;
		}

		// The beginning of AudioManager::changePlaylist()
		bool changePlaylistStart(State& state, const std::string& systemFolder, bool force)
		{
			if (!force && state.systemName == systemFolder)
				return false;
			state.systemName = systemFolder;
			state.currentThemeMusicDirectory.clear();
			return true;
		}

		struct PlaylistRequest
		{
			bool force = false;
			bool themeMusic = false;
			bool perSystem = false;
			const std::string* directoryPath = nullptr;
			const std::string* bgsoundPath = nullptr;
		};

		// The rest of AudioManager::changePlaylist(): 0 nothing, 1 same song, 2 theme sound, 3 random song
		uint8_t choosePlaylist(
		    State& state,
		    const PlaylistRequest& request,
		    const std::function<bool(const std::string&)>& exists,
		    const std::function<std::string(const std::string&)>& canonical)
		{
			if (request.themeMusic)
			{
				if (request.directoryPath && !request.perSystem)
					state.currentThemeMusicDirectory = *request.directoryPath;

				std::string bgSound;
				if (request.bgsoundPath && exists(*request.bgsoundPath))
				{
					bgSound = canonical(*request.bgsoundPath);
					if (bgSound == state.currentMusicPath)
						return 1;
				}

				if (!bgSound.empty())
				{
					state.playingSystemThemeSong = bgSound;
					return 2;
				}
			}

			if (request.force || !state.playingSystemThemeSong.empty() || request.perSystem)
				return 3;
			return 0;
		}

		// AudioManager::findSongs()
		bool findSongs(
		    State& state,
		    EsMusic* music,
		    const std::string& userMusicPath,
		    const std::string& esMusicPath,
		    bool perSystem,
		    bool useCache)
		{
			const EsText system = view(state.systemName);
			const auto find = [&](const std::string& folder)
			{
				return !folder.empty() && es_music_find(music, view(folder), perSystem ? &system : nullptr, useCache);
			};
			return find(state.currentThemeMusicDirectory) || find(userMusicPath) || find(esMusicPath);
		}

		bool randomAllowed(const State& state, bool continueIfPlaying)
		{
			return !(state.currentMusic && continueIfPlaying);
		}

		bool randomRetry(const State& state)
		{
			return state.initialized && !state.currentMusic;
		}

		// AudioManager::playFavorite() without loading the file or playing the mixer
		FavoriteChoice favoriteAction(
		    const State& state,
		    size_t count,
		    bool continueIfPlaying,
		    const std::function<int32_t(int32_t)>& random)
		{
			if (count == 0)
				return { 0, 0 };
			if (state.currentMusic && continueIfPlaying)
				return { 1, 0 };
			return { 2, static_cast<size_t>(random(static_cast<int32_t>(count))) };
		}

		// AudioManager::songStarted()
		void songStarted(State& state, EsMusic* music, const std::string& song, size_t count)
		{
			playSong(state, song);
			es_music_remember(music, view(song), count);
			state.playingSystemThemeSong.clear();
		}

		const std::string& favoriteMusicFolder(const std::string& user, const std::string& es)
		{
			return user.empty() ? es : user;
		}

		// VolumeControl.cpp / VolumeControlPulse.cpp
		int32_t clampVolume(int32_t volume)
		{
			if (volume < 0)
				volume = 0;
			if (volume > 100)
				volume = 100;
			return volume;
		}

		int32_t alsaPercent(int64_t raw, int64_t min, int64_t max)
		{
			int32_t volume = 0;
			raw -= min;
			if (raw > 0)
				volume = static_cast<int32_t>((raw * 100.0) / (max - min) + 0.5);
			return clampVolume(volume);
		}

		int64_t alsaRaw(int32_t volume, int64_t min, int64_t max)
		{
			volume = clampVolume(volume);
			return (static_cast<int64_t>(volume) * (max - min) / 100) + min;
		}

		int32_t pulsePercent(uint32_t raw)
		{
			return static_cast<int32_t>((static_cast<uint64_t>(raw) * 100 + 65536u / 2) / 65536u);
		}

		uint32_t pulseVolume(int32_t volume)
		{
			return static_cast<uint32_t>(volume * (double)65536 / 100);
		}

		int32_t initialPulseVolume(const std::string& value)
		{
			return value.empty() ? 100 : es_text_to_integer(view(value));
		}

		bool mixerControlUsable(bool hasPlaybackVolume, bool isActive)
		{
			return hasPlaybackVolume && isActive;
		}

		std::string settingOverride(const std::string& current, const std::string& setting)
		{
			return setting.empty() ? current : setting;
		}

		// AudioDecoder.cpp
		std::string oldToLower(const std::string& input)
		{
			std::string text = input;
			text.resize(es_text_lower(reinterpret_cast<uint8_t*>(text.data()), text.size()));
			return text;
		}

		std::vector<uint8_t> decoderOrder(const std::string& path)
		{
			const EsText extension = es_path_extension(view(path), true);
			const std::string ext = oldToLower(text(extension));

			const uint8_t MP3 = ES_AUDIO_DECODER_MP3;
			const uint8_t VORBIS = ES_AUDIO_DECODER_VORBIS;
			const uint8_t FLAC = ES_AUDIO_DECODER_FLAC;
			const uint8_t WAV = ES_AUDIO_DECODER_WAV;

			std::vector<uint8_t> order;
			if (ext == ".mp3")
				order.push_back(MP3);
			else if (ext == ".ogg" || ext == ".oga")
				order.push_back(VORBIS);
			else if (ext == ".flac")
				order.push_back(FLAC);
			else if (ext == ".wav")
				order.push_back(WAV);

			// Wrong or missing extension, or the preferred decoder failed: probe every format
			order.push_back(WAV);
			order.push_back(VORBIS);
			order.push_back(FLAC);
			order.push_back(MP3);
			return order;
		}

		// AudioMixer.cpp
		constexpr int MAX_VOICES = 16;

		struct VoiceAdded
		{
			int32_t id = 0;
			bool droppedOldest = false;
		};

		struct Voice
		{
			std::shared_ptr<const std::vector<float>> sample;
			size_t position = 0;
			int32_t id = 0;
		};

		struct Voices
		{
			std::vector<Voice> list;
			int32_t nextId = 1;

			VoiceAdded add(const std::shared_ptr<const std::vector<float>>& sample)
			{
				const bool droppedOldest = list.size() >= MAX_VOICES;
				if (droppedOldest)
					list.erase(list.begin());

				Voice voice;
				voice.sample = sample;
				voice.id = nextId++;
				if (nextId <= 0)
					nextId = 1;

				list.push_back(voice);
				return { voice.id, droppedOldest };
			}

			bool isPlaying(int32_t id) const
			{
				return std::any_of(list.cbegin(), list.cend(), [id](const Voice& voice)
				    { return voice.id == id; });
			}

			// stopVoice(), also telling which places of the list were removed
			uint32_t stop(int32_t id)
			{
				uint32_t removed = 0;
				size_t write = 0;
				for (size_t i = 0; i < list.size(); ++i)
				{
					if (list[i].id == id)
					{
						if (i < 32)
							removed |= 1u << i;
						continue;
					}
					if (write != i)
						list[write] = std::move(list[i]);
					++write;
				}
				list.resize(write);
				return removed;
			}

			void clear()
			{
				list.clear();
			}

			// Mixer::mix() voice loop; returns the bits of the places still playing before compaction
			uint32_t mix(std::vector<float>& out, size_t count)
			{
				out.assign(count, 0.0f);
				uint32_t kept = 0;
				size_t write = 0;
				for (size_t i = 0; i < list.size(); ++i)
				{
					Voice& voice = list[i];
					const std::vector<float>& pcm = *voice.sample;
					const EsSamples sound{ pcm.data(), pcm.size() };
					voice.position = es_sound_add(out.data(), count, sound, voice.position);
					const bool alive = voice.position < pcm.size();
					if (alive)
					{
						if (i < 32)
							kept |= 1u << i;
						if (write != i)
							list[write] = std::move(voice);
						++write;
					}
				}
				list.resize(write);
				return kept;
			}
		};

		struct MusicMixEnd
		{
			bool destroy = false;
			bool finished = false;
		};

		MusicMixEnd musicMixEnd(bool fadedOut, bool decoderDone, int32_t gotFrames, int32_t frames, int32_t available)
		{
			const bool ended = decoderDone && gotFrames < frames && available <= 0;
			return { fadedOut || ended, ended && !fadedOut };
		}
	}   // namespace OldAudio

	//////////////////////////////////////////////////////////////////////////
	// Paired comparison helpers for AudioState

	void checkState(const OldAudio::State& old, const EsAudioState* now, const std::string& label)
	{
		check(es_audio_is_initialized(now) == old.initialized, label + " initialized");
		const float volume = es_audio_music_volume(now);
		check(std::memcmp(&volume, &old.musicVolume, sizeof(float)) == 0, label + " music volume");
		check(es_audio_is_song_playing(now) == old.currentMusic, label + " song playing");
		check(es_audio_song_name_changed(now) == old.songNameChanged, label + " song name changed");
		check(currentSong(now) == old.currentSong, label + " current song");
		check(currentMusicPath(now) == old.currentMusicPath, label + " current music path");
		check(playingThemeSong(now) == old.playingSystemThemeSong, label + " playing theme song");
	}

	struct MusicProbe
	{
		bool chosen = false;
		std::string song;
		size_t count = 0;
	};

	std::vector<int32_t> musicChoices;
	size_t musicChoicePosition = 0;
	size_t musicCountSeen = 0;

	int32_t probeRandom(int32_t count)
	{
		musicCountSeen = static_cast<size_t>(count);
		if (count <= 0)
			return 0;
		int32_t value = 0;
		if (musicChoicePosition < musicChoices.size())
			value = musicChoices[musicChoicePosition];
		++musicChoicePosition;
		return ((value % count) + count) % count;
	}

	MusicProbe probeMusic(EsMusic* music)
	{
		musicChoices.assign({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 });
		musicChoicePosition = 0;
		musicCountSeen = 999999;
		std::string song;
		const bool chosen = es_music_choose(music, probeRandom, &song, append);
		MusicProbe probe;
		probe.chosen = chosen;
		probe.song = song;
		probe.count = musicCountSeen;
		return probe;
	}

	void checkMusicSame(EsMusic* oldMusic, EsMusic* nowMusic, const std::string& label)
	{
		const MusicProbe oldProbe = probeMusic(oldMusic);
		const MusicProbe nowProbe = probeMusic(nowMusic);
		check(oldProbe.chosen == nowProbe.chosen, label + " music chosen");
		check(oldProbe.song == nowProbe.song, label + " music song");
		check(oldProbe.count == nowProbe.count, label + " music count");
	}

	struct PathOps
	{
		std::vector<std::string> log;
	};

	bool testPathExists(const std::string& path)
	{
		return !path.empty() && path.find("missing") == std::string::npos;
	}

	std::string testPathCanonical(const std::string& path)
	{
		if (path == "alias")
			return "/theme/same.ogg";
		if (path.empty() || path == "emptycanon")
			return "";
		if (path[0] == '/')
			return path;
		return "/canon/" + path;
	}

	bool pathExistsCallback(void* context, EsText path)
	{
		PathOps* ops = static_cast<PathOps*>(context);
		const std::string value = text(path);
		ops->log.push_back("exists:" + value);
		return testPathExists(value);
	}

	void pathCanonicalCallback(void* context, EsText path, void* out, EsAppend add)
	{
		PathOps* ops = static_cast<PathOps*>(context);
		const std::string value = text(path);
		ops->log.push_back("canonical:" + value);
		const std::string result = testPathCanonical(value);
		if (!result.empty())
			add(out, reinterpret_cast<const uint8_t*>(result.data()), result.size());
	}

	bool oldExists(const std::string& value, PathOps& ops)
	{
		ops.log.push_back("exists:" + value);
		return testPathExists(value);
	}

	std::string oldCanonical(const std::string& value, PathOps& ops)
	{
		ops.log.push_back("canonical:" + value);
		return testPathCanonical(value);
	}

	std::mt19937_64 oldFavoriteRng;
	std::mt19937_64 newFavoriteRng;
	std::vector<int32_t> oldFavoriteArgs;
	std::vector<int32_t> newFavoriteArgs;

	int32_t oldFavoriteRandom(int32_t count)
	{
		oldFavoriteArgs.push_back(count);
		if (count <= 0)
			return 0;
		return static_cast<int32_t>(oldFavoriteRng() % static_cast<uint64_t>(count));
	}

	int32_t newFavoriteRandom(int32_t count)
	{
		newFavoriteArgs.push_back(count);
		if (count <= 0)
			return 0;
		return static_cast<int32_t>(newFavoriteRng() % static_cast<uint64_t>(count));
	}

	//////////////////////////////////////////////////////////////////////////
	// AudioState tests

	void testAudioStateBasics()
	{
		EsAudioState* state = es_audio_state_new();
		OldAudio::State old;

		checkState(old, state, "initial");

		const std::vector<std::string> pathPool = {
			"",
			"sing",
			"/music/a.ogg",
			"/music/b.mp3",
			"/music/Some Song.flac",
			"/music/caf\xc3\xa9.ogg",
			"/music/bad\xff\xfe.ogg",
			std::string("/music/nul\0name.ogg", 21),
			"/music/a.ogg",
			"/music/A.OGG",
			"/music/noext",
			"/music/.hidden.ogg",
		};

		// play_song, current_song, song_name_changed, reset_song_name_changed
		for (const std::string& path : pathPool)
		{
			OldAudio::playSong(old, path);
			es_audio_play_song(state, view(path));
			checkState(old, state, "play song " + path);
		}
		es_audio_reset_song_name_changed(state);
		old.songNameChanged = false;
		checkState(old, state, "reset song name changed");

		// init's first assignments keep the other fields
		es_audio_reset_for_init(state);
		OldAudio::resetForInit(old);
		checkState(old, state, "reset for init");

		// initialized and music volume
		es_audio_set_initialized(state, true);
		old.initialized = true;
		es_audio_set_music_volume(state, 42.5f);
		old.musicVolume = 42.5f;
		checkState(old, state, "set initialized and volume");
		es_audio_set_music_volume(state, -3.0f);
		old.musicVolume = -3.0f;
		checkState(old, state, "set negative volume");
		es_audio_set_initialized(state, false);
		old.initialized = false;
		checkState(old, state, "clear initialized");

		// update_volume and set_video_playing: every boolean combination
		const int32_t loudestValues[] = { 0, 1, 7, 20, 128, -5 };
		for (int mask = 0; mask < 32; ++mask)
		{
			const bool playing = (mask & 1) != 0;
			const bool background = (mask & 2) != 0;
			const bool lowers = (mask & 4) != 0;
			const bool videoAudio = (mask & 8) != 0;
			const bool initialized = (mask & 16) != 0;

			OldAudio::State oldMask;
			EsAudioState* newMask = es_audio_state_new();
			oldMask.initialized = initialized;
			es_audio_set_initialized(newMask, initialized);
			oldMask.musicVolume = 100.0f;
			es_audio_set_music_volume(newMask, 100.0f);

			OldAudio::setVideoPlaying(oldMask, playing, background, lowers, videoAudio);
			es_audio_set_video_playing(newMask, playing, background, lowers, videoAudio);

			for (int step = 0; step < 3; ++step)
			{
				const int32_t loudest = loudestValues[below(6)];
				const int32_t ms = static_cast<int32_t>(below(50)) - 10;
				const bool oldChanged = OldAudio::updateVolume(oldMask, loudest, ms);
				const bool newChanged = es_audio_update_volume(newMask, loudest, ms);
				check(oldChanged == newChanged, "update volume changed in mask " + std::to_string(mask));
				checkState(oldMask, newMask, "update volume mask " + std::to_string(mask));
			}

			es_audio_state_free(newMask);
		}

		// play_music_plan, music_started, stop_music, music_finished
		for (int initialized = 0; initialized < 2; ++initialized)
		{
			for (int current = 0; current < 2; ++current)
			{
				for (int background = 0; background < 2; ++background)
				{
					OldAudio::State oldFlow;
					EsAudioState* newFlow = es_audio_state_new();
					oldFlow.initialized = initialized;
					es_audio_set_initialized(newFlow, initialized);
					if (current)
					{
						OldAudio::musicStarted(oldFlow, "/old.ogg");
						es_audio_music_started(newFlow, view(std::string("/old.ogg")));
					}

					const OldAudio::PlayPlan oldPlan = OldAudio::playMusicPlan(oldFlow, background);
					const EsPlayMusicPlan newPlan = es_audio_play_music_plan(newFlow, background);
					check(oldPlan.stop == newPlan.stop && oldPlan.play == newPlan.play, "play music plan");
					checkState(oldFlow, newFlow, "after play music plan");

					if (background && initialized)
					{
						OldAudio::musicStarted(oldFlow, "/new.ogg");
						es_audio_music_started(newFlow, view(std::string("/new.ogg")));
						checkState(oldFlow, newFlow, "music started");
					}

					const OldAudio::StopPlan oldStop = OldAudio::stopMusic(oldFlow, background == 0);
					const EsStopMusicPlan newStop = es_audio_stop_music(newFlow, background == 0);
					check(oldStop.action == newStop.action && oldStop.fadeMs == newStop.fadeMs, "stop music plan");
					checkState(oldFlow, newFlow, "after stop music");

					// The initial "none" theme song makes music_finished replay it
					OldAudio::musicStarted(oldFlow, "/next.ogg");
					es_audio_music_started(newFlow, view(std::string("/next.ogg")));
					const uint8_t oldFinished = OldAudio::musicFinished(oldFlow, background != 0);
					const uint8_t newFinished = es_audio_music_finished(newFlow, background != 0);
					check(oldFinished == newFinished, "music finished code");
					checkState(oldFlow, newFlow, "after music finished");

					// Clearing the theme song asks for a random song when background music is on
					{
						EsMusic* oldClearMusic = es_music_new();
						EsMusic* newClearMusic = es_music_new();
						OldAudio::musicStarted(oldFlow, "/again.ogg");
						es_audio_music_started(newFlow, view(std::string("/again.ogg")));
						OldAudio::songStarted(oldFlow, oldClearMusic, "", 0);
						es_audio_song_started(newFlow, newClearMusic, view(std::string()), 0);
						check(playingThemeSong(newFlow).empty(), "cleared theme song");
						const uint8_t oldAgain = OldAudio::musicFinished(oldFlow, background != 0);
						const uint8_t newAgain = es_audio_music_finished(newFlow, background != 0);
						check(oldAgain == newAgain, "music finished empty theme code");
						checkState(oldFlow, newFlow, "after music finished empty theme");
						es_music_free(oldClearMusic);
						es_music_free(newClearMusic);
					}

					es_audio_state_free(newFlow);
				}
			}
		}

		// random_music guards
		for (int current = 0; current < 2; ++current)
		{
			for (int initialized = 0; initialized < 2; ++initialized)
			{
				for (int keep = 0; keep < 2; ++keep)
				{
					OldAudio::State oldGuard;
					EsAudioState* newGuard = es_audio_state_new();
					oldGuard.initialized = initialized;
					es_audio_set_initialized(newGuard, initialized);
					if (current)
					{
						OldAudio::musicStarted(oldGuard, "/x.ogg");
						es_audio_music_started(newGuard, view(std::string("/x.ogg")));
					}
					check(OldAudio::randomAllowed(oldGuard, keep) == es_audio_random_allowed(newGuard, keep), "random allowed");
					check(OldAudio::randomRetry(oldGuard) == es_audio_random_retry(newGuard), "random retry");
					es_audio_state_free(newGuard);
				}
			}
		}

		// favorite_action
		for (int current = 0; current < 2; ++current)
		{
			for (int keep = 0; keep < 2; ++keep)
			{
				for (size_t count : { size_t(0), size_t(1), size_t(2), size_t(7), size_t(100) })
				{
					for (int trial = 0; trial < 3; ++trial)
					{
						OldAudio::State oldFav;
						EsAudioState* newFav = es_audio_state_new();
						if (current)
						{
							OldAudio::musicStarted(oldFav, "/fav.ogg");
							es_audio_music_started(newFav, view(std::string("/fav.ogg")));
						}

						oldFavoriteArgs.clear();
						newFavoriteArgs.clear();
						const uint64_t seed = generator();
						oldFavoriteRng.seed(seed);
						newFavoriteRng.seed(seed);
						const OldAudio::FavoriteChoice oldChoice = OldAudio::favoriteAction(
						    oldFav, count, keep, [](int32_t maximum)
						    { return oldFavoriteRandom(maximum); });
						const EsFavoriteChoice newChoice = es_audio_favorite_action(newFav, count, keep, newFavoriteRandom);
						check(oldChoice.action == newChoice.action, "favorite action");
						check(oldChoice.index == newChoice.index, "favorite index");
						check(oldFavoriteArgs == newFavoriteArgs, "favorite random calls");
						es_audio_state_free(newFav);
					}
				}
			}
		}

		// favorite_folder
		const std::vector<std::string> folderPool = {
			"",
			"/user/music",
			"/es/music",
			"relative",
			"\xff\xfe",
			std::string("a\0b", 3),
		};
		for (const std::string& user : folderPool)
		{
			for (const std::string& es : folderPool)
			{
				check(favoriteFolder(user, es) == OldAudio::favoriteMusicFolder(user, es), "favorite folder");
			}
		}

		es_audio_state_free(state);
	}

	struct TempTree
	{
		std::string root;
		std::string themeDir;
		std::string userDir;
		std::string esDir;
		std::string emptyDir;

		static void makeFile(const std::string& folder, const std::string& name)
		{
			std::filesystem::create_directories(std::filesystem::path(folder));
			std::ofstream file(std::filesystem::path(folder + "/" + name), std::ios::binary);
			file << "x";
		}

		TempTree()
		{
			root = (std::filesystem::temp_directory_path() / ("es-core-audio-parity-" + std::to_string(getpid()))).string();
			themeDir = root + "/theme";
			userDir = root + "/user";
			esDir = root + "/es";
			emptyDir = root + "/empty";
			std::error_code error;
			std::filesystem::remove_all(std::filesystem::path(root), error);
			std::filesystem::create_directories(std::filesystem::path(root));

			makeFile(themeDir, "t_theme.ogg");
			makeFile(themeDir + "/snes", "t_snes.flac");
			makeFile(themeDir + "/.hidden", "t_hidden.ogg");
			makeFile(userDir, "u_user.mp3");
			makeFile(userDir + "/snes", "u_snes.flac");
			makeFile(userDir + "/nes", "u_nes.ogg");
			makeFile(userDir + "/.hidden", "u_hidden.ogg");
			makeFile(userDir, "notes.txt");
			makeFile(userDir + "/bad\xffsys", "u_bad.ogg");
			makeFile(esDir, "e_es.wav");
			makeFile(esDir + "/snes", "e_snes.mp3");
			std::filesystem::create_directories(std::filesystem::path(emptyDir));
		}

		~TempTree()
		{
			std::error_code error;
			std::filesystem::remove_all(std::filesystem::path(root), error);
		}
	};

	void testChoosePlaylist(const TempTree& tree)
	{
		EsAudioState* state = es_audio_state_new();
		OldAudio::State old;
		EsMusic* oldMusic = es_music_new();
		EsMusic* newMusic = es_music_new();

		// Clear the initial "none" theme song through song_started(), as the old code did.
		OldAudio::songStarted(old, oldMusic, "", 0);
		es_audio_song_started(state, newMusic, view(std::string()), 0);
		checkState(old, state, "choose playlist prepared");

		auto compareChoice = [&](bool force, bool themeMusic, bool perSystem,
		                         const std::optional<std::string>& directory,
		                         const std::optional<std::string>& bgsound,
		                         const std::string& label)
		{
			OldAudio::PlaylistRequest request;
			request.force = force;
			request.themeMusic = themeMusic;
			request.perSystem = perSystem;
			request.directoryPath = directory ? &*directory : nullptr;
			request.bgsoundPath = bgsound ? &*bgsound : nullptr;

			PathOps oldOps;
			PathOps newOps;
			const uint8_t oldAction = OldAudio::choosePlaylist(
			    old, request,
			    [&](const std::string& path)
			    { return oldExists(path, oldOps); },
			    [&](const std::string& path)
			    { return oldCanonical(path, oldOps); });

			EsText directoryText = directory ? view(*directory) : EsText{ nullptr, 0 };
			EsText bgsoundText = bgsound ? view(*bgsound) : EsText{ nullptr, 0 };
			const uint8_t newAction = es_audio_choose_playlist(
			    state, force, themeMusic, perSystem,
			    directory ? &directoryText : nullptr,
			    bgsound ? &bgsoundText : nullptr,
			    &newOps, pathExistsCallback, pathCanonicalCallback);

			check(oldAction == newAction, label + " action");
			check(oldOps.log == newOps.log, label + " callbacks");
			checkState(old, state, label);
		};

		// Theme music off: directory and bgsound are ignored
		compareChoice(false, false, false, std::string("/theme"), std::string("/song.ogg"), "theme off with paths");
		compareChoice(false, false, false, std::nullopt, std::nullopt, "theme off no paths");
		compareChoice(true, false, false, std::nullopt, std::nullopt, "theme off forced");
		compareChoice(false, false, true, std::nullopt, std::nullopt, "theme off per system");

		// With the theme song cleared, nothing happens unless forced or per system
		compareChoice(false, true, false, std::nullopt, std::nullopt, "no theme no force");
		compareChoice(true, true, false, std::nullopt, std::nullopt, "no theme force");
		compareChoice(false, true, true, std::nullopt, std::nullopt, "no theme per system");

		// Missing bgsound: exists false, canonical not called, falls through
		compareChoice(false, true, false, std::string("/theme"), std::string("missing.ogg"), "missing bgsound");
		compareChoice(true, true, false, std::string("/theme"), std::string("missing.ogg"), "missing bgsound forced");

		// Existing bgsound with empty canonical result: the empty result only matches a non-empty current path
		// once it differs, and never becomes a theme song
		OldAudio::musicStarted(old, "/something.ogg");
		es_audio_music_started(state, view(std::string("/something.ogg")));
		compareChoice(false, true, false, std::nullopt, std::string("emptycanon"), "empty canonical bgsound");
		compareChoice(true, true, false, std::nullopt, std::string("emptycanon"), "empty canonical bgsound forced");
		OldAudio::stopMusic(old, false);
		es_audio_stop_music(state, false);

		// Existing bgsound canonicalized to a real path -> PlayTheme
		compareChoice(false, true, false, std::nullopt, std::string("bg.ogg"), "play theme");
		check(playingThemeSong(state) == "/canon/bg.ogg", "theme song stored");
		check(playingThemeSong(state) == old.playingSystemThemeSong, "old theme song stored");

		// Same as the current song: same song, theme song left untouched
		OldAudio::musicStarted(old, "/theme/same.ogg");
		es_audio_music_started(state, view(std::string("/theme/same.ogg")));
		compareChoice(false, true, false, std::nullopt, std::string("alias"), "same song alias");
		check(playingThemeSong(state) == "/canon/bg.ogg", "same song keeps old theme song");

		// Same as current path when both are empty (canonical empty)
		OldAudio::State emptyOld;
		EsAudioState* emptyNew = es_audio_state_new();
		OldAudio::songStarted(emptyOld, oldMusic, "", 0);
		es_audio_song_started(emptyNew, newMusic, view(std::string()), 0);
		OldAudio::PlaylistRequest emptyRequest;
		emptyRequest.themeMusic = true;
		std::string emptyPath;
		emptyRequest.bgsoundPath = &emptyPath;
		PathOps emptyOps;
		const uint8_t oldEmpty = OldAudio::choosePlaylist(
		    emptyOld, emptyRequest,
		    [](const std::string&)
		    { return true; },
		    [](const std::string&)
		    { return std::string(); });
		EsText emptyText = view(std::string());
		const uint8_t newEmpty = es_audio_choose_playlist(
		    emptyNew, false, true, false, nullptr, &emptyText, &emptyOps,
		    [](void*, EsText)
		    { return true; },
		    [](void*, EsText, void*, EsAppend) {});
		check(oldEmpty == 1 && newEmpty == 1, "empty canonical matches empty current path");
		checkState(emptyOld, emptyNew, "empty same song");
		es_audio_state_free(emptyNew);

		// A remembered theme song makes a non-forced change ask for a random song
		compareChoice(false, true, false, std::nullopt, std::nullopt, "remembered theme asks random");

		// A playable theme song resets the theme, and then no theme and no force means nothing
		OldAudio::songStarted(old, oldMusic, "", 0);
		es_audio_song_started(state, newMusic, view(std::string()), 0);
		compareChoice(false, true, false, std::nullopt, std::nullopt, "cleared theme none");

		// Directory is stored for the non-per-system theme music, ignored otherwise; check with find_songs()
		check(OldAudio::changePlaylistStart(old, tree.root, true), "old change start");
		es_audio_change_playlist_start(state, view(tree.root), true);
		compareChoice(true, true, false, tree.themeDir, std::nullopt, "set theme directory");
		{
			EsMusic* oldThemeMusic = es_music_new();
			EsMusic* newThemeMusic = es_music_new();
			const bool oldFound = OldAudio::findSongs(old, oldThemeMusic, tree.userDir, tree.esDir, false, false);
			const bool newFound = es_audio_find_songs(state, newThemeMusic, view(tree.userDir), view(tree.esDir), false, false);
			check(oldFound && newFound, "theme directory finds songs");
			checkMusicSame(oldThemeMusic, newThemeMusic, "theme directory songs");
			const MusicProbe probe = probeMusic(newThemeMusic);
			check(probe.song.rfind(tree.themeDir, 0) == 0, "theme directory wins");
			es_music_free(oldThemeMusic);
			es_music_free(newThemeMusic);
		}

		// Per-system does not store the theme directory even if one is given
		check(OldAudio::changePlaylistStart(old, "/next", true), "old change start next");
		es_audio_change_playlist_start(state, view(std::string("/next")), true);
		compareChoice(true, true, true, tree.themeDir, std::nullopt, "per system directory ignored");
		{
			EsMusic* oldThemeMusic = es_music_new();
			EsMusic* newThemeMusic = es_music_new();
			const bool oldFound = OldAudio::findSongs(old, oldThemeMusic, tree.userDir, tree.esDir, false, false);
			const bool newFound = es_audio_find_songs(state, newThemeMusic, view(tree.userDir), view(tree.esDir), false, false);
			check(oldFound && newFound, "per system no theme directory falls to user");
			checkMusicSame(oldThemeMusic, newThemeMusic, "per system no theme directory songs");
			const MusicProbe probe = probeMusic(newThemeMusic);
			check(probe.song.rfind(tree.userDir, 0) == 0, "user wins when theme directory is empty");
			es_music_free(oldThemeMusic);
			es_music_free(newThemeMusic);
		}

		// changePlaylistStart same system without force does nothing
		check(!OldAudio::changePlaylistStart(old, "/next", false), "old same system ignored");
		check(!es_audio_change_playlist_start(state, view(std::string("/next")), false), "same system ignored");
		check(OldAudio::changePlaylistStart(old, "/next", true), "old same system forced");
		check(es_audio_change_playlist_start(state, view(std::string("/next")), true), "same system forced");
		checkState(old, state, "playlist start forced");

		es_music_free(oldMusic);
		es_music_free(newMusic);
		es_audio_state_free(state);
	}

	void testFindSongs(const TempTree& tree)
	{
		EsAudioState* state = es_audio_state_new();
		OldAudio::State old;
		EsMusic* oldMusic = es_music_new();
		EsMusic* newMusic = es_music_new();
		const std::string badSystem = "bad\xffsys";

		auto compareFind = [&](EsMusic* oldTarget, EsMusic* newTarget,
		                       const std::string& user, const std::string& es,
		                       bool perSystem, bool useCache, const std::string& label)
		{
			const bool oldFound = OldAudio::findSongs(old, oldTarget, user, es, perSystem, useCache);
			const bool newFound = es_audio_find_songs(state, newTarget, view(user), view(es), perSystem, useCache);
			check(oldFound == newFound, label + " found");
			checkMusicSame(oldTarget, newTarget, label);
			return newFound;
		};

		// Fresh state, no theme directory, no audio in the requested places
		es_audio_state_free(state);
		state = es_audio_state_new();
		old = OldAudio::State();
		{
			OldAudio::songStarted(old, oldMusic, "", 0);
			es_audio_song_started(state, newMusic, view(std::string()), 0);
		}

		{
			EsMusic* oldTarget = es_music_new();
			EsMusic* newTarget = es_music_new();
			check(!compareFind(oldTarget, newTarget, "", "", false, false, "all empty"), "all empty false");
			check(!compareFind(oldTarget, newTarget, tree.emptyDir, tree.emptyDir, false, false, "empty folders"), "empty folders false");
			es_music_free(oldTarget);
			es_music_free(newTarget);
		}

		// User before ES; hidden files and non-audio files ignored
		{
			EsMusic* oldTarget = es_music_new();
			EsMusic* newTarget = es_music_new();
			check(compareFind(oldTarget, newTarget, tree.userDir, tree.esDir, false, false, "user first"), "user found");
			const MusicProbe probe = probeMusic(newTarget);
			check(probe.count == 4, "user has four audio files");
			check(probe.song.rfind(tree.userDir, 0) == 0, "chosen from user");
			check(probe.song.find(".hidden") == std::string::npos, "hidden ignored");
			check(probe.song.find(".txt") == std::string::npos, "non audio ignored");
			es_music_free(oldTarget);
			es_music_free(newTarget);
		}

		// ES when user has no songs or is empty/missing
		for (const std::string& user : { std::string(""), tree.emptyDir, tree.root + "/missing" })
		{
			EsMusic* oldTarget = es_music_new();
			EsMusic* newTarget = es_music_new();
			check(compareFind(oldTarget, newTarget, user, tree.esDir, false, false, "es fallback"), "es fallback found");
			const MusicProbe probe = probeMusic(newTarget);
			check(probe.count == 2, "es has two audio files");
			check(probe.song.rfind(tree.esDir, 0) == 0, "chosen from es");
			es_music_free(oldTarget);
			es_music_free(newTarget);
		}

		// Theme directory first, then user, then ES
		check(OldAudio::changePlaylistStart(old, "snes", true), "old theme start");
		check(es_audio_change_playlist_start(state, view(std::string("snes")), true), "theme start");
		{
			PathOps oldOps;
			PathOps newOps;
			const std::string theme = tree.themeDir;
			OldAudio::PlaylistRequest request;
			request.force = true;
			request.themeMusic = true;
			request.directoryPath = &theme;
			OldAudio::choosePlaylist(
			    old, request,
			    [&](const std::string& p)
			    { return oldExists(p, oldOps); },
			    [&](const std::string& p)
			    { return oldCanonical(p, oldOps); });
			const EsText themeText = view(theme);
			es_audio_choose_playlist(state, true, true, false, &themeText, nullptr, &newOps,
			    pathExistsCallback, pathCanonicalCallback);
		}
		for (bool perSystem : { false, true })
		{
			for (bool useCache : { false, true })
			{
				EsMusic* oldTarget = es_music_new();
				EsMusic* newTarget = es_music_new();
				const std::string label = "theme find per=" + std::to_string(perSystem) + " cache=" + std::to_string(useCache);
				check(compareFind(oldTarget, newTarget, tree.userDir, tree.esDir, perSystem, useCache, label), label + " found");
				const MusicProbe probe = probeMusic(newTarget);
				check(probe.count == 2, label + " theme count");
				check(probe.song.rfind(tree.themeDir, 0) == 0, label + " from theme");
				es_music_free(oldTarget);
				es_music_free(newTarget);
			}
		}

		// Per-system filters folders except the root files
		check(OldAudio::changePlaylistStart(old, "snes", true), "old system snes");
		check(es_audio_change_playlist_start(state, view(std::string("snes")), true), "system snes");
		{
			// clear the theme directory
			OldAudio::PlaylistRequest request;
			request.themeMusic = true;
			request.perSystem = true;
			const std::string theme = tree.themeDir;
			request.directoryPath = &theme;
			PathOps oldOps;
			OldAudio::choosePlaylist(
			    old, request,
			    [&](const std::string& p)
			    { return oldExists(p, oldOps); },
			    [&](const std::string& p)
			    { return oldCanonical(p, oldOps); });
			const EsText themeText = view(theme);
			PathOps newOps;
			es_audio_choose_playlist(state, false, true, true, &themeText, nullptr, &newOps,
			    pathExistsCallback, pathCanonicalCallback);
		}
		{
			EsMusic* oldTarget = es_music_new();
			EsMusic* newTarget = es_music_new();
			check(compareFind(oldTarget, newTarget, tree.userDir, tree.esDir, true, false, "per system snes"), "snes found");
			const MusicProbe probe = probeMusic(newTarget);
			check(probe.count == 2, "snes count includes root and snes folder");
			es_music_free(oldTarget);
			es_music_free(newTarget);
		}

		check(OldAudio::changePlaylistStart(old, "nes", false), "old system nes");
		check(es_audio_change_playlist_start(state, view(std::string("nes")), false), "system nes");
		{
			// changePlaylistStart(force=false) with a new system clears the theme directory
			EsMusic* oldTarget = es_music_new();
			EsMusic* newTarget = es_music_new();
			check(compareFind(oldTarget, newTarget, tree.userDir, tree.esDir, true, false, "per system nes"), "nes found");
			const MusicProbe probe = probeMusic(newTarget);
			check(probe.count == 2, "nes count includes root and nes folder");
			es_music_free(oldTarget);
			es_music_free(newTarget);
		}

		// A system folder whose name is not UTF-8
		check(OldAudio::changePlaylistStart(old, badSystem, true), "old system bytes");
		check(es_audio_change_playlist_start(state, view(badSystem), true), "system bytes");
		{
			EsMusic* oldTarget = es_music_new();
			EsMusic* newTarget = es_music_new();
			check(compareFind(oldTarget, newTarget, tree.userDir, tree.esDir, true, false, "per system bad bytes"), "bad bytes found");
			const MusicProbe probe = probeMusic(newTarget);
			check(probe.count == 2, "bad bytes count includes user root and bad folder");
			check(probe.song.find(std::string("bad\xffsys")) != std::string::npos || probe.song.rfind(tree.userDir + "/u_user.mp3", 0) == 0,
			    "bad system song");
			es_music_free(oldTarget);
			es_music_free(newTarget);
		}

		// find_songs leaves the previous songs when every folder is empty
		{
			check(OldAudio::changePlaylistStart(old, "other", true), "old system other");
			check(es_audio_change_playlist_start(state, view(std::string("other")), true), "system other");
			EsMusic* oldTarget = es_music_new();
			EsMusic* newTarget = es_music_new();
			check(compareFind(oldTarget, newTarget, tree.esDir, "", false, false, "other es"), "other es found");
			const bool oldAgain = OldAudio::findSongs(old, oldTarget, "", "", false, false);
			const bool newAgain = es_audio_find_songs(state, newTarget, view(std::string()), view(std::string()), false, false);
			check(!oldAgain && !newAgain, "empty folders return false");
			checkMusicSame(oldTarget, newTarget, "previous songs kept");
			es_music_free(oldTarget);
			es_music_free(newTarget);
		}

		es_music_free(oldMusic);
		es_music_free(newMusic);
		es_audio_state_free(state);
	}

	void testSongStarted(const TempTree& tree)
	{
		EsAudioState* state = es_audio_state_new();
		OldAudio::State old;
		EsMusic* oldMusic = es_music_new();
		EsMusic* newMusic = es_music_new();

		OldAudio::changePlaylistStart(old, "all", true);
		es_audio_change_playlist_start(state, view(std::string("all")), true);
		check(OldAudio::findSongs(old, oldMusic, tree.userDir, tree.esDir, false, false), "old setup songs");
		check(es_audio_find_songs(state, newMusic, view(tree.userDir), view(tree.esDir), false, false), "setup songs");
		checkMusicSame(oldMusic, newMusic, "setup");

		const std::string userSong = tree.userDir + "/u_user.mp3";
		const std::vector<std::string> songs = {
			userSong,
			userSong,
			tree.esDir + "/e_es.wav",
			"",
			"/music/bad\xff.ogg",
			"/music/a.ogg",
		};
		for (size_t count : { size_t(0), size_t(1), size_t(2), size_t(3), size_t(5), size_t(20) })
		{
			for (const std::string& song : songs)
			{
				OldAudio::songStarted(old, oldMusic, song, count);
				es_audio_song_started(state, newMusic, view(song), count);
				checkState(old, state, "song started " + song);
				check(playingThemeSong(state).empty(), "song started clears theme");
				checkMusicSame(oldMusic, newMusic, "song started memory " + song);
			}
		}

		// Remembering converts count 0 to the number of songs that were found, as es_music_remember did.
		{
			EsAudioState* freshNewState = es_audio_state_new();
			OldAudio::State freshOld;
			EsMusic* oldFresh = es_music_new();
			EsMusic* newFresh = es_music_new();
			check(OldAudio::findSongs(freshOld, oldFresh, tree.userDir, "", false, false), "fresh old find");
			check(es_audio_find_songs(freshNewState, newFresh, view(tree.userDir), view(std::string()), false, false), "fresh new find");
			checkMusicSame(oldFresh, newFresh, "fresh find");

			const std::string remembered = probeMusic(newFresh).song;
			OldAudio::songStarted(freshOld, oldFresh, remembered, 0);
			es_audio_song_started(freshNewState, newFresh, view(remembered), 0);
			checkState(freshOld, freshNewState, "remember count zero state");

			musicChoices.assign({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 });
			musicChoicePosition = 0;
			std::string oldSong;
			es_music_choose(oldFresh, probeRandom, &oldSong, append);
			musicChoices.assign({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 });
			musicChoicePosition = 0;
			std::string newSong;
			es_music_choose(newFresh, probeRandom, &newSong, append);
			check(oldSong == newSong, "remember count 0 parity");
			check(!oldSong.empty() && oldSong != remembered, "remember count 0 skips the previous song");

			es_audio_state_free(freshNewState);
			es_music_free(oldFresh);
			es_music_free(newFresh);
		}

		es_music_free(oldMusic);
		es_music_free(newMusic);
		es_audio_state_free(state);
	}

	void testRandomAudioState(const TempTree& tree)
	{
		EsAudioState* state = es_audio_state_new();
		OldAudio::State old;
		EsMusic* oldMusic = es_music_new();
		EsMusic* newMusic = es_music_new();

		const std::vector<std::string> paths = {
			"",
			"sing",
			"/music/a.ogg",
			"/music/Some Song.mp3",
			"/music/caf\xc3\xa9.flac",
			"/music/bad\xff\xfe.ogg",
			std::string("/music/nul\0name.ogg", 21),
			tree.userDir,
			tree.themeDir,
			tree.emptyDir,
			"/theme/same.ogg",
			"alias",
			"bg.ogg",
			std::string("missing", 7),
		};
		const auto pickPath = [&]()
		{ return paths[below(paths.size())]; };
		const std::vector<std::string> systemPool = {
			"",
			"snes",
			"nes",
			"bad\xffsys",
			"other",
			"snes",
		};
		const std::vector<std::string> userPool = {
			"",
			tree.userDir,
			tree.emptyDir,
			tree.root + "/missing",
			"missing",
		};
		const std::vector<std::string> esPool = {
			"",
			tree.esDir,
			tree.emptyDir,
			tree.root + "/missing",
			"missing",
		};

		int operationCounts[16] = {};

		for (int step = 0; step < 12000; ++step)
		{
			const int operation = static_cast<int>(below(16));
			++operationCounts[operation];
			const std::string label = "random audio step " + std::to_string(step);
			PathOps oldOps;
			PathOps newOps;

			switch (operation)
			{
			case 0:
			{
				const bool value = yes();
				OldAudio::resetForInit(old);
				es_audio_reset_for_init(state);
				break;
			}
			case 1:
			{
				const bool value = yes();
				old.initialized = value;
				es_audio_set_initialized(state, value);
				break;
			}
			case 2:
			{
				float value = 0.0f;
				switch (below(8))
				{
				case 0:
					value = 0.0f;
					break;
				case 1:
					value = 128.0f;
					break;
				case 2:
					value = 1.0f;
					break;
				case 3:
					value = -5.0f;
					break;
				case 4:
					value = 255.0f;
					break;
				default:
					value = static_cast<float>(below(4096)) / 16.0f;
					break;
				}
				old.musicVolume = value;
				es_audio_set_music_volume(state, value);
				break;
			}
			case 3:
			{
				const int32_t loudest = static_cast<int32_t>(below(300)) - 40;
				const int32_t milliseconds = static_cast<int32_t>(below(1200)) - 100;
				const bool oldChanged = OldAudio::updateVolume(old, loudest, milliseconds);
				const bool newChanged = es_audio_update_volume(state, loudest, milliseconds);
				check(oldChanged == newChanged, label + " update changed");
				break;
			}
			case 4:
			{
				const bool playing = yes();
				const bool background = yes();
				const bool lowers = yes();
				const bool audio = yes();
				OldAudio::setVideoPlaying(old, playing, background, lowers, audio);
				es_audio_set_video_playing(state, playing, background, lowers, audio);
				break;
			}
			case 5:
			{
				const std::string path = pickPath();
				OldAudio::playSong(old, path);
				es_audio_play_song(state, view(path));
				break;
			}
			case 6:
				old.songNameChanged = false;
				es_audio_reset_song_name_changed(state);
				break;
			case 7:
			{
				const bool fade = yes();
				const OldAudio::StopPlan oldPlan = OldAudio::stopMusic(old, fade);
				const EsStopMusicPlan newPlan = es_audio_stop_music(state, fade);
				check(oldPlan.action == newPlan.action && oldPlan.fadeMs == newPlan.fadeMs, label + " stop plan");
				break;
			}
			case 8:
			{
				const bool background = yes();
				const OldAudio::PlayPlan oldPlan = OldAudio::playMusicPlan(old, background);
				const EsPlayMusicPlan newPlan = es_audio_play_music_plan(state, background);
				check(oldPlan.stop == newPlan.stop && oldPlan.play == newPlan.play, label + " play plan");
				if (newPlan.play && yes())
				{
					const std::string path = pickPath();
					OldAudio::musicStarted(old, path);
					es_audio_music_started(state, view(path));
				}
				break;
			}
			case 9:
			{
				const bool background = yes();
				const uint8_t oldCode = OldAudio::musicFinished(old, background);
				const uint8_t newCode = es_audio_music_finished(state, background);
				check(oldCode == newCode, label + " music finished");
				if (yes())
				{
					const std::string path = pickPath();
					OldAudio::musicStarted(old, path);
					es_audio_music_started(state, view(path));
				}
				break;
			}
			case 10:
			{
				const std::string system = pickPath();
				const bool force = yes();
				const bool oldChanged = OldAudio::changePlaylistStart(old, system, force);
				const bool newChanged = es_audio_change_playlist_start(state, view(system), force);
				check(oldChanged == newChanged, label + " playlist start");
				if (oldChanged && newChanged)
				{
					OldAudio::PlaylistRequest request;
					request.force = yes();
					request.themeMusic = yes();
					request.perSystem = yes();
					const std::optional<std::string> directory = yes() ? std::optional<std::string>(pickPath()) : std::nullopt;
					const std::optional<std::string> bgsound = yes() ? std::optional<std::string>(pickPath()) : std::nullopt;
					request.directoryPath = directory ? &*directory : nullptr;
					request.bgsoundPath = bgsound ? &*bgsound : nullptr;
					const uint8_t oldAction = OldAudio::choosePlaylist(
					    old, request,
					    [&](const std::string& path)
					    { return oldExists(path, oldOps); },
					    [&](const std::string& path)
					    { return oldCanonical(path, oldOps); });
					EsText directoryText = directory ? view(*directory) : EsText{ nullptr, 0 };
					EsText bgsoundText = bgsound ? view(*bgsound) : EsText{ nullptr, 0 };
					const uint8_t newAction = es_audio_choose_playlist(
					    state, request.force, request.themeMusic, request.perSystem,
					    directory ? &directoryText : nullptr,
					    bgsound ? &bgsoundText : nullptr,
					    &newOps, pathExistsCallback, pathCanonicalCallback);
					check(oldAction == newAction, label + " playlist action");
					check(oldOps.log == newOps.log, label + " playlist callbacks");
				}
				break;
			}
			case 11:
			{
				// collect some songs in both music objects, then compare their answers
				const std::string user = userPool[below(userPool.size())];
				const std::string es = esPool[below(esPool.size())];
				const bool perSystem = yes();
				const bool useCache = yes();
				const bool oldFound = OldAudio::findSongs(old, oldMusic, user, es, perSystem, useCache);
				const bool newFound = es_audio_find_songs(state, newMusic, view(user), view(es), perSystem, useCache);
				check(oldFound == newFound, label + " find songs");
				checkMusicSame(oldMusic, newMusic, label + " find songs music");
				break;
			}
			case 12:
			{
				const std::string song = pickPath();
				static const size_t COUNTS[] = { 0, 1, 2, 3, 5, 10, 50 };
				const size_t count = COUNTS[below(sizeof(COUNTS) / sizeof(COUNTS[0]))];
				OldAudio::songStarted(old, oldMusic, song, count);
				es_audio_song_started(state, newMusic, view(song), count);
				checkMusicSame(oldMusic, newMusic, label + " song started music");
				break;
			}
			case 13:
			{
				const size_t count = below(12) == 0 ? 0 : 1 + below(10);
				const bool keep = yes();
				const uint64_t seed = generator();
				oldFavoriteArgs.clear();
				newFavoriteArgs.clear();
				oldFavoriteRng.seed(seed);
				newFavoriteRng.seed(seed);
				const OldAudio::FavoriteChoice oldChoice = OldAudio::favoriteAction(
				    old, count, keep, [](int32_t maximum)
				    { return oldFavoriteRandom(maximum); });
				const EsFavoriteChoice newChoice = es_audio_favorite_action(state, count, keep, newFavoriteRandom);
				check(oldChoice.action == newChoice.action && oldChoice.index == newChoice.index, label + " favorite");
				check(oldFavoriteArgs == newFavoriteArgs, label + " favorite callback");
				break;
			}
			case 14:
			{
				const std::string user = pickPath();
				const std::string es = pickPath();
				check(favoriteFolder(user, es) == OldAudio::favoriteMusicFolder(user, es), label + " favorite folder");
				break;
			}
			default:
			{
				// random music chooses/remembers must also stay synchronized
				checkMusicSame(oldMusic, newMusic, label + " music sync");
				break;
			}
			}

			checkState(old, state, label);
		}

		for (int i = 0; i < 16; ++i)
			check(operationCounts[i] > 0, "random audio operation " + std::to_string(i) + " used");

		es_music_free(oldMusic);
		es_music_free(newMusic);
		es_audio_state_free(state);
	}

	//////////////////////////////////////////////////////////////////////////
	// Mixer voices

	void keepSamplesByMask(std::vector<std::shared_ptr<const std::vector<float>>>& samples, uint32_t mask)
	{
		std::vector<std::shared_ptr<const std::vector<float>>> kept;
		for (size_t i = 0; i < samples.size(); ++i)
			if (i < 32 && (mask & (1u << i)) != 0)
				kept.push_back(std::move(samples[i]));
		samples = std::move(kept);
	}

	std::shared_ptr<const std::vector<float>> makeSample(size_t count)
	{
		auto sample = std::make_shared<std::vector<float>>(count);
		for (float& value : *sample)
			value = static_cast<float>(static_cast<int32_t>(below(30000)) - 15000) / 10000.0f;
		return sample;
	}

	void testVoices(const TempTree& tree)
	{
		(void)tree;
		EsVoices* now = es_audio_voices_new();
		OldAudio::Voices old;
		std::vector<std::shared_ptr<const std::vector<float>>> nowSamples;

		// Basic add, max voices, stop, clear
		std::vector<int32_t> ids;
		for (int i = 0; i < OldAudio::MAX_VOICES; ++i)
		{
			auto sample = makeSample(4);
			const OldAudio::VoiceAdded oldAdded = old.add(sample);
			const EsVoiceAdded newAdded = es_audio_voice_add(now);
			check(oldAdded.id == newAdded.id, "voice add id");
			check(oldAdded.droppedOldest == newAdded.droppedOldest, "voice add dropped");
			check(!newAdded.droppedOldest, "voice add no drop yet");
			nowSamples.push_back(sample);
			ids.push_back(newAdded.id);
			check(es_audio_voice_is_playing(now, newAdded.id), "voice playing after add");
		}
		{
			auto sample = makeSample(4);
			const OldAudio::VoiceAdded oldAdded = old.add(sample);
			const EsVoiceAdded newAdded = es_audio_voice_add(now);
			check(oldAdded.id == newAdded.id && newAdded.id == 17, "voice 17 id");
			check(oldAdded.droppedOldest && newAdded.droppedOldest, "voice 17 drops oldest");
			nowSamples.erase(nowSamples.begin());
			nowSamples.push_back(sample);
			check(!es_audio_voice_is_playing(now, 1), "oldest dropped");
			check(es_audio_voice_is_playing(now, 17), "newest present");
		}

		const uint32_t removed = old.stop(ids[1]);
		const uint32_t newRemoved = es_audio_voice_stop(now, ids[1]);
		check(removed == newRemoved && newRemoved == (1u << 0), "voice stop mask");
		keepSamplesByMask(nowSamples, ~newRemoved);
		check(!es_audio_voice_is_playing(now, ids[1]), "stopped voice absent");
		check(es_audio_voice_stop(now, ids[1]) == 0, "stopping absent voice removes nothing");
		check(es_audio_voice_stop(now, -1) == 0, "stop negative id");

		old.clear();
		es_audio_voices_clear(now);
		nowSamples.clear();
		check(!es_audio_voice_is_playing(now, 17), "clear removes voices");
		{
			auto sample = makeSample(4);
			const OldAudio::VoiceAdded oldAdded = old.add(sample);
			const EsVoiceAdded newAdded = es_audio_voice_add(now);
			check(oldAdded.id == 18 && newAdded.id == 18, "next id kept after clear");
			nowSamples.push_back(sample);
		}
		es_audio_voices_free(now);

		// Random voice operations with samples and mixes
		now = es_audio_voices_new();
		old = OldAudio::Voices();
		nowSamples.clear();
		std::vector<int32_t> knownIds;
		int32_t nextKnown = 1;

		for (int step = 0; step < 6000; ++step)
		{
			const std::string label = "voices step " + std::to_string(step);
			const int operation = static_cast<int>(below(100));
			if (operation < 38)
			{
				auto sample = makeSample(below(5) == 0 ? 0 : below(200));
				const OldAudio::VoiceAdded oldAdded = old.add(sample);
				const EsVoiceAdded newAdded = es_audio_voice_add(now);
				check(oldAdded.id == newAdded.id, label + " add id");
				check(oldAdded.droppedOldest == newAdded.droppedOldest, label + " add dropped");
				knownIds.push_back(newAdded.id);
				nextKnown = newAdded.id + 1;
				if (newAdded.droppedOldest && !nowSamples.empty())
					nowSamples.erase(nowSamples.begin());
				nowSamples.push_back(sample);
				check(es_audio_voice_is_playing(now, newAdded.id), label + " added playing");
			}
			else if (operation < 60)
			{
				int32_t id = 0;
				if (!knownIds.empty() && below(4) != 0)
					id = knownIds[below(knownIds.size())];
				else
					id = static_cast<int32_t>(below(static_cast<size_t>(nextKnown + 20))) - 5;
				const uint32_t oldMask = old.stop(id);
				const uint32_t newMask = es_audio_voice_stop(now, id);
				check(oldMask == newMask, label + " stop mask");
				if (newMask != 0)
					keepSamplesByMask(nowSamples, ~newMask);
				check(!es_audio_voice_is_playing(now, id), label + " stopped not playing");
			}
			else if (operation < 63)
			{
				old.clear();
				es_audio_voices_clear(now);
				nowSamples.clear();
				check(!es_audio_voice_is_playing(now, nextKnown), label + " clear absent");
			}
			else
			{
				const size_t count = below(6) == 0 ? 0 : (below(4) == 0 ? 1 : 2 * (1 + below(100)));
				std::vector<float> oldOut;
				std::vector<float> newOut(count, 0.0f);
				const uint32_t oldMask = old.mix(oldOut, count);
				std::vector<EsSamples> sounds;
				sounds.reserve(nowSamples.size());
				for (const auto& sample : nowSamples)
					sounds.push_back({ sample->data(), sample->size() });
				const EsSamplesList list{ sounds.data(), sounds.size() };
				const uint32_t newMask = es_audio_voices_mix(now, newOut.data(), count, list);
				check(oldMask == newMask, label + " mix mask");
				check(oldOut.size() == newOut.size() && std::memcmp(oldOut.data(), newOut.data(), count * sizeof(float)) == 0,
				    label + " mix samples");
				keepSamplesByMask(nowSamples, newMask);
			}

			if (step % 37 == 0)
			{
				for (int32_t id : knownIds)
					check(es_audio_voice_is_playing(now, id) == old.isPlaying(id), label + " playing id " + std::to_string(id));
				for (int32_t id : { -10, -1, 0, nextKnown, nextKnown + 100 })
					check(es_audio_voice_is_playing(now, id) == old.isPlaying(id), label + " absent id " + std::to_string(id));
			}
		}

		es_audio_voices_free(now);
		es_audio_voices_free(nullptr);
	}

	void testMusicMixEnd()
	{
		const int32_t frameValues[] = { -5, 0, 1, 2, 5, 10, 1024 };
		const int32_t availableValues[] = { -10, 0, 1, 2 };
		for (bool faded : { false, true })
		{
			for (bool done : { false, true })
			{
				for (int32_t got : frameValues)
				{
					for (int32_t frames : frameValues)
					{
						for (int32_t available : availableValues)
						{
							const OldAudio::MusicMixEnd oldEnd = OldAudio::musicMixEnd(faded, done, got, frames, available);
							const EsMusicMixEnd newEnd = es_audio_music_mix_end(faded, done, got, frames, available);
							check(oldEnd.destroy == newEnd.destroy && oldEnd.finished == newEnd.finished, "music mix end");
						}
					}
				}
			}
		}
	}

	//////////////////////////////////////////////////////////////////////////
	// Decoders and volumes

	void testDecoders()
	{
		const std::vector<std::string> paths = {
			"",
			"a.mp3",
			"a.MP3",
			"a.Mp3",
			"a.ogg",
			"a.OGG",
			"a.oga",
			"a.OGG",
			"a.flac",
			"a.FLAC",
			"a.wav",
			"a.WAV",
			"a.txt",
			"a",
			"noext",
			"dir.mp3/file",
			"dir.withdot/file",
			"dir.withdot/file.ogg",
			".mp3",
			".ogg",
			".trash",
			"a.b.c.MP3",
			"caf\xc3\xa9.ogg",
			"bad\xff\xfe.MP3",
			std::string("nul\0.mp3", 8),
			"a.ogg ",
			"a.ogg/",
			"a.MP3x",
			"a..ogg",
			"\\a\\b.MP3",
		};

		for (const std::string& path : paths)
		{
			const std::vector<uint8_t> expected = OldAudio::decoderOrder(path);
			for (size_t capacity = 0; capacity <= expected.size() + 1; ++capacity)
			{
				uint8_t out[8];
				std::memset(out, 0xEE, sizeof(out));
				const size_t written = es_audio_decoder_order(view(path), out, capacity);
				check(written == std::min(expected.size(), capacity), "decoder order count " + path);
				for (size_t i = 0; i < written && i < sizeof(out); ++i)
					check(out[i] == expected[i], "decoder order value " + path + " " + std::to_string(i));
				for (size_t i = written; i < sizeof(out); ++i)
					check(out[i] == 0xEE, "decoder order untouched " + path + " " + std::to_string(i));
			}
		}

		// random paths with extensions and odd bytes
		const std::vector<std::string> pieces = {
			"",
			"a",
			"/",
			"\\",
			".",
			"..",
			"mp3",
			"MP3",
			"ogg",
			"oga",
			"flac",
			"wav",
			"txt",
			"\xc3\xa9",
			"\xff",
			" ",
			"\0",
		};
		for (int i = 0; i < 3000; ++i)
		{
			std::string path;
			const size_t length = below(8);
			for (size_t part = 0; part < length; ++part)
				path += pieces[below(pieces.size())];
			const std::vector<uint8_t> expected = OldAudio::decoderOrder(path);
			uint8_t out[8] = {};
			const size_t capacity = below(6);
			const size_t written = es_audio_decoder_order(view(path), out, capacity);
			check(written == std::min(expected.size(), capacity), "random decoder count");
			for (size_t j = 0; j < written; ++j)
				check(out[j] == expected[j], "random decoder value");
		}
	}

	void testVolumes()
	{
		for (int volume = -1000; volume <= 1000; ++volume)
			check(es_audio_clamp_volume(volume) == OldAudio::clampVolume(volume), "clamp volume range");
		for (int32_t volume : { std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() })
			check(es_audio_clamp_volume(volume) == OldAudio::clampVolume(volume), "clamp volume extreme");
		for (int i = 0; i < 2000; ++i)
		{
			const int32_t volume = static_cast<int32_t>(generator());
			check(es_audio_clamp_volume(volume) == OldAudio::clampVolume(volume), "clamp volume random");
		}

		// ALSA percent
		const int64_t percentKnown[][3] = {
			{ 0, 0, 100 },
			{ -5, 0, 100 },
			{ 1, 0, 3 },
			{ 2, 0, 3 },
			{ 50, 0, 100 },
			{ 101, 0, 100 },
			{ 0, -10, 10 },
			{ 10, -10, 10 },
			{ 11, -10, 10 },
		};
		for (const auto& entry : percentKnown)
			check(es_audio_alsa_percent(entry[0], entry[1], entry[2]) == OldAudio::alsaPercent(entry[0], entry[1], entry[2]),
			    "alsa percent known");
		for (int i = 0; i < 20000; ++i)
		{
			const int64_t min = static_cast<int64_t>(static_cast<int32_t>(below(2000000001))) - 1000000000;
			const int64_t range = 1 + static_cast<int64_t>(below(1000000000));
			const int64_t max = min + range;
			const int64_t raw = min - range + static_cast<int64_t>(below(static_cast<size_t>(3 * range + 1)));
			check(es_audio_alsa_percent(raw, min, max) == OldAudio::alsaPercent(raw, min, max), "alsa percent random");
		}

		// ALSA raw
		for (int volume = -120; volume <= 220; ++volume)
		{
			for (const auto& range : std::vector<std::pair<int64_t, int64_t>>{
			         { 0, 100 }, { -10, 10 }, { 0, 64 }, { -1000, 12345 }, { 17, 19 } })
			{
				check(es_audio_alsa_raw(volume, range.first, range.second) == OldAudio::alsaRaw(volume, range.first, range.second),
				    "alsa raw range");
			}
		}
		for (int i = 0; i < 10000; ++i)
		{
			const int32_t volume = static_cast<int32_t>(below(300)) - 100;
			const int64_t min = static_cast<int64_t>(static_cast<int32_t>(below(2000000001))) - 1000000000;
			const int64_t range = 1 + static_cast<int64_t>(below(1000000000));
			const int64_t max = min + range;
			check(es_audio_alsa_raw(volume, min, max) == OldAudio::alsaRaw(volume, min, max), "alsa raw random");
		}

		// PulseAudio percent
		for (uint32_t raw : { 0u, 1u, 327u, 328u, 32767u, 32768u, 65535u, 65536u, 65537u,
		         131072u, 0x7fffffffu, 0x80000000u, 0xffffffffu })
			check(es_audio_pulse_percent(raw) == OldAudio::pulsePercent(raw), "pulse percent known");
		for (int i = 0; i < 20000; ++i)
		{
			const uint32_t raw = static_cast<uint32_t>(generator());
			check(es_audio_pulse_percent(raw) == OldAudio::pulsePercent(raw), "pulse percent random");
		}

		// PulseAudio volume (the old code clamps the volume to 0..100 before this conversion)
		for (int volume = 0; volume <= 1000; ++volume)
			check(es_audio_pulse_volume(volume) == OldAudio::pulseVolume(volume), "pulse volume range");

		// Initial PulseAudio volume
		const std::vector<std::string> pulseValues = {
			"",
			"0",
			"1",
			"7",
			"42",
			"100",
			"  42",
			"42abc",
			"42.9",
			"-5",
			"+7",
			"\t5",
			"5\n",
			"0x10",
			"1e3",
			"  -12x",
			"9999999999",
			"2147483647",
			"2147483648",
			"-2147483648",
			"-2147483649",
			"abc",
			"\xff",
			std::string("12\0 34", 6),
		};
		for (const std::string& value : pulseValues)
			check(es_audio_initial_pulse_volume(view(value)) == OldAudio::initialPulseVolume(value), "initial pulse volume");
		const std::string digits = "0123456789 +-.\t\n\rabcxyz\xff";
		for (int i = 0; i < 5000; ++i)
		{
			std::string value;
			const size_t length = below(12);
			for (size_t j = 0; j < length; ++j)
				value += digits[below(digits.size())];
			check(es_audio_initial_pulse_volume(view(value)) == OldAudio::initialPulseVolume(value), "initial pulse volume random");
		}

		// Mixer control and setting override
		for (bool has : { false, true })
			for (bool active : { false, true })
				check(es_audio_mixer_control_usable(has, active) == OldAudio::mixerControlUsable(has, active), "mixer control");

		const std::vector<std::string> overrideValues = {
			"",
			"Master",
			"PCM",
			" ",
			"caf\xc3\xa9",
			"bad\xff\xfe",
			std::string("a\0b", 3),
		};
		for (const std::string& current : overrideValues)
			for (const std::string& setting : overrideValues)
				check(settingOverride(current, setting) == OldAudio::settingOverride(current, setting), "setting override");
	}

	//////////////////////////////////////////////////////////////////////////
	// SoundState

	struct SoundExistsProbe
	{
		std::vector<std::string> seen;
		bool result = true;
	};

	bool soundExistsProbeCallback(void* context, EsText path)
	{
		SoundExistsProbe* probe = static_cast<SoundExistsProbe*>(context);
		probe->seen.push_back(text(path));
		return probe->result;
	}

	struct VoicePlayingProbe
	{
		std::vector<int32_t> seen;
		bool result = true;
	};

	bool voicePlayingProbeCallback(void* context, int32_t channel)
	{
		VoicePlayingProbe* probe = static_cast<VoicePlayingProbe*>(context);
		probe->seen.push_back(channel);
		return probe->result;
	}

	void testSoundState()
	{
		EsSoundState* sound = es_audio_sound_new();
		check(soundPath(sound).empty(), "sound initial path");
		check(es_audio_sound_channel(sound) == -1, "sound initial channel");

		const std::vector<std::string> paths = {
			"",
			"/sounds/click.ogg",
			"/sounds/caf\xc3\xa9.wav",
			"/sounds/bad\xff\xfe.mp3",
			std::string("/sounds/nul\0name.ogg", 20),
			"/sounds/click.ogg",
		};
		for (const std::string& path : paths)
		{
			es_audio_sound_set_path(sound, view(path));
			check(soundPath(sound) == path, "sound set path");
		}

		// should_load: order of the guards and callback calls
		es_audio_sound_set_path(sound, view(std::string("")));
		for (int mode = 0; mode < 16; ++mode)
		{
			const bool initialized = (mode & 1) != 0;
			const bool emptyPath = (mode & 2) != 0;
			const bool existsResult = (mode & 4) != 0;
			const bool enableSounds = (mode & 8) != 0;
			const std::string path = emptyPath ? "" : "/sounds/a.ogg";
			es_audio_sound_set_path(sound, view(path));
			SoundExistsProbe probe;
			probe.result = existsResult;
			const bool loaded = es_audio_sound_should_load(sound, initialized, enableSounds, &probe, soundExistsProbeCallback);

			bool expected = false;
			size_t expectedCalls = 0;
			if (initialized && !path.empty())
			{
				++expectedCalls;
				if (existsResult)
					expected = enableSounds;
			}
			check(loaded == expected, "sound should load");
			check(probe.seen.size() == expectedCalls, "sound should load exists calls");
			check(probe.seen.empty() || probe.seen[0] == path, "sound should load exists path");
		}

		// can_play
		for (bool hasSample : { false, true })
			for (bool enableSounds : { false, true })
				check(es_audio_sound_can_play(sound, hasSample, enableSounds) == (hasSample && enableSounds), "sound can play");

		// channel, is_playing, take_channel
		const std::vector<int32_t> channels = {
			-100, -2, -1, 0, 1, 5, std::numeric_limits<int32_t>::max(), -7, 0
		};
		for (int32_t channel : channels)
		{
			es_audio_sound_set_channel(sound, channel);
			check(es_audio_sound_channel(sound) == channel, "sound channel getter");

			for (bool playingResult : { false, true })
			{
				VoicePlayingProbe probe;
				probe.result = playingResult;
				const bool playing = es_audio_sound_is_playing(sound, &probe, voicePlayingProbeCallback);
				if (channel >= 0)
				{
					check(playing == playingResult, "sound is playing result");
					check(probe.seen.size() == 1 && probe.seen[0] == channel, "sound is playing callback");
				}
				else
				{
					check(!playing, "negative channel not playing");
					check(probe.seen.empty(), "negative channel no callback");
				}
			}

			const int32_t taken = es_audio_sound_take_channel(sound);
			check(taken == channel, "sound take channel value");
			if (channel < 0)
				check(es_audio_sound_channel(sound) == channel, "negative channel kept after take");
			else
				check(es_audio_sound_channel(sound) == -1, "channel cleared after take");
			check(es_audio_sound_take_channel(sound) == (channel < 0 ? channel : -1), "second take channel");
		}

		es_audio_sound_free(sound);
		es_audio_sound_free(nullptr);
	}

	//////////////////////////////////////////////////////////////////////////
	// TextToSpeech

	struct TtsMock
	{
		bool initResult = true;
		bool playingResult = false;
		std::vector<std::string> events;

		bool initialize()
		{
			events.push_back("init");
			return initResult;
		}

		void setVoice(const std::string& language, const std::string& voice)
		{
			events.push_back("voice|" + language + "|" + voice);
		}

		void terminate()
		{
			events.push_back("terminate");
		}

		bool isPlaying()
		{
			events.push_back("playing?");
			return playingResult;
		}

		void cancel()
		{
			events.push_back("cancel");
		}

		void synth(const std::string& value)
		{
			events.push_back("synth|" + value);
		}

		// What TextToSpeech.cpp's ttsSayMessage does after the state was forced on by enable()
		void speakMessage(bool enabled)
		{
			const std::string message = enabled ? "SCREEN READER ENABLED" : "SCREEN READER DISABLED";
			if (isPlaying())
				cancel();
			synth(message);
		}
	};

	bool ttsInitializeCallback(void* context)
	{
		return static_cast<TtsMock*>(context)->initialize();
	}

	void ttsSetVoiceCallback(void* context, EsText language, EsText voice)
	{
		static_cast<TtsMock*>(context)->setVoice(text(language), text(voice));
	}

	void ttsTerminateCallback(void* context)
	{
		static_cast<TtsMock*>(context)->terminate();
	}

	void ttsSayMessageCallback(void* context, bool enabled)
	{
		static_cast<TtsMock*>(context)->speakMessage(enabled);
	}

	bool ttsIsPlayingCallback(void* context)
	{
		return static_cast<TtsMock*>(context)->isPlaying();
	}

	void ttsCancelCallback(void* context)
	{
		static_cast<TtsMock*>(context)->cancel();
	}

	void ttsSynthCallback(void* context, EsText value)
	{
		static_cast<TtsMock*>(context)->synth(text(value));
	}

	namespace OldTts
	{
		struct State
		{
			bool isAvailable = false;
			bool initialized = false;
			bool enabled = false;
		};

		std::optional<std::string> envValue(const char* name)
		{
			const char* value = std::getenv(name);
			if (!value)
				return std::nullopt;
			return std::string(value);
		}

		void setLanguage(State& state, TtsMock& mock, const std::string& language)
		{
			if (!state.isAvailable)
				return;
			mock.setVoice(language, ttsVoice(language));
		}

		void init(State& state, TtsMock& mock)
		{
			if (state.initialized)
				return;

			state.isAvailable = mock.initialize();
			if (!state.isAvailable)
				return;

			state.initialized = true;

			const std::optional<std::string> language = envValue("LANGUAGE");
			if (language && language->length() >= 4)
				setLanguage(state, mock, *language);
			else
			{
				const std::optional<std::string> lang = envValue("LANG");
				if (lang && lang->length() >= 4)
					setLanguage(state, mock, *lang);
			}
		}

		void deinit(State& state, TtsMock& mock)
		{
			if (!state.initialized)
				return;

			state.enabled = false;
			mock.terminate();
			state.initialized = false;
		}

		void say(State& state, TtsMock& mock, const std::string& value, bool expand, const std::string& lang)
		{
			if (!state.isAvailable || !state.enabled || value.empty())
				return;

			if (!lang.empty())
				setLanguage(state, mock, lang);

			if (!expand && mock.isPlaying())
				mock.cancel();

			mock.synth(value);
		}

		void enable(State& state, TtsMock& mock, bool value, bool playSay)
		{
			if (value == state.enabled)
			{
				if (!value && state.initialized)
					deinit(state, mock);
				return;
			}

			if (value && !state.initialized)
			{
				init(state, mock);
				if (!state.initialized)
					return;
			}

			if (state.isAvailable && playSay)
			{
				state.enabled = true;   // Force
				say(state, mock, value ? "SCREEN READER ENABLED" : "SCREEN READER DISABLED", false, "");
			}

			state.enabled = value;

			if (!value)
				deinit(state, mock);
		}

		void toggle(State& state, TtsMock& mock)
		{
			enable(state, mock, !state.enabled, true);
		}
	}   // namespace OldTts

	void setEnvironment(const char* name, const std::optional<std::string>& value)
	{
		if (value)
			setenv(name, value->c_str(), 1);
		else
			unsetenv(name);
	}

	void checkTtsState(const OldTts::State& old, const EsTextToSpeech* now, const std::string& label)
	{
		check(es_audio_tts_available(now) == old.isAvailable, label + " available");
		check(es_audio_tts_enabled(now) == old.enabled, label + " enabled");
		check(es_audio_tts_initialized(now) == old.initialized, label + " initialized");
		check(es_audio_tts_toggle_target(now) == !old.enabled, label + " toggle target");
	}

	void compareTtsInit(OldTts::State& old, EsTextToSpeech* now, TtsMock& oldMock, TtsMock& newMock, const std::string& label)
	{
		oldMock.events.clear();
		newMock.events.clear();
		OldTts::init(old, oldMock);
		es_audio_tts_init(now, &newMock, ttsInitializeCallback, ttsSetVoiceCallback);
		check(oldMock.events == newMock.events, label + " events");
		checkTtsState(old, now, label);
	}

	void compareTtsDeinit(OldTts::State& old, EsTextToSpeech* now, TtsMock& oldMock, TtsMock& newMock, const std::string& label)
	{
		oldMock.events.clear();
		newMock.events.clear();
		OldTts::deinit(old, oldMock);
		es_audio_tts_deinit(now, &newMock, ttsTerminateCallback);
		check(oldMock.events == newMock.events, label + " events");
		checkTtsState(old, now, label);
	}

	void compareTtsEnable(
	    OldTts::State& old,
	    EsTextToSpeech* now,
	    TtsMock& oldMock,
	    TtsMock& newMock,
	    bool value,
	    bool playSay,
	    const std::string& label)
	{
		oldMock.events.clear();
		newMock.events.clear();
		OldTts::enable(old, oldMock, value, playSay);
		es_audio_tts_enable(now, value, playSay, &newMock, ttsInitializeCallback, ttsSetVoiceCallback,
		    ttsTerminateCallback, ttsSayMessageCallback);
		check(oldMock.events == newMock.events, label + " events");
		checkTtsState(old, now, label);
	}

	void compareTtsToggle(OldTts::State& old, EsTextToSpeech* now, TtsMock& oldMock, TtsMock& newMock, const std::string& label)
	{
		const bool target = es_audio_tts_toggle_target(now);
		check(target == !old.enabled, label + " target");
		oldMock.events.clear();
		newMock.events.clear();
		OldTts::toggle(old, oldMock);
		es_audio_tts_enable(now, target, true, &newMock, ttsInitializeCallback, ttsSetVoiceCallback,
		    ttsTerminateCallback, ttsSayMessageCallback);
		check(oldMock.events == newMock.events, label + " events");
		check(es_audio_tts_enabled(now) == old.enabled, label + " enabled result");
		checkTtsState(old, now, label);
	}

	void compareTtsSay(
	    OldTts::State& old,
	    EsTextToSpeech* now,
	    TtsMock& oldMock,
	    TtsMock& newMock,
	    const std::string& value,
	    bool expand,
	    const std::string& language,
	    const std::string& label)
	{
		oldMock.events.clear();
		newMock.events.clear();
		OldTts::say(old, oldMock, value, expand, language);
		es_audio_tts_say(now, view(value), expand, view(language), &newMock, ttsSetVoiceCallback,
		    ttsIsPlayingCallback, ttsCancelCallback, ttsSynthCallback);
		check(oldMock.events == newMock.events, label + " events");
		checkTtsState(old, now, label);
	}

	void testTts()
	{
		const std::optional<std::string> savedLanguage = OldTts::envValue("LANGUAGE");
		const std::optional<std::string> savedLang = OldTts::envValue("LANG");

		// Initial state
		{
			EsTextToSpeech* tts = es_audio_tts_new();
			OldTts::State old;
			checkTtsState(old, tts, "tts initial");
			es_audio_tts_free(tts);
		}

		// Environment language selection during init
		struct EnvCase
		{
			std::optional<std::string> language;
			std::optional<std::string> lang;
			const char* name;
		};
		const std::vector<EnvCase> envCases = {
			{ std::nullopt, std::nullopt, "no env" },
			{ std::string(""), std::nullopt, "empty language" },
			{ std::string("fr_FR"), std::nullopt, "language only" },
			{ std::string("fr_FR.UTF-8"), std::string("de_DE"), "language wins" },
			{ std::string("fr"), std::string("de_DE"), "short language falls back" },
			{ std::string("eng"), std::nullopt, "short language no fallback" },
			{ std::nullopt, std::string("es_MX"), "lang only" },
			{ std::string("abcd"), std::nullopt, "four bytes language" },
			{ std::string("abc"), std::string("abcd"), "four bytes fallback" },
			{ std::string("\xff\xfe\xfd\xfc"), std::nullopt, "invalid utf8 language" },
			{ std::nullopt, std::string("bad\xff\xfe"), "invalid utf8 lang" },
			{ std::string("zh_TW.UTF-8"), std::string("en_US"), "chinese" },
		};
		for (const EnvCase& envCase : envCases)
		{
			setEnvironment("LANGUAGE", envCase.language);
			setEnvironment("LANG", envCase.lang);

			EsTextToSpeech* tts = es_audio_tts_new();
			OldTts::State old;
			TtsMock oldMock;
			TtsMock newMock;
			oldMock.initResult = true;
			newMock.initResult = true;
			compareTtsInit(old, tts, oldMock, newMock, std::string("tts env ") + envCase.name);

			// A second init does nothing, even with different environment or callback result
			setEnvironment("LANGUAGE", std::string("it_IT"));
			newMock.initResult = false;
			oldMock.initResult = false;
			compareTtsInit(old, tts, oldMock, newMock, std::string("tts init again ") + envCase.name);

			// Deinit, then init again does call the initialize callback and reads the environment
			compareTtsDeinit(old, tts, oldMock, newMock, std::string("tts deinit ") + envCase.name);
			newMock.initResult = true;
			oldMock.initResult = true;
			compareTtsInit(old, tts, oldMock, newMock, std::string("tts reinit ") + envCase.name);
			es_audio_tts_free(tts);
		}

		// Failed initialization leaves it unavailable, and environment is not read
		setEnvironment("LANGUAGE", std::optional<std::string>("fr_FR"));
		setEnvironment("LANG", std::nullopt);
		{
			EsTextToSpeech* tts = es_audio_tts_new();
			OldTts::State old;
			TtsMock oldMock;
			TtsMock newMock;
			oldMock.initResult = false;
			newMock.initResult = false;
			compareTtsInit(old, tts, oldMock, newMock, "tts init failure");
			compareTtsEnable(old, tts, oldMock, newMock, true, true, "tts enable after failure");
			es_audio_tts_free(tts);
		}

		// Enable / disable sequences with and without saying, and toggles
		setEnvironment("LANGUAGE", std::optional<std::string>("fr_FR.UTF-8"));
		setEnvironment("LANG", std::optional<std::string>("en_US"));
		{
			EsTextToSpeech* tts = es_audio_tts_new();
			OldTts::State old;
			TtsMock oldMock;
			TtsMock newMock;

			// init alone: available and initialized but not enabled
			compareTtsInit(old, tts, oldMock, newMock, "tts enable prep init");
			// enabling from initialized-but-disabled does not call initialize again
			compareTtsEnable(old, tts, oldMock, newMock, true, false, "tts enable no say");
			compareTtsEnable(old, tts, oldMock, newMock, true, true, "tts enable again");
			compareTtsEnable(old, tts, oldMock, newMock, false, false, "tts disable no say");
			compareTtsEnable(old, tts, oldMock, newMock, false, true, "tts disable already off");
			compareTtsEnable(old, tts, oldMock, newMock, true, true, "tts enable with say");
			compareTtsEnable(old, tts, oldMock, newMock, false, true, "tts disable with say");
			compareTtsEnable(old, tts, oldMock, newMock, false, true, "tts disable again");
			compareTtsEnable(old, tts, oldMock, newMock, true, true, "tts enable again 2");
			compareTtsToggle(old, tts, oldMock, newMock, "tts toggle off");
			compareTtsToggle(old, tts, oldMock, newMock, "tts toggle on");
			es_audio_tts_free(tts);
		}
		{
			// toggle from fresh unavailable state
			EsTextToSpeech* tts = es_audio_tts_new();
			OldTts::State old;
			TtsMock oldMock;
			TtsMock newMock;
			oldMock.initResult = true;
			newMock.initResult = true;
			compareTtsToggle(old, tts, oldMock, newMock, "tts toggle fresh");
			es_audio_tts_free(tts);
		}
		{
			// disable when initialized but disabled directly goes through deinit
			EsTextToSpeech* tts = es_audio_tts_new();
			OldTts::State old;
			TtsMock oldMock;
			TtsMock newMock;
			compareTtsInit(old, tts, oldMock, newMock, "tts disable unused init");
			compareTtsEnable(old, tts, oldMock, newMock, false, true, "tts disable unused");
			es_audio_tts_free(tts);
		}
		{
			// deinit without init does nothing
			EsTextToSpeech* tts = es_audio_tts_new();
			OldTts::State old;
			TtsMock oldMock;
			TtsMock newMock;
			compareTtsDeinit(old, tts, oldMock, newMock, "tts deinit unused");
			es_audio_tts_free(tts);
		}

		// say(): state guards, language, expand and playing cancellation
		{
			EsTextToSpeech* tts = es_audio_tts_new();
			OldTts::State old;
			TtsMock oldMock;
			TtsMock newMock;

			const std::vector<std::string> texts = {
				"",
				"hello",
				"line 1\nline 2",
				"caf\xc3\xa9",
				"bad\xff\xfe",
				std::string("nul\0text", 8),
			};
			const std::vector<std::string> languages = {
				"",
				"fr_FR",
				"ja_JP",
				"bad\xff\xfe",
				std::string("nul\0lang", 8),
			};

			// unavailable
			compareTtsSay(old, tts, oldMock, newMock, "hello", false, "fr_FR", "tts say unavailable");
			// available but disabled, after init
			compareTtsInit(old, tts, oldMock, newMock, "tts say init");
			compareTtsSay(old, tts, oldMock, newMock, "hello", false, "fr_FR", "tts say disabled");
			// enabled
			compareTtsEnable(old, tts, oldMock, newMock, true, false, "tts say enable");

			for (const std::string& value : texts)
			{
				for (const std::string& language : languages)
				{
					for (bool expand : { false, true })
					{
						for (bool playing : { false, true })
						{
							oldMock.playingResult = playing;
							newMock.playingResult = playing;
							compareTtsSay(old, tts, oldMock, newMock, value, expand, language, "tts say case");
						}
					}
				}
			}
			es_audio_tts_free(tts);
		}

		// Random state machine
		{
			EsTextToSpeech* tts = es_audio_tts_new();
			OldTts::State old;
			TtsMock oldMock;
			TtsMock newMock;
			const std::vector<std::string> texts = {
				"", "hello", "bye", "caf\xc3\xa9", "bad\xff", std::string("a\0b", 3)
			};
			const std::vector<std::string> languages = { "", "fr_FR", "de_DE", "ja_JP", "bad\xff" };

			for (int step = 0; step < 8000; ++step)
			{
				const bool initResult = below(5) != 0;
				const bool playingResult = yes();
				oldMock.initResult = initResult;
				newMock.initResult = initResult;
				oldMock.playingResult = playingResult;
				newMock.playingResult = playingResult;
				const std::string label = "tts random " + std::to_string(step);
				switch (below(5))
				{
				case 0:
					compareTtsInit(old, tts, oldMock, newMock, label);
					break;
				case 1:
					compareTtsDeinit(old, tts, oldMock, newMock, label);
					break;
				case 2:
					compareTtsEnable(old, tts, oldMock, newMock, yes(), yes(), label);
					break;
				case 3:
					compareTtsToggle(old, tts, oldMock, newMock, label);
					break;
				default:
					compareTtsSay(old, tts, oldMock, newMock,
					    texts[below(texts.size())], yes(), languages[below(languages.size())], label);
					break;
				}
			}
			es_audio_tts_free(tts);
		}

		// Null callbacks are allowed by the C interface
		{
			EsTextToSpeech* tts = es_audio_tts_new();
			es_audio_tts_init(tts, nullptr, nullptr, nullptr);
			check(!es_audio_tts_available(tts), "tts null init unavailable");
			check(!es_audio_tts_initialized(tts), "tts null init uninitialized");
			check(!es_audio_tts_enabled(tts), "tts null init disabled");
			check(es_audio_tts_toggle_target(tts), "tts null toggle target");

			es_audio_tts_enable(tts, true, true, nullptr, nullptr, nullptr, nullptr, nullptr);
			check(!es_audio_tts_enabled(tts), "tts null enable fails unavailable");
			es_audio_tts_enable(tts, false, true, nullptr, nullptr, nullptr, nullptr, nullptr);
			check(!es_audio_tts_enabled(tts), "tts null disable");
			es_audio_tts_deinit(tts, nullptr, nullptr);
			es_audio_tts_say(tts, view(std::string("hello")), false, view(std::string("fr_FR")),
			    nullptr, nullptr, nullptr, nullptr, nullptr);
			check(!es_audio_tts_enabled(tts), "tts null say");

			// initialize works while the others are null
			setEnvironment("LANGUAGE", std::optional<std::string>("fr_FR"));
			TtsMock mock;
			es_audio_tts_init(tts, &mock, ttsInitializeCallback, ttsSetVoiceCallback);
			check(es_audio_tts_available(tts) && es_audio_tts_initialized(tts), "tts null partial init");
			check(mock.events.size() == 2, "tts partial init events");
			es_audio_tts_enable(tts, true, true, &mock, nullptr, nullptr, nullptr, nullptr);
			check(es_audio_tts_enabled(tts), "tts null say message enable");
			es_audio_tts_say(tts, view(std::string("hello")), false, view(std::string("fr_FR")),
			    &mock, nullptr, nullptr, nullptr, nullptr);
			es_audio_tts_enable(tts, false, true, nullptr, nullptr, nullptr, nullptr, nullptr);
			check(!es_audio_tts_enabled(tts) && !es_audio_tts_initialized(tts), "tts null terminate disable");
			es_audio_tts_free(tts);
			es_audio_tts_free(nullptr);
		}

		setEnvironment("LANGUAGE", savedLanguage);
		setEnvironment("LANG", savedLang);
	}
}   // namespace

int main()
{
	TempTree tree;

	testAudioStateBasics();
	testChoosePlaylist(tree);
	testFindSongs(tree);
	testSongStarted(tree);
	testRandomAudioState(tree);
	testVoices(tree);
	testMusicMixEnd();
	testDecoders();
	testVolumes();
	testSoundState();
	testTts();

	if (failures == 0)
		printf("OK: the same as the C++ code (%zu checks)\n", checks);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
