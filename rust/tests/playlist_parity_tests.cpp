// Compares the Rust playlists (M3uPlaylist and AnimatedGifPlaylist) with the old C++ algorithm they replaced.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::view;

namespace fs = std::filesystem;

namespace
{
	int failures = 0;

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			std::fprintf(stderr, "CHECK(%s) failed\n", what.c_str());
	}

	std::string read(const fs::path& path)
	{
		std::ifstream file(path);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	std::vector<std::string> splitAny(const std::string& value)
	{
		std::vector<std::string> result;
		std::string part;
		for (char c : value)
		{
			if (c == '\r' || c == '\n')
			{
				result.push_back(part);
				part.clear();
			}
			else
				part += c;
		}
		result.push_back(part);
		return result;
	}

	// The old C++ algorithm, simplified for the absolute temporary folder used by this test.
	struct OldM3u
	{
		std::vector<std::string> paths;
		int delay = 10000;
		bool rotate = false;

		explicit OldM3u(const fs::path& fileName)
		{
			if (!fs::exists(fileName))
				return;
			const fs::path directory = fileName.parent_path();
			for (const auto& line : splitAny(read(fileName)))
			{
				if (line.empty() || line[0] == '#')
				{
					if (line == "#RESETONSHOW")
						rotate = true;
					else if (line.rfind("#EXT-X-TARGETDURATION:", 0) == 0)
					{
						int seconds = std::atoi(line.c_str() + 22);
						if (seconds > 0)
							delay = seconds * 1000;
					}
					continue;
				}
				if (line[0] == ';' || line.rfind("//", 0) == 0)
					continue;
				fs::path entry = line;
				if (!entry.is_absolute())
					entry = directory / entry;
				entry = entry.lexically_normal();
				if (fs::exists(entry))
					paths.push_back(entry.string());
			}
		}
	};

	std::string m3uNext(EsM3uPlaylist* playlist)
	{
		std::string result;
		es_m3u_playlist_next(playlist, &result, append);
		return result;
	}

	void testM3u(const fs::path& folder)
	{
		for (const char* name : { "a.png", "b.png", "sub/c.png" })
		{
			fs::create_directories((folder / name).parent_path());
			std::ofstream(folder / name) << name;
		}

		const fs::path single = folder / "single.m3u";
		std::ofstream(single) << "#EXTM3U\n#RESETONSHOW\n#EXT-X-TARGETDURATION:4\na.png\nmissing.png\n//comment\n;comment\n";
		OldM3u oldSingle(single);
		EsM3uPlaylist* singleState = es_m3u_playlist_new(view(single.string()));
		check(oldSingle.delay == es_m3u_playlist_delay(singleState), "m3u delay");
		check(oldSingle.rotate == es_m3u_playlist_rotate_on_show(singleState), "m3u rotate");
		check(oldSingle.paths.size() == 1 && m3uNext(singleState) == oldSingle.paths[0], "m3u single item");
		es_m3u_playlist_free(singleState);

		const fs::path multi = folder / "multi.m3u";
		std::ofstream(multi) << "a.png\nb.png\nsub/c.png\nmissing.png\n";
		OldM3u oldMulti(multi);
		EsM3uPlaylist* multiState = es_m3u_playlist_new(view(multi.string()));
		check(oldMulti.delay == es_m3u_playlist_delay(multiState), "multi delay");
		check(oldMulti.rotate == es_m3u_playlist_rotate_on_show(multiState), "multi rotate");
		std::set<std::string> expected(oldMulti.paths.begin(), oldMulti.paths.end());
		check(expected.size() == 3, "reference kept 3 entries");
		for (int i = 0; i < 60; ++i)
		{
			const std::string item = m3uNext(multiState);
			check(expected.count(item) == 1, "multi item belongs to the reference set: " + item);
		}
		es_m3u_playlist_free(multiState);

		const fs::path empty = folder / "empty.m3u";
		std::ofstream(empty) << "#EXT-X-TARGETDURATION:0\n";
		OldM3u oldEmpty(empty);
		EsM3uPlaylist* emptyState = es_m3u_playlist_new(view(empty.string()));
		check(oldEmpty.delay == es_m3u_playlist_delay(emptyState), "empty delay");
		check(oldEmpty.rotate == es_m3u_playlist_rotate_on_show(emptyState), "empty rotate");
		check(m3uNext(emptyState).empty(), "empty item");
		es_m3u_playlist_free(emptyState);

		EsM3uPlaylist* missingState = es_m3u_playlist_new(view((folder / "missing.m3u").string()));
		check(es_m3u_playlist_delay(missingState) == 10000 && !es_m3u_playlist_rotate_on_show(missingState) && m3uNext(missingState).empty(), "missing playlist");
		es_m3u_playlist_free(missingState);
	}

	void testGif()
	{
		const std::string fileName = "/tmp/some.gif";
		EsGifPlaylist* state = es_gif_playlist_new(view(fileName), 3, 90);
		check(es_gif_playlist_delay(state) == 90, "gif delay");
		for (const char* expected : { "/tmp/some.gif,0", "/tmp/some.gif,1", "/tmp/some.gif,2", "/tmp/some.gif,0" })
		{
			std::string result;
			es_gif_playlist_next(state, &result, append);
			check(result == expected, "gif frame " + std::string(expected));
		}
		es_gif_playlist_free(state);
	}
}   // namespace

int main()
{
	const fs::path folder = fs::temp_directory_path() / ("es-playlist-parity-" + std::to_string(static_cast<long long>(getpid())));
	fs::remove_all(folder);
	fs::create_directories(folder);
	testM3u(folder);
	testGif();
	fs::remove_all(folder);
	if (failures)
		std::fprintf(stderr, "%d failure(s)\n", failures);
	return failures ? 1 : 0;
}
