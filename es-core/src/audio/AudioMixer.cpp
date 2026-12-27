#include "audio/AudioMixer.h"
#include "audio/AudioDecoder.h"

#include "Log.h"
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
	static constexpr int MAX_VOICES = 16;
	static constexpr int CHUNK_FRAMES = 1024;

	static const SDL_AudioSpec OUTPUT_SPEC = { SDL_AUDIO_F32, MIXER_CHANNELS, MIXER_RATE };

	//////////////////////////////////////////////////////////////////////////
	// Mixer

	Mixer& Mixer::getInstance()
	{
		static Mixer instance;
		return instance;
	}

	Mixer::~Mixer()
	{
		close();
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
		mVoices.clear();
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

		if (mVoices.size() >= MAX_VOICES)
			mVoices.erase(mVoices.begin());   // drop the oldest voice

		Voice voice;
		voice.sample = sample;
		voice.id = mNextVoiceId++;
		if (mNextVoiceId <= 0)
			mNextVoiceId = 1;

		mVoices.push_back(voice);
		return voice.id;
	}

	bool Mixer::isVoicePlaying(int voice)
	{
		std::lock_guard<std::mutex> lock(mLock);
		return std::any_of(mVoices.cbegin(), mVoices.cend(), [voice](const Voice& v)
		    { return v.id == voice; });
	}

	void Mixer::stopVoice(int voice)
	{
		std::lock_guard<std::mutex> lock(mLock);
		mVoices.erase(std::remove_if(mVoices.begin(), mVoices.end(), [voice](const Voice& v)
		                  { return v.id == voice; }),
		    mVoices.end());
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

		for (auto it = mVoices.begin(); it != mVoices.end();)
		{
			const auto& pcm = it->sample->frames;
			it->position = es_sound_add(out, samples, { pcm.data(), pcm.size() }, it->position);
			if (it->position >= pcm.size())
				it = mVoices.erase(it);
			else
				++it;
		}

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

		const bool ended = music.decoderDone && gotFrames < frames && SDL_GetAudioStreamAvailable(music.converter) <= 0;

		if (fadedOut || ended)
		{
			SDL_DestroyAudioStream(music.converter);
			mMusic.reset();

			if (ended && !fadedOut)
				mMusicFinished = true;
		}

		return gotFrames;
	}

}   // namespace Audio
