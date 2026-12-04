// Unit tests for the emulator/core picked when a save state is launched.
// Built with -DES_TESTS=ON, run with ctest.

#include "SaveStateSelection.h"
#include "SaveStateConfigFile.h"

#include <cstdio>
#include <string>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, const char* file, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", file, line, expression);
			++failures;
		}
	}

#define CHECK(x) check((x), #x, __FILE__, __LINE__)

	void testDefaultConfigKeepsCurrentEmulator()
	{
		SaveStateConfig config;

		CHECK(!SaveStateSelection::hasExplicitEmulator(&config));
		CHECK(SaveStateSelection::emulatorFor("libretro", &config) == "libretro");
		CHECK(SaveStateSelection::coreFor("genesis_plus_gx", &config) == "genesis_plus_gx");
	}

	void testExplicitEmulatorWins()
	{
		SaveStateConfig config;
		config.emulator = "pcsx2";
		config.core = "";

		CHECK(SaveStateSelection::hasExplicitEmulator(&config));
		CHECK(SaveStateSelection::emulatorFor("libretro", &config) == "pcsx2");
		CHECK(SaveStateSelection::coreFor("genesis_plus_gx", &config).empty());
	}

	void testExplicitCoreWins()
	{
		SaveStateConfig config;
		config.emulator = "libretro";
		config.core = "genesis_plus_gx";

		CHECK(SaveStateSelection::emulatorFor("libretro", &config) == "libretro");
		CHECK(SaveStateSelection::coreFor("picodrive", &config) == "genesis_plus_gx");
	}

	void testNullConfig()
	{
		CHECK(!SaveStateSelection::hasExplicitEmulator(nullptr));
		CHECK(SaveStateSelection::emulatorFor("libretro", nullptr) == "libretro");
		CHECK(SaveStateSelection::coreFor("genesis_plus_gx", nullptr) == "genesis_plus_gx");
	}
}   // namespace

int main()
{
	testDefaultConfigKeepsCurrentEmulator();
	testExplicitEmulatorWins();
	testExplicitCoreWins();
	testNullConfig();

	if (failures)
		std::fprintf(stderr, "%d check(s) failed\n", failures);
	else
		std::printf("save state selection tests passed\n");
	return failures ? 1 : 0;
}
