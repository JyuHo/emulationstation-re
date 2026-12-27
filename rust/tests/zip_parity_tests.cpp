// Compares the ZIP archives and the gzip data read in Rust, through Utils::Zip, with miniz (reference/), which
// also writes the archives. Built with -DES_TESTS=ON, run with ctest.

#include "reference/ZipFile.cpp"   // for the functions of miniz too
#include "utils/ZipFile.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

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
	std::string folder;

	struct Entry
	{
		std::string name;
		std::string content;
		mz_uint flags;
	};

	std::string readFile(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	void writeFile(const std::string& path, const std::string& content)
	{
		std::ofstream(path, std::ios::binary) << content;
	}

	// Data that gives all the kinds of blocks and of repeated parts
	std::string randomContent(size_t size)
	{
		std::string content;
		const unsigned kinds = 1 + generator() % 256;
		while (content.size() < size)
		{
			const size_t length = std::min<size_t>(size - content.size(), 1 + generator() % 600);
			if (!content.empty() && generator() % 3 != 0)
			{
				const size_t distance = 1 + generator() % std::min<size_t>(content.size(), generator() % 2 ? 40 : 40000);
				for (size_t i = 0; i < length; ++i)
					content.push_back(content[content.size() - distance]);
			}
			else
			{
				for (size_t i = 0; i < length; ++i)
					content.push_back(static_cast<char>(generator() % kinds));
			}
		}
		return content;
	}

	std::string randomName(size_t number)
	{
		static const std::vector<std::string> PIECES = { "a", "Game", " (Europe)", ".txt", ".JPG", "/", "folder/", "\x82", "\xFF", "\x01", "\xC3\xA9", "\xE3\x81\x82", "'", "&" };
		std::string name = std::to_string(number);   // names only differing by the case are tested apart
		for (size_t count = generator() % 6; count > 0; --count)
			name += PIECES[generator() % PIECES.size()];
		return name;
	}

	void writeZip(const std::string& path, const std::vector<Entry>& entries, mz_uint flags = 0)
	{
		mz_zip_archive zip{};
		bool written = mz_zip_writer_init_file_v2(&zip, path.c_str(), 0, flags) != 0;
		for (const auto& entry : entries)
			written = written && mz_zip_writer_add_mem_ex(&zip, entry.name.c_str(), entry.content.data(), entry.content.size(), "note", 4, entry.flags, 0, 0);

		written = written && mz_zip_writer_finalize_archive(&zip) && mz_zip_writer_end(&zip);
		CHECK(written, path);
	}

	struct Content
	{
		bool success = false;
		std::string data;

		bool operator==(const Content& other) const { return success == other.success && (!success || data == other.data); }
	};

	size_t append(void* out, uint64_t place, const void* data, size_t length)
	{
		auto* content = static_cast<Content*>(out);
		CHECK(place == content->data.size(), "place");
		content->data.append(static_cast<const char*>(data), length);
		return length;
	}

	template <typename Zip>
	Content read(Zip& zip, const std::string& name)
	{
		Content content;
		content.success = zip.readBuffered(name, append, &content);
		return content;
	}

	void testExtract(Utils::Zip::ZipFile& zip, Reference::Zip::ZipFile& old, const std::string& name)
	{
		const std::string file = folder + "/new";
		const std::string oldFile = folder + "/old";
		const bool extracted = zip.extract(name, file, true);
		CHECK(extracted == old.extract(name, oldFile, true), name);
		if (!extracted)
			return;

		CHECK(readFile(file) == readFile(oldFile), name);
		struct stat a{};
		struct stat b{};
		CHECK(stat(file.c_str(), &a) == 0 && stat(oldFile.c_str(), &b) == 0, name);
		CHECK(a.st_mtime == b.st_mtime && a.st_mode == b.st_mode, name);
	}

	// In a damaged archive, miniz can read memory it did not write and never stop, so only the lists are
	// compared. The CRC tells whether the content is right.
	void compare(const std::string& path, bool damaged)
	{
		Utils::Zip::ZipFile zip;
		Reference::Zip::ZipFile old;
		const bool loaded = zip.load(path);
		const bool oldLoaded = old.load(path);
		if (loaded != oldLoaded)
		{
			// miniz looks for the end of the archive 4 KB at a time, and gives up near the start of the file
			const std::string data = readFile(path);
			CHECK(loaded && data.rfind("PK\x05\x06") + 4096 < data.size(), path);
			return;
		}

		const auto files = zip.infolist();
		const auto oldFiles = old.infolist();
		CHECK(files.size() == oldFiles.size(), path);
		if (!loaded || files.size() != oldFiles.size())
			return;

		for (size_t i = 0; i < files.size(); ++i)
		{
			const std::string& name = files[i].filename;
			CHECK(name == oldFiles[i].filename, name);
			CHECK(files[i].file_size == oldFiles[i].file_size && files[i].compress_size == oldFiles[i].compress_size && files[i].crc == oldFiles[i].crc, name);

			const Content content = read(zip, name);
			CHECK(content.data.size() <= files[i].file_size, name);
			if (damaged)
			{
				const mz_ulong crc = mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const mz_uint8*>(content.data.data()), content.data.size());
				CHECK(!content.success || content.data.empty() || crc == files[i].crc, name);
				continue;
			}
			CHECK(content == read(old, name), name);
			CHECK(zip.getFileCrc(name) == old.getFileCrc(name), name);
			CHECK(zip.getFileMd5(name) == old.getFileMd5(name), name);
			testExtract(zip, old, name);
		}
		if (!damaged)
			CHECK(zip.getAllFilesMd5() == old.getAllFilesMd5(), path);

		CHECK(zip.getFileCrc("none").empty() && zip.getFileMd5("none").empty() && !zip.extract("none", folder), path);
	}

	void testArchives()
	{
		const std::string path = folder + "/archive.zip";
		const std::string damagedPath = folder + "/damaged.zip";
		for (int i = 0; i < 150; ++i)
		{
			std::vector<Entry> entries;
			for (size_t count = generator() % 12; count > 0; --count)
			{
				static const std::vector<size_t> SIZES = { 0, 1, 300, 5000, 40000, 200000 };
				const mz_uint utf8 = generator() % 2 ? 0 : MZ_ZIP_FLAG_ASCII_FILENAME;   // that is, no UTF-8 flag
				entries.push_back({ randomName(count), randomContent(generator() % (1 + SIZES[generator() % SIZES.size()])), static_cast<mz_uint>(generator() % 11) | utf8 });
				if (entries.back().name.ends_with("/"))
					entries.back().content.clear();
			}

			writeZip(path, entries, i % 3 == 0 ? MZ_ZIP_FLAG_WRITE_ZIP64 : 0);
			if (i % 4 == 0)   // what some tools add at the end
				std::ofstream(path, std::ios::binary | std::ios::app) << std::string(generator() % 70000, 'x');

			compare(path, false);

			const std::string data = readFile(path);
			for (int j = 0; j < 40; ++j)
			{
				std::string damaged = data;
				if (j % 8 == 0)
					damaged.resize(generator() % (damaged.size() + 1));
				for (size_t count = 1 + generator() % 4; count > 0 && !damaged.empty(); --count)
				{
					// mostly in the headers, at the end
					const size_t range = generator() % 3 ? std::min<size_t>(damaged.size(), 800) : damaged.size();
					damaged[damaged.size() - 1 - generator() % range] = static_cast<char>(generator() % 2 ? generator() : 0xFF);
				}
				writeFile(damagedPath, damaged);
				compare(damagedPath, true);
			}
		}
	}

	void testSpecialCases()
	{
		for (const std::string path : { folder, folder + "/none", std::string(), std::string("/dev/null") })
		{
			Utils::Zip::ZipFile zip;
			Reference::Zip::ZipFile old;
			CHECK(!zip.load(path) && !old.load(path), path);
			CHECK(zip.namelist().empty() && zip.getAllFilesMd5().empty() && !read(zip, "a").success, path);
		}

		// what the old code did wrong
		const std::string path = folder + "/names.zip";
		const std::string longName(600, 'n');
		writeZip(path, { { "Game.txt", "one", 0 }, { "game.txt", "two", 0 }, { longName, "long", 0 } });
		Utils::Zip::ZipFile zip;
		CHECK(zip.load(path) && zip.load(path), path);
		CHECK(read(zip, "Game.txt").data == "one" && read(zip, "game.txt").data == "two", path);
		CHECK(read(zip, "GAME.TXT").data == "one", path);
		CHECK(read(zip, longName).data == "long" && zip.namelist()[2] == longName, path);

		// a callback can stop the reading
		CHECK(!zip.readBuffered("Game.txt", [](void*, uint64_t, const void*, size_t) -> size_t { return 0; }, nullptr), path);

		CHECK(!zip.load(folder + "/none") && zip.namelist().empty(), path);
	}

	void testGzip()
	{
		for (int i = 0; i < 1500; ++i)
		{
			const std::string content = randomContent(generator() % (i % 10 ? 3000 : 100000));
			size_t length = 0;
			void* data = tdefl_compress_mem_to_heap(content.data(), content.size(), &length, static_cast<int>(tdefl_create_comp_flags_from_zip_params(i % 10, -15, i % 5)));
			std::string gzip("\x1F\x8B\x08\0\0\0\0\0\0\x03", 10);
			if (i % 4 == 1)
			{
				gzip[3] = 0x1E;
				gzip += std::string("\x03\0abc", 5) + std::string("name\0comment\0zz", 15);
			}
			gzip += std::string(static_cast<const char*>(data), length) + std::string(8, 'e');
			mz_free(data);

			std::string output;
			CHECK(Utils::Zip::ZipFile::gunzip(gzip, output) && output == content, std::to_string(i));

			for (int j = 0; j < 5; ++j)
			{
				std::string oldOutput;
				const std::string cut = gzip.substr(0, generator() % gzip.size());
				output.clear();
				CHECK(Utils::Zip::ZipFile::gunzip(cut, output) == Reference::Zip::ZipFile::gunzip(cut, oldOutput), std::to_string(i));
				CHECK(output == oldOutput, std::to_string(i));

				// miniz does not always stop with such data
				std::string damaged = gzip;
				damaged[generator() % std::min<size_t>(damaged.size(), 60)] = static_cast<char>(generator());
				Utils::Zip::ZipFile::gunzip(damaged, output);
			}
		}
	}
}

int main()
{
	folder = (std::filesystem::temp_directory_path() / ("es-zip-parity-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);
	testArchives();
	testSpecialCases();
	testGzip();
	std::filesystem::remove_all(folder);

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
