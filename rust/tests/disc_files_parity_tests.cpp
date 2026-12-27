// Compares the files of the discs found in Rust with the C++ code they replaced: FileDataContent.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <iterator>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	std::vector<std::string> getTokens(const std::string& string)
	{
		std::vector<std::string> tokens;

		bool inString = false;
		int startPos = 0;
		int i = 0;
		for (;;)
		{
			char c = string[i];

			switch (c)
			{
			case '\"':
				inString = !inString;
				if (inString)
					startPos = i + 1;
				[[fallthrough]];

			case '\0':
			case ' ':
			case '\t':
			case '\r':
			case '\n':
				if (!inString)
				{
					std::string value = string.substr(startPos, i - startPos);
					if (!value.empty())
						tokens.push_back(value);

					startPos = i + 1;
				}
				break;
			default:
				break;
			}

			if (c == '\0')
				break;

			i++;
		}

		return tokens;
	}

	std::string trim(const std::string& text)
	{
		const EsText trimmed = es_text_trim(Utils::RustText::view(text));
		return Utils::RustText::text(trimmed);
	}

	// The names, before the folder of the game is put before them
	std::vector<std::string> oldNames(const std::string& stem, const std::string& ext, const std::string& contents)
	{
		std::vector<std::string> files;
		std::istringstream file(contents);
		std::string line;
		if (ext == ".cue")
		{
			while (std::getline(file, line))
			{
				if (line.rfind("FILE", 0) != 0)
					continue;

				auto tokens = getTokens(line);
				if (tokens.size() > 1)
					files.push_back(tokens[1]);
			}
		}
		else if (ext == ".ccd")
		{
			files.push_back(stem + ".cue");
			files.push_back(stem + ".img");
			files.push_back(stem + ".bin");
			files.push_back(stem + ".sub");
		}
		else if (ext == ".m3u")
		{
			while (std::getline(file, line))
			{
				auto name = trim(line);
				if (name.empty() || name[0] == '#')
					continue;

				for (char& c : name)
					if (c == '\\')
						c = '/';
				files.push_back(name);
			}
		}
		else if (ext == ".gdi")
		{
			while (std::getline(file, line))
			{
				auto tokens = getTokens(line);
				if (tokens.size() > 5 && tokens[4].find('.') != std::string::npos)
					files.push_back(tokens[4]);
			}
		}
		return files;
	}

	// The code that put the folder before them. The paths are absolute, as in ES
	std::vector<std::string> oldPaths(const std::string& folder, const std::vector<std::string>& names, bool isPlaylist)
	{
		std::set<std::string> files;
		for (const auto& name : names)
		{
			if (!isPlaylist)
				files.insert(folder + name);
			else if (es_path_is_absolute(Utils::RustText::view(name)))
			{
				std::string whole;
				es_path_generic(Utils::RustText::view(name), &whole, Utils::RustText::append);
				files.insert(whole);
			}
			else
			{
				std::string whole;
				es_path_normalize(Utils::RustText::view(folder + name), &whole, Utils::RustText::append);
				files.insert(whole);
			}
		}
		return { files.begin(), files.end() };
	}

	std::string randomContents()
	{
		static const std::string pieces[] = { "FILE", "FILM", " ", " ", " ", "\"", "\"", "\n", "\n", "\r\n", "\t", "track01.bin", "a.raw", "BINARY",
			"1", "0", "2352", "4", "#", "\\", "/", "..", ".", "Disc 1", "\xC3\xA9", std::string(1, '\0'), "file", "1 0 4 2352 track.bin 0", "FILE \"a b.bin\" BINARY" };
		std::string contents;
		for (size_t i = below(24); i > 0; --i)
			contents += pieces[below(std::size(pieces))];
		return contents;
	}
}   // namespace

int main()
{
	static const std::string extensions[] = { ".cue", ".gdi", ".m3u", ".ccd", ".iso", "" };
	static const std::string stems[] = { "Game", "My.Game", "A (Disc 1)", "" };
	for (int i = 0; i < 1000000; ++i)
	{
		const std::string& ext = extensions[below(i % 8 == 0 ? std::size(extensions) : 3)];
		const std::string& stem = stems[below(std::size(stems))];
		const std::string game = "/roms/psx/" + stem + ext;
		const std::string contents = randomContents();

		std::vector<std::string> now;
		es_disc_files(Utils::RustText::view(game), Utils::RustText::view(contents), &now, Utils::RustText::addItem);
		const bool namesFiles = ext == ".m3u" || ext == ".cue" || ext == ".ccd" || ext == ".gdi";
		if (now != oldPaths("/roms/psx/", oldNames(stem, ext, contents), ext == ".m3u") || es_disc_names_files(Utils::RustText::view(ext)) != namesFiles)
			if (++failures <= 10)
				printf("FAILED %s\n%s\n", game.c_str(), contents.c_str());
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
