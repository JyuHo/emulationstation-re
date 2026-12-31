#include "audio/AudioMixer.h"
#include "audio/AudioDecoder.h"

#include "Log.h"
#include "es_rust_core_audio.h"
#include "es_rust_sound.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <thread>

namespace Audio
{
	// SDL audio mixer shared by music and sound effects. The callback pulls
	// decoded frames through per-voice resampling, applies music and SFX volume,
	// advances fades and clips the result to 16 voices. Music playback uses a
	// dedicated voice while effects are allocated on demand and stopped when
	// their decoder returns no more frames.
	static constexpr int MIXER_RATE = 48000;
	static constexpr int MIXER_CHANNELS = 2;
	static constexpr int MAX_VOICES = 16;   // as MAX_VOICES in core_audio.rs
	static constexpr int CHUNK_FRAMES = 1024;

	static const SDL_AudioSpec OUTPUT_SPEC = { SDL_AUDIO_F32, MIXER_CHANNELS, MIXER_RATE };

	// Keeps the samples whose place is set in the mask, in their order.
	static void keepSamples(std::vector<SamplePtr>& samples, uint32_t kept)
	{
		size_t count = 0;
		for (size_t i = 0; i < samples.size(); ++i)
		{
			if ((kept & (1u << i)) != 0)
			{
				if (count != i)
					samples[count] = std::move(samples[i]);
				++count;
			}
		}
		samples.resize(count);
	}

	//////////////////////////////////////////////////////////////////////////
	// Mixer

	Mixer& Mixer::getInstance()
	{
		static Mixer instance;
		return instance;
	}

	Mixer::Mixer()
	    : mVoices(es_audio_voices_new())
	{
	}

	Mixer::~Mixer()
	{
		close();
		es_audio_voices_free(mVoices);
	}

	bool Mixer::open()
	{
		if (mStream != nullptr)
			return true;

		mStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &OUTPUT_SPEC, &Mixer::audioCallback, this);
		if (mStream == nullptr)
		{
			LOG(LogError) << "AudioMixer : unable to open the audio device : " << SDL_GetError();
			return false;
		}

