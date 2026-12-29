// Computes the CRC32 and the MD5 of the same games with the Rust code and with the C++ code that it replaced
// (reference/OldGameHashes.h), then compares. The archives are made for the test, and programs made for it stand for
// 7-Zip: one that works, one that stops in the middle, and none. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_game_hashes.h"
#include "reference/OldGameHashes.h"
#include "reference/ZipFile.cpp"   // for miniz, which writes the archives

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <unistd.h>
#include <vector>

namespace
{
	using Utils::RustText::view;

	std::mt19937_64 generator(20261230);   // always the same data, so a failure can be reproduced
	size_t failures = 0;
	size_t games = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	void check(const std::string& result, const std::string& expected, const std::string& of)
	{
		if (result != expected && ++failures <= 10)
			printf("%s: \"%s\" instead of \"%s\"\n", of.c_str(), result.c_str(), expected.c_str());
	}

	std::string crc32(const std::string& game, bool inArchive)
	{
		std::string crc;
		es_game_crc32(view(game), inArchive, &crc, Utils::RustText::append);
		return crc;
	}

	std::string md5(const std::string& game, bool inArchive)
	{
		std::string md5;
		es_game_md5(view(game), inArchive, &md5, Utils::RustText::append);
		return md5;
	}

	std::string sevenZip()
	{
		std::string name;
		es_seven_zip(&name, Utils::RustText::append);
		return name;
	}

	void compare(const std::string& game)
	{
		for (const bool inArchive : { true, false })
		{
			games++;
			check(crc32(game, inArchive), old_hashes::getCRC32(game, inArchive), "CRC32 of " + game);
			check(md5(game, inArchive), old_hashes::getMD5(game, inArchive), "MD5 of " + game);
		}
	}

	std::string randomContent()
	{
		std::string content(below(4) == 0 ? below(4) : below(100000), '\0');
		for (auto& byte : content)
			byte = static_cast<char>(below(40));
		return content;
	}

	void writeZip(const std::string& path)
	{
		static const std::vector<std::string> NAMES = { "game.sfc", "Game (Europe).bin", "read me.txt", "READ.TXT", "folder/", "folder/disc.cue", "folder.txt/a", "l'été.gb", "none", ".txt" };
		mz_zip_archive zip{};
		mz_zip_writer_init_file_v2(&zip, path.c_str(), 0, 0);
		for (size_t count = below(4); count > 0; count--)
		{
			const auto& name = NAMES[below(NAMES.size())];
			const std::string content = name.back() == '/' ? "" : randomContent();
			mz_zip_writer_add_mem_ex(&zip, name.c_str(), content.data(), content.size(), "", 0, below(2) == 0 ? MZ_BEST_SPEED : MZ_NO_COMPRESSION, 0, 0);
		}
		mz_zip_writer_finalize_archive(&zip);
		mz_zip_writer_end(&zip);

		if (below(4) == 0)   // damaged
		{
			std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary);
			file.seekp(static_cast<std::streamoff>(below(std::filesystem::file_size(path))));
			file.put('#');
		}
	}

	void writeProgram(const std::string& path, const std::string& script)
	{
		std::ofstream(path) << "#!/bin/sh\n"
		                    << script << "\n";
		std::filesystem::permissions(path, std::filesystem::perms::owner_all);
	}

	void compareSevenZip(const std::string& folder, const std::string& archive)
	{
		const std::string programs = folder + "/programs";
		std::filesystem::create_directories(programs);
		const std::string path = programs + "::/no/such/folder:/usr/bin:/bin";
		setenv("PATH", path.c_str(), 1);

		// "x -so" gives what the archive holds, and "l -slt" the list of its files: the folder comes first, without a CRC
		const std::string list = "l) printf 'Path = CRC = 1\\nCRC = \\n\\nPath = b\\nCRC = 3610A686\\n\\nCRC = 6C09FF9D\\n'";
		const std::vector<std::string> scripts = {
			"case $1 in x) [ \"$2\" = -so ] && cat \"$3\";; " + list + ";; esac",
			"case $1 in x) head -c 100 \"$3\";; " + list + ";; esac; echo wrong >&2; exit 2",
			"kill -9 $$",
			"exit 0",
			"[ $1 = l ] && printf 'CRC = \\nCRC = 12\\n'",
			"case $1 in x) printf 'a\\n\\n\\0\\r\\n';; l) printf 'a\\r\\nCRC = 3610A686\\r\\n';; esac",
		};
		for (const char* name : { "7za", "7z", "7zr" })   // the last one is used first
			for (const auto& script : scripts)
			{
				writeProgram(programs + "/" + name, script);
				check(sevenZip(), old_hashes::command(), "7-Zip");
				compare(archive);
			}
	}
}   // namespace

int main()
{
	const std::string folder = (std::filesystem::temp_directory_path() / ("es-hashes-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);

	for (int round = 0; round < 1500; round++)
	{
		const std::string game = folder + (below(2) == 0 ? "/it's a game.zip" : "/Game.ZIP");
		writeZip(game);
		compare(game);
	}

	for (const char* name : { "/a.sfc", "/b.7z", "/c.zip", "/d", "/e.7Z" })
	{
		std::ofstream(folder + name, std::ios::binary) << randomContent();
		compare(folder + name);
	}
	std::ofstream(folder + "/empty.7z");
	const std::string big = folder + "/big.iso";   // only the first 64 MB count for the CRC32
	std::ofstream(big) << "start";
	std::filesystem::resize_file(big, 64 * 1024 * 1024 + 10);
	for (const auto& game : { folder + "/empty.7z", big, folder, folder + "/missing.zip", folder + "/missing.7z", std::string() })
		compare(game);

	const std::string archive = folder + "/it's a $game.7z";
	std::ofstream(archive, std::ios::binary) << randomContent() << "end";
	compareSevenZip(folder, archive);

	for (const char* unknown : { "", "d41d8cd98f00b204e9800998ecf8427e", "D41D8CD98F00B204E9800998ECF8427E" })
		check(es_is_known_md5(view(unknown)) ? "known" : "unknown", "unknown", unknown);
	check(es_is_known_md5(view("5D41402ABC4B2A76B9719D911017C592")) ? "known" : "unknown", "known", "a hash");

	std::filesystem::remove_all(folder);
	printf("%zu games, %zu different\n", games, failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
