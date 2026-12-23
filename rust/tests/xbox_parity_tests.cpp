// Compares the EEPROM of the Xbox changed by Rust with the C++ code it replaced (reference/). Built with
// -DES_TESTS=ON, run with ctest.

#include "reference/XemuEeprom.h"
#include "xemu/XemuEeprom.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <unistd.h>

namespace
{
	namespace fs = std::filesystem;
	namespace now = es::launcher::xemu;
	namespace old = es::launcher::reference::xemu;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::string readFile(const fs::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(file)), {});
	}

	std::string randomEeprom(std::mt19937_64& generator)
	{
		const size_t sizes[] = { 256, 256, 256, 256, 255, 0, 300 };
		std::string eeprom(sizes[generator() % 7], '\xFF');   // full numbers give many carries
		if (generator() % 4 != 0)
			for (char& byte : eeprom)
				byte = static_cast<char>(generator());
		return eeprom;
	}
}   // namespace

int main()
{
	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced
	const fs::path folder = fs::temp_directory_path() / ("es-xbox-parity-" + std::to_string(getpid()));
	const fs::path file = folder / "a.bin";
	const fs::path reference = folder / "b.bin";
	fs::create_directories(folder);

	const char* languages[] = { "en", "ja", "de", "fr", "es", "it", "ko", "zh", "pt", "auto", "", "FR", "fr_FR" };
	for (int i = 0; i < 2000; ++i)
	{
		const std::string language = languages[generator() % 13];
		CHECK(now::languageCode(language) == old::languageCode(language), language);

		const std::string eeprom = randomEeprom(generator);
		const fs::perms rights = generator() % 2 == 0 ? fs::perms(0600) : fs::perms(0644);
		for (const fs::path& path : { file, reference })
		{
			std::ofstream(path, std::ios::binary) << eeprom;
			fs::permissions(path, rights);
		}
		CHECK(now::patchEepromLanguage(file, language) == old::patchEepromLanguage(reference, language), language);
		CHECK(readFile(file) == readFile(reference), language);
		CHECK(fs::status(file).permissions() == rights, language);
	}
	CHECK(!now::patchEepromLanguage(folder / "missing", "fr"), "missing");
	fs::remove_all(folder);

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
