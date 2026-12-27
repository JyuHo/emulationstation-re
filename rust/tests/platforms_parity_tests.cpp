// Compares the tables of the platforms with the ones of the C++ code that was replaced (reference/), entirely.
// Built with -DES_TESTS=ON, run with ctest.

#include "PlatformId.h"
#include "es_rust.h"
#include "reference/OldPlatforms.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <cstdio>
#include <string>

using namespace PlatformIds;

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 10)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for %s\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::string oldName(PlatformId id)
	{
		for (const auto& [name, known] : OldPlatforms::names())
			if (known == id)
				return name;
		return "unknown";
	}

	PlatformId oldPlatform(const std::string& name)
	{
		const auto it = OldPlatforms::names().find(Utils::String::toLower(name));
		return it != OldPlatforms::names().cend() ? it->second : PLATFORM_UNKNOWN;
	}

	std::string find(const std::map<PlatformId, std::string>& table, PlatformId id)
	{
		const auto it = table.find(id);
		return it != table.cend() ? it->second : "";
	}

	int find(const std::map<PlatformId, unsigned short>& table, PlatformId id)
	{
		const auto it = table.find(id);
		return it != table.cend() ? it->second : 0;
	}

	void testNames()
	{
		CHECK(getPlatformId(nullptr) == PLATFORM_UNKNOWN, "no name");
		for (const std::string name : { "", " snes", "SNES", "Snes", "INVALID", "nothing", "sn" })
			CHECK(getPlatformId(name.c_str()) == oldPlatform(name), name);
		for (const auto& [name, id] : OldPlatforms::names())
		{
			CHECK(getPlatformId(name.c_str()) == id, name);
			CHECK(getPlatformId(Utils::String::toUpper(name).c_str()) == id, name);
		}
	}

	void testPlatforms()
	{
		for (unsigned int number = 0; number <= PLATFORM_COUNT + 2; ++number)
		{
			const PlatformId id = static_cast<PlatformId>(number);
			const std::string text = std::to_string(number);
			CHECK(getPlatformName(id) == oldName(id), text);
			CHECK(getPlatformNumbers(Service::IGDB, id) == find(OldPlatforms::igdb(), id), text);
			CHECK(getPlatformNumbers(Service::HfsDB, id) == find(OldPlatforms::hfsDB(), id), text);
			CHECK(getPlatformNumbers(Service::GamesDB, id) == find(OldPlatforms::gamesDB(), id), text);
			const std::string onScreenScraper = getPlatformNumbers(Service::ScreenScraper, id);
			CHECK(Utils::String::toInteger(onScreenScraper) == find(OldPlatforms::screenScraper(), id), text);
			CHECK(onScreenScraper.empty() == (OldPlatforms::screenScraper().count(id) == 0), text);
			CHECK(isAnyPlatformKnown(Service::ScreenScraper, { PLATFORM_UNKNOWN, id }) == !onScreenScraper.empty(), text);
			CHECK(es_platform_console(number) == find(OldPlatforms::consoles(), id), text);
		}
	}

	bool wasHomeSystem(int system)
	{
		if (system < 0)
			return false;
		for (const auto& [platform, id] : OldPlatforms::hfsDB())
			if (platform != ARCADE && platform != NEOGEO && platform != MODEL3 && Utils::String::toInteger(id) == system)
				return true;
		return false;
	}

	void testSystems()
	{
		for (int system = -10; system < 300000; ++system)
			// The arcade was left out: TeknoParrot has the same number
			CHECK(es_hfsdb_is_home_system(system) == (wasHomeSystem(system) && system != 29794), std::to_string(system));
		for (int console = 0; console < 300; ++console)
			CHECK(es_console_uses_md5(console) == (OldPlatforms::consolesWithMd5().count(static_cast<unsigned short>(console)) > 0), std::to_string(console));

		CHECK(getArcadeSystems().size() == OldPlatforms::arcadeSystems().size(), "the count");
		auto old = OldPlatforms::arcadeSystems().cbegin();
		for (const ArcadeSystem& system : getArcadeSystems())
		{
			CHECK(system.number == old->first && system.shortName == old->second.first && system.name == old->second.second, system.name);
			++old;
		}
	}
}   // namespace

int main()
{
	testNames();
	testPlatforms();
	testSystems();
	std::printf(failures == 0 ? "all tests passed\n" : "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
