// Compares the titles of music files read in Rust with the C++ code of AudioManager they replaced (reference/), and
// with id3v2lib that it used. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/SongTitle.h"
#include "utils/RustText.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <random>
#include <string>
#include <unistd.h>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string songTitle(const std::string& path)
	{
		std::string title;
		es_song_title(Utils::RustText::view(path), &title, Utils::RustText::append);
		return title;
	}

	std::string randomTitle()
	{
		return pick({ "Song", "A", "The \xC3\xA9t\xC3\xA9", "\xE3\x81\x82", "Two words", "x - y", "123456789012345678" });
	}

	std::string utf16(const std::string& text, bool bigEndian)
	{
		std::string out = bigEndian ? "\xFE\xFF" : "\xFF\xFE";
		for (const wchar_t letter : std::filesystem::path(reinterpret_cast<const char8_t*>(text.c_str())).wstring())
		{
			const char low = static_cast<char>(letter & 0xFF);
			const char high = static_cast<char>(letter >> 8);
			out += bigEndian ? high : low;
			out += bigEndian ? low : high;
		}
		return out + std::string(2, '\0');
	}

	std::string bigEndian(size_t size, int bits)
	{
		std::string out;
		for (int i = 3; i >= 0; --i)
			out += static_cast<char>((size >> (i * bits)) & ((1U << bits) - 1));

		return out;
	}

	std::string frame(const std::string& name, const std::string& data, char version)
	{
		return name + bigEndian(data.size(), version == 4 ? 7 : 8) + std::string(2, '\0') + data;
	}

	std::string textFrame(const std::string& name, char version)
	{
		const std::string text = randomTitle();
		switch (generator() % 4)
		{
		case 0:
			return frame(name, "\x01" + utf16(text, false), version);
		case 1:
			return frame(name, "\x01" + utf16(text, true), version);
		case 2:
			return frame(name, "\x03" + text + '\0', version);   // the old code read past a text without a zero
		default:
			return frame(name, std::string(1, '\0') + text + '\0', version);
		}
	}

	std::string padded(std::string text)
	{
		text.resize(30, '\0');
		return text;
	}

	std::string randomMp3()
	{
		std::string data;
		if (generator() % 4)
		{
			const char version = generator() % 2 ? 3 : 4;
			std::string frames;
			for (size_t count = generator() % 5; count > 0; --count)
				frames += generator() % 3 ? textFrame(pick({ "TIT2", "TPE1", "TALB" }), version) : frame("PRIV", std::string(generator() % 500, 'x'), version);

			frames += std::string(generator() % 2 ? 20 : 0, '\0');
			data = std::string("ID3") + version + std::string(2, '\0') + bigEndian(frames.size(), 7) + frames;
		}
		data += std::string(200, '\xFF');
		if (generator() % 2)
			data += "TAG" + padded(randomTitle()) + padded(generator() % 3 ? randomTitle() : "") + std::string(65, '\0');

		return data;
	}

	// The old code put " - " before the title of the older tag, and kept the zeros that end its texts
	std::string clean(const std::string& title)
	{
		std::string out;
		for (const char letter : title)
			if (letter != '\0')
				out += letter;

		return out.starts_with(" - ") ? out.substr(3) : out;
	}

	void testFiles(const std::string& folder)
	{
		const auto compare = [&folder](const std::string& name, const std::string& data)
		{
			const std::string path = folder + "/" + name;
			std::ofstream(path, std::ios::binary) << data;
			CHECK(songTitle(path) == clean(Reference::songTitle(path)), name + ": " + songTitle(path) + " / " + clean(Reference::songTitle(path)));
		};
		for (int i = 0; i < 20000; ++i)
			compare(pick({ "Some song.mp3", "b.MP3" }), randomMp3());

		for (int i = 0; i < 2000; ++i)
		{
			const std::string rest = std::string(1, '\0') + std::string(200, 'x');
			const std::string title = generator() % 5 ? randomTitle() : "";
			compare(pick({ "a.mod", "a.stm", "a.s3m", "a.MOD" }), title + rest);
			compare(pick({ "a.mtm", "a.it", "a.far" }), "HEAD" + title + rest);
			compare("a.xm", "Extended Module: " + title + rest);
			compare(pick({ "a.ogg", "a.b.flac", "noextension" }), rest);
		}
		CHECK(songTitle(folder + "/none.mp3") == Reference::songTitle(folder + "/none.mp3"), folder);
	}

	// Files that made the old code read or write past its memory: only Rust reads them
	void testDamaged(const std::string& folder)
	{
		const std::string path = folder + "/damaged.mp3";
		for (int i = 0; i < 20000; ++i)
		{
			std::string data = randomMp3();
			for (size_t count = 1 + generator() % 4; count > 0; --count)
				data[generator() % (generator() % 2 ? data.size() : 30)] = static_cast<char>(generator());
			data.resize(generator() % 3 ? data.size() : generator() % data.size());

			std::ofstream(path, std::ios::binary) << data;
			CHECK(!songTitle(path).empty(), path);
		}
	}
}

int main()
{
	const std::string folder = (std::filesystem::temp_directory_path() / ("es-song-parity-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);
	testFiles(folder);
	testDamaged(folder);
	std::filesystem::remove_all(folder);

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
