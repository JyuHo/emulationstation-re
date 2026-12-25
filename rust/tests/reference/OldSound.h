#pragma once
// The C++ code that es-utils/src/sound.rs replaced: parts of AudioMixer.cpp.

#include <algorithm>
#include <cstddef>
#include <vector>

namespace OldSound
{
	constexpr int MIXER_RATE = 48000;
	constexpr int MIXER_CHANNELS = 2;
	constexpr int MAX_VOLUME = 128;

	struct Music
	{
		float gain = 1.0f;       // current fade gain
		float gainStep = 0.0f;   // per output frame
		bool stopAfterFade = false;
	};

	inline Music playMusic(int fadeInMs)
	{
		Music music;
		if (fadeInMs > 0)
		{
			music.gain = 0.0f;
			music.gainStep = 1.0f / (fadeInMs * (MIXER_RATE / 1000.0f));
		}

		return music;
	}

	inline void fadeOutMusic(Music& music, int fadeOutMs)
	{
		if (fadeOutMs <= 0 || music.gain <= 0.0f)
		{
			music.gain = 0.0f;
			music.gainStep = -1.0f;
		}
		else
			music.gainStep = -music.gain / (fadeOutMs * (MIXER_RATE / 1000.0f));

		music.stopAfterFade = true;
	}

	inline float volume(int volume)
	{
		return std::clamp(volume, 0, MAX_VOLUME) / (float)MAX_VOLUME;
	}

	inline bool mixMusic(float* out, const float* musicBuffer, int gotFrames, float mMusicVolume, Music& music)
	{
		bool fadedOut = false;
		for (int f = 0; f < gotFrames; f++)
		{
			const float gain = music.gain * mMusicVolume;
			out[f * 2] += musicBuffer[f * 2] * gain;
			out[f * 2 + 1] += musicBuffer[f * 2 + 1] * gain;

			if (music.gainStep != 0.0f)
			{
				music.gain = std::clamp(music.gain + music.gainStep, 0.0f, 1.0f);
				if (music.gain >= 1.0f && music.gainStep > 0.0f)
					music.gainStep = 0.0f;
				else if (music.gain <= 0.0f && music.stopAfterFade)
				{
					fadedOut = true;
					break;
				}
			}
		}

		return fadedOut;
	}

	inline size_t mixVoice(float* out, int samples, const std::vector<float>& pcm, size_t position)
	{
		const size_t count = std::min((size_t)samples, pcm.size() - position);

		for (size_t i = 0; i < count; i++)
			out[i] += pcm[position + i];

		return position + count;
	}

	inline void clip(float* out, int samples)
	{
		for (int i = 0; i < samples; i++)
			out[i] = std::clamp(out[i], -1.0f, 1.0f);
	}
}   // namespace OldSound
