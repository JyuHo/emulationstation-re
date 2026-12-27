// Compares the mix of the music and of the sounds in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldSound.h"

#include "es_rust.h"

#include <cstdio>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	std::vector<float> samples(size_t count)
	{
		std::vector<float> list(count);
		for (auto& sample : list)
			sample = static_cast<float>(below(65536) - 32768) / 32768.0f;
		return list;
	}

	bool same(const OldSound::Music& old, const EsFade& now)
	{
		return old.gain == now.gain && old.gainStep == now.step && old.stopAfterFade == now.is_last;
	}

	// A music that starts, and stops at some time, with sounds
	void mix()
	{
		static const int TIMES[] = { -5, 0, 1, 3, 20, 100, 1000 };
		const int start = TIMES[below(7)];
		OldSound::Music old = OldSound::playMusic(start);
		EsFade now = es_sound_start(start);
		check(same(old, now), "start in " + std::to_string(start));

		const int setting = below(200) - 30;
		const float volume = es_sound_volume(setting);
		check(OldSound::volume(setting) == volume, "volume " + std::to_string(setting));

		const std::vector<float> sound = samples(below(3000));
		size_t oldPosition = 0;
		size_t nowPosition = 0;
		const int stopAt = below(12);
		for (int block = 0; block < 12; ++block)
		{
			if (block == stopAt)
			{
				const int stop = TIMES[below(7)];
				OldSound::fadeOutMusic(old, stop);
				es_sound_stop(&now, stop);
				check(same(old, now), "stop in " + std::to_string(stop));
			}

			const size_t count = 2 * static_cast<size_t>(1 + below(256));
			const size_t musicCount = below(5) == 0 ? 2 * static_cast<size_t>(below(static_cast<int>(count / 2))) : count;
			const std::vector<float> music = samples(musicCount);
			std::vector<float> oldOut(count, 0.0f);
			std::vector<float> nowOut(count, 0.0f);
			const bool ended = OldSound::mixMusic(oldOut.data(), music.data(), static_cast<int>(musicCount / 2), volume, old);
			check(ended != es_sound_add_music(nowOut.data(), musicCount, { music.data(), music.size() }, volume, &now), "end of the music");
			check(same(old, now), "fade");

			oldPosition = OldSound::mixVoice(oldOut.data(), static_cast<int>(count), sound, oldPosition);
			nowPosition = es_sound_add(nowOut.data(), count, { sound.data(), sound.size() }, nowPosition);
			check(oldPosition == nowPosition, "position");

			OldSound::clip(oldOut.data(), static_cast<int>(count));
			es_sound_limit(nowOut.data(), count);
			check(oldOut == nowOut, "samples of the block " + std::to_string(block));
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 5000; ++i)
		mix();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
