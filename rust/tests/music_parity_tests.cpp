// Chooses the same songs and changes the same volumes with the Rust code and with the C++ code that it replaced
// (reference/OldMusic.h), then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_music.h"
#include "reference/OldMusic.h"

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>

namespace
{
	namespace fs = std::filesystem;
	using Utils::RustText::view;

	std::mt19937_64 generator(20261238);   // always the same data, so a failure can be reproduced
	size_t failures = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	void check(bool isSame, const char* what)
	{
		if (!isSame && ++failures <= 10)
			printf("%s: not the same\n", what);
	}

	// Both codes receive the same numbers
	std::mt19937_64 numbersOld;
	std::mt19937_64 numbersNew;

	int32_t randomNew(int32_t count) noexcept
	{
		return static_cast<int32_t>(numbersNew() % static_cast<size_t>(count));
	}

	void compareVolumes()
	{
		for (int setting = -200; setting <= 300; setting++)
			check(es_music_volume(setting) == OldMusic::getMaxMusicVolume(setting), "volume");

		for (int i = 0; i < 20000; i++)
		{
			float old = static_cast<float>(below(1025)) / 8.0f;
			float now = old;
			for (int frame = 0; frame < 20; frame++)
			{
				const int loudest = static_cast<int>(below(3) == 0 ? below(25) : below(129));
				const bool isVideo = below(2) == 0;
				const int delta = static_cast<int>(below(below(4) == 0 ? 2000 : 40));
				const bool hasChanged = OldMusic::update(old, loudest, isVideo, delta);
				check(es_music_next_volume(&now, loudest, isVideo, delta) == hasChanged && now == old, "next volume");
			}
		}
	}

	void newSongs(const fs::path& folder)
	{
		fs::remove_all(folder);
		fs::create_directories(folder);
		static const std::vector<std::string> FOLDERS = { "", "snes", "nes", "snes/more", "nes/snes", ".hidden", "empty" };
		static const std::vector<std::string> NAMES = { "a.ogg", "b.mp3", "c.MP3", "d.flac", "e.txt", ".f.ogg", "g.wav", "h", "é.ogg", "j.mod" };
		for (size_t count = below(14); count > 0; count--)
		{
			const fs::path sub = folder / FOLDERS[below(FOLDERS.size())];
			fs::create_directories(sub);
			std::ofstream(sub / NAMES[below(NAMES.size())]) << "x";
		}
	}

	void compareSongs(const fs::path& folder)
	{
		OldMusic::Player old;
		old.random = [](int count)
		{ return static_cast<int>(numbersOld() % static_cast<size_t>(count)); };
		EsMusic* now = es_music_new();

		for (int round = 0; round < 5; round++)
		{
			newSongs(folder);
			for (const auto& entry : fs::recursive_directory_iterator(folder))
				if (below(5) == 0)
					old.refused.insert(entry.path().string());

			for (int play = 0; play < 8; play++)
			{
				old.perSystem = below(3) == 0;
				old.mSystemName = below(4) == 0 ? "" : "snes";
				numbersOld.seed(generator());
				numbersNew = numbersOld;
				const std::string expected = old.playRandomMusic(folder.string());

				const EsText system = view(old.mSystemName);
				std::string song;
				if (es_music_find(now, view(folder.native()), old.perSystem ? &system : nullptr, false))
				{
					do
					{
						song.clear();
						es_music_choose(now, randomNew, &song, Utils::RustText::append);
					} while (old.refused.contains(song) && es_music_drop(now, view(song)));
					es_music_remember(now, view(song), 0);
				}
				check(song == expected, "song");

				if (below(4) == 0)   // a favorite
				{
					const size_t count = 1 + below(10);
					old.addLastPlayed("favorite", static_cast<int>(count));
					es_music_remember(now, view("favorite"), count);
				}
			}
		}
		es_music_free(now);
	}
}   // namespace

int main()
{
	compareVolumes();
	const fs::path folder = fs::temp_directory_path() / ("es-music-" + std::to_string(getpid()));
	for (int i = 0; i < 500; i++)
		compareSongs(folder);
	fs::remove_all(folder);

	printf("400000 volumes and 20000 songs, %zu different\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
