// Compares the hashes computed in Rust, through the classes ES uses, with the C++ code they replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/Sha256.h"
#include "reference/md5.h"
#include "utils/Sha256.h"
#include "utils/md5.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <string>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, line, expression);
			++failures;
		}
	}

#define CHECK(x) check((x), #x, __LINE__)

	std::mt19937 generator(20261222);   // always the same data, so a failure can be reproduced

	std::string randomData(size_t size)
	{
		std::string data(size, '\0');
		std::generate(data.begin(), data.end(), [] { return static_cast<char>(generator()); });
		return data;
	}

	void compare(const std::string& data)
	{
		CHECK(MD5(data).hexdigest() == ReferenceMD5(data).hexdigest());
		CHECK(Utils::Sha256::ofString(data) == Utils::ReferenceSha256::ofString(data));

		// the same data in random pieces, empty ones included
		MD5 md5;
		ReferenceMD5 referenceMd5;
		Utils::Sha256 sha;
		Utils::ReferenceSha256 referenceSha;
		for (size_t start = 0; start < data.size();)
		{
			const size_t size = std::min<size_t>(generator() % 200, data.size() - start);
			md5.update(data.data() + start, static_cast<MD5::size_type>(size));
			referenceMd5.update(data.data() + start, static_cast<ReferenceMD5::size_type>(size));
			sha.update(data.data() + start, size);
			referenceSha.update(data.data() + start, size);
			start += size;
		}
		CHECK(md5.finalize().hexdigest() == referenceMd5.finalize().hexdigest());
		CHECK(sha.hexDigest() == referenceSha.hexDigest());
	}

	void testBehaviour()
	{
		MD5 md5;
		md5.update("ab", 2);
		CHECK(md5.hexdigest().empty());   // not finalized

		MD5 copy = md5;   // a copy goes on by itself
		copy.update("c", 1);
		CHECK(copy.finalize().hexdigest() == "900150983cd24fb0d6963f7d28e17f72");
		CHECK(copy.finalize().hexdigest() == "900150983cd24fb0d6963f7d28e17f72");
		CHECK(md5.finalize().hexdigest() == ReferenceMD5(std::string("ab")).hexdigest());

		std::ostringstream stream;
		stream << copy;
		CHECK(stream.str() == copy.hexdigest());

		MD5 empty;
		empty.update(static_cast<const char*>(nullptr), 0);
		CHECK(empty.finalize().hexdigest() == "d41d8cd98f00b204e9800998ecf8427e");
	}

	void testFiles()
	{
		const auto folder = std::filesystem::temp_directory_path() / ("es-hash-tests-" + std::to_string(generator()) + "-" + std::to_string(std::random_device{}()));
		std::filesystem::create_directory(folder);

		for (const size_t size : { 0, 1, 65535, 65536, 65537, 300000 })
		{
			const std::string path = (folder / ("\xC3\xA9t\xC3\xA9 \xFF " + std::to_string(size))).string();   // not valid UTF-8
			std::ofstream(path, std::ios::binary) << randomData(size);
			CHECK(!Utils::Sha256::ofFile(path).empty());
			CHECK(Utils::Sha256::ofFile(path) == Utils::ReferenceSha256::ofFile(path));
		}

		for (const std::string& path : { std::string(), folder.string(), (folder / "missing").string() })
		{
			CHECK(Utils::Sha256::ofFile(path).empty());
			CHECK(Utils::ReferenceSha256::ofFile(path).empty());
		}

		std::filesystem::remove_all(folder);
	}
}   // namespace

int main()
{
	// every length around the 64 byte blocks and their padding
	for (size_t size = 0; size <= 520; ++size)
		compare(randomData(size));

	for (int i = 0; i < 200; ++i)
		compare(randomData(generator() % 100000));

	testBehaviour();
	testFiles();

	if (failures == 0)
		std::printf("Hash parity tests passed\n");

	return failures == 0 ? 0 : 1;
}