		SDL_ResumeAudioStreamDevice(mStream);
		return true;
	}

	void Mixer::close()
	{
		if (mStream == nullptr)
			return;

		// Destroying the stream stops the callback before returning
		SDL_DestroyAudioStream(mStream);
		mStream = nullptr;

		std::lock_guard<std::mutex> lock(mLock);
		es_audio_voices_clear(mVoices);
		mSamples.clear();
		if (mMusic && mMusic->converter)
			SDL_DestroyAudioStream(mMusic->converter);
		mMusic.reset();
		mMusicFinished = false;
	}

	SamplePtr Mixer::loadSample(const std::string& path)
	{
		auto decoder = Decoder::open(path);
		if (!decoder)
			return nullptr;

		std::vector<float> pcm;
		std::vector<float> chunk((size_t)CHUNK_FRAMES * decoder->spec.channels);
		size_t frames;
		while ((frames = decoder->read(chunk.data(), CHUNK_FRAMES)) > 0)
			pcm.insert(pcm.end(), chunk.begin(), chunk.begin() + frames * decoder->spec.channels);

		if (pcm.empty())
			return nullptr;

		Uint8* converted = nullptr;
		int convertedLength = 0;
		if (!SDL_ConvertAudioSamples(&decoder->spec, (const Uint8*)pcm.data(), (int)(pcm.size() * sizeof(float)), &OUTPUT_SPEC, &converted, &convertedLength))
		{
			LOG(LogError) << "AudioMixer : unable to convert \"" << path << "\" : " << SDL_GetError();
			return nullptr;
		}

		auto sample = std::make_shared<Sample>();
		sample->frames.assign((const float*)converted, (const float*)converted + convertedLength / sizeof(float));
		SDL_free(converted);

		return sample;
	}

	int Mixer::playSample(const SamplePtr& sample)
	{
		if (mStream == nullptr || sample == nullptr || sample->frames.empty())
			return -1;

		std::lock_guard<std::mutex> lock(mLock);

		const EsVoiceAdded added = es_audio_voice_add(mVoices);
		if (added.droppedOldest && !mSamples.empty())
			mSamples.erase(mSamples.begin());   // drop the oldest voice

		mSamples.push_back(sample);
		return added.id;
	}

	bool Mixer::isVoicePlaying(int voice)
	{
		std::lock_guard<std::mutex> lock(mLock);
		return es_audio_voice_is_playing(mVoices, voice);
	}

	void Mixer::stopVoice(int voice)
	{
		std::lock_guard<std::mutex> lock(mLock);
		const uint32_t removed = es_audio_voice_stop(mVoices, voice);
		if (removed != 0)
			keepSamples(mSamples, ~removed);
	}

	bool Mixer::playMusic(const std::string& path, int fadeInMs)
	{
		// A new track replaces the previous one on the music voice. A positive
		// fade-in is converted to a per-frame gain step at the mixer rate.
		if (mStream == nullptr)
			return false;

		auto music = std::make_unique<Music>();
		music->decoder = Decoder::open(path);
		if (!music->decoder)
		{
			LOG(LogError) << "AudioMixer : unsupported or unreadable music file " << path;
			return false;
		}

		music->converter = SDL_CreateAudioStream(&music->decoder->spec, &OUTPUT_SPEC);
		if (music->converter == nullptr)
		{
			LOG(LogError) << "AudioMixer : " << SDL_GetError() << " for " << path;
			return false;
		}

		music->fade = es_sound_start(fadeInMs);

		std::unique_ptr<Music> previous;
		{
			std::lock_guard<std::mutex> lock(mLock);
			previous = std::move(mMusic);
			mMusic = std::move(music);
			mMusicFinished = false;
		}

		if (previous && previous->converter)
			SDL_DestroyAudioStream(previous->converter);

		return true;
	}

	void Mixer::fadeOutMusic(int fadeOutMs)
	{
		{
			std::lock_guard<std::mutex> lock(mLock);
			if (!mMusic)
				return;

			es_sound_stop(&mMusic->fade, fadeOutMs);
		}

		// The audio thread ends the music once the gain reaches 0
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(std::max(fadeOutMs, 0) + 250);
		while (isMusicPlaying() && std::chrono::steady_clock::now() < deadline)
			std::this_thread::sleep_for(std::chrono::milliseconds(10));

		stopMusic();
	}

	void Mixer::stopMusic()
	{
		std::unique_ptr<Music> previous;
		{
			std::lock_guard<std::mutex> lock(mLock);
			previous = std::move(mMusic);
			mMusicFinished = false;
		}

		if (previous && previous->converter)
			SDL_DestroyAudioStream(previous->converter);
	}

	bool Mixer::isMusicPlaying()
	{
		std::lock_guard<std::mutex> lock(mLock);
		return mMusic != nullptr;
	}

	void Mixer::setMusicVolume(int volume)
	{
		std::lock_guard<std::mutex> lock(mLock);
		mMusicVolume = es_sound_volume(volume);
	}

	void SDLCALL Mixer::audioCallback(void* userdata, SDL_AudioStream* stream, int additionalAmount, int /*totalAmount*/)
	{
		Mixer* mixer = static_cast<Mixer*>(userdata);

		const int frameSize = MIXER_CHANNELS * (int)sizeof(float);
		float buffer[CHUNK_FRAMES * MIXER_CHANNELS];

		while (additionalAmount > 0)
		{
			int frames = std::min(additionalAmount / frameSize, CHUNK_FRAMES);
			if (frames <= 0)
				frames = 1;

			mixer->mix(buffer, frames);
			SDL_PutAudioStreamData(stream, buffer, frames * frameSize);
			additionalAmount -= frames * frameSize;
		}
	}

	void Mixer::mix(float* out, int frames)
	{
		const int samples = frames * MIXER_CHANNELS;
		std::fill(out, out + samples, 0.0f);

		std::lock_guard<std::mutex> lock(mLock);

		if (mMusic)
			mixMusic(out, frames);

		const size_t count = mSamples.size();
		EsSamples sounds[MAX_VOICES];
		for (size_t i = 0; i < count; ++i)
		{
			const auto& pcm = mSamples[i]->frames;
			sounds[i] = { pcm.data(), pcm.size() };
		}

		const uint32_t kept = es_audio_voices_mix(mVoices, out, samples, { sounds, count });
		keepSamples(mSamples, kept);

		es_sound_limit(out, samples);
	}

	int Mixer::mixMusic(float* out, int frames)
	{
		Music& music = *mMusic;

		const int frameSize = MIXER_CHANNELS * (int)sizeof(float);
		const int wanted = frames * frameSize;
		const int decoderChannels = music.decoder->spec.channels;

		// Keep the converter fed with decoded frames
		while (!music.decoderDone && SDL_GetAudioStreamAvailable(music.converter) < wanted)
		{
			mScratch.resize((size_t)CHUNK_FRAMES * decoderChannels);
			size_t decoded = music.decoder->read(mScratch.data(), CHUNK_FRAMES);
			if (decoded == 0)
			{
				music.decoderDone = true;
				SDL_FlushAudioStream(music.converter);
				break;
			}

			SDL_PutAudioStreamData(music.converter, mScratch.data(), (int)(decoded * decoderChannels * sizeof(float)));
		}

		float musicBuffer[CHUNK_FRAMES * MIXER_CHANNELS];
		int got = SDL_GetAudioStreamData(music.converter, musicBuffer, std::min(wanted, (int)sizeof(musicBuffer)));
		int gotFrames = got > 0 ? got / frameSize : 0;

		const size_t samples = (size_t)gotFrames * MIXER_CHANNELS;
		const bool fadedOut = !es_sound_add_music(out, samples, { musicBuffer, samples }, mMusicVolume, &music.fade);

		const EsMusicMixEnd outcome = es_audio_music_mix_end(
		    fadedOut, music.decoderDone, gotFrames, frames, SDL_GetAudioStreamAvailable(music.converter));

		if (outcome.destroy)
		{
			if (music.converter)
				SDL_DestroyAudioStream(music.converter);
			mMusic.reset();

			if (outcome.finished)
				mMusicFinished = true;
		}

		return gotFrames;
	}

}   // namespace Audio
