// Tests of the reading of es_features.cfg and of the es_features_*.cfg that change it.
#include "CustomFeatures.h"
#include "es_rust_system_files.h"
#include "Log.h"
#include "Paths.h"
#include "SystemConfigAdditions.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

// What the tested code needs from the rest of ES
namespace
{
	std::string folder;
}

LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;
Log::Log(LogLevel level)
    : mLevel(level) {}
Log::~Log() = default;

std::ostringstream& Log::stream()
{
	static std::ostringstream stream;
	return stream;
}

Paths* Paths::_instance = nullptr;

Paths::Paths()
{
	mConfigPath = folder;
	mEmulationStationPath = folder;
}

std::string Paths::findSystemFile(const std::string& fileName)
{
	return folder + "/" + fileName;
}

std::string Utils::FileSystem::getFileName(const std::string& path)
{
	return std::filesystem::path(path).filename().string();
}

// All the folders of the configuration are the same one here
std::vector<std::string> SystemConfigFile::findAdditions(const std::string& prefix)
{
	const EsText only = Utils::RustText::view(folder);
	std::vector<std::string> files;
	es_system_additions({ &only, 1 }, Utils::RustText::view(prefix), false, &files, Utils::RustText::addItem);
	return files;
}

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line)
	{
		if (condition)
			return;

		++failures;
		std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, line, expression);
	}

#define CHECK(x) check((x), #x, __LINE__)

	void write(const std::string& name, const std::string& text)
	{
		std::ofstream(folder + "/" + name) << text;
	}

	void testFeatures()
	{
		CHECK(!CustomFeatures::loadEsFeaturesFile() && !CustomFeatures::FeaturesLoaded);

		write("es_features.cfg", R"(<features>
  <sharedFeatures>
    <feature name="RATIO" value="ratio"><choice name="4/3"/><choice name="Full screen"/></feature>
    <feature name="REWIND" value="rewind" submenu="GAME"><choice name="On" value="1"/></feature>
  </sharedFeatures>
  <globalFeatures>
    <sharedFeature value="rewind" submenu="" order="2"/>
    <feature name="Vertical sync"><choice name="On" value="1"/></feature>
  </globalFeatures>
  <emulator name="libretro, other" features="ratio, netplay">
    <cores><core name="snes9x" features="rewind"><system name="snes" features="cheevos"/></core></cores>
  </emulator>
</features>)");
		CHECK(CustomFeatures::loadEsFeaturesFile() && CustomFeatures::FeaturesLoaded);
		CHECK(CustomFeatures::SharedFeatures.size() == 2);
		CHECK(CustomFeatures::SharedFeatures[0].choices[1].value == "Full_screen");
		CHECK(CustomFeatures::GlobalFeatures.size() == 2);
		CHECK(CustomFeatures::GlobalFeatures[0].value == "Vertical_sync");
		CHECK(CustomFeatures::GlobalFeatures[1].submenu.empty());   // an empty attribute replaces the shared one

		CHECK(CustomFeatures::EmulatorFeatures.size() == 2);
		const EmulatorData& emulator = CustomFeatures::EmulatorFeatures["other"];
		CHECK(emulator.features == EmulatorFeatures::netplay);
		CHECK(emulator.customFeatures.size() == 1 && emulator.customFeatures[0].name == "RATIO");
		CHECK(emulator.cores.size() == 1 && emulator.cores[0].customFeatures.hasFeature("rewind"));
		CHECK(emulator.cores[0].systemFeatures[0].features == EmulatorFeatures::cheevos);
	}

	// A feature of an additional file replaces the one with the same value
	void testAdditionalFile()
	{
		write("es_features_mine.cfg", R"(<features>
  <sharedFeatures><feature name="MY RATIO" value="ratio"><choice name="16/9"/></feature></sharedFeatures>
  <globalFeatures><feature name="My sync" value="Vertical_sync"><choice name="Off" value="0"/></feature></globalFeatures>
  <emulator name="mine" features="ratio"/>
</features>)");
		CHECK(CustomFeatures::loadEsFeaturesFile() && CustomFeatures::SharedFeatures.size() == 2);
		const auto& ratio = CustomFeatures::EmulatorFeatures["mine"].customFeatures;
		CHECK(ratio.size() == 1 && ratio[0].name == "MY RATIO" && ratio[0].choices.size() == 1);
		CHECK(CustomFeatures::EmulatorFeatures["other"].customFeatures[0].name == "MY RATIO");

		// the old global feature had its value from its name: it has no value to compare, so both stay
		CHECK(CustomFeatures::GlobalFeatures.size() == 3);
	}

	void testDamagedFile()
	{
		write("es_features_mine.cfg", "<features><sharedFeatures>");
		CHECK(CustomFeatures::loadEsFeaturesFile() && CustomFeatures::SharedFeatures[0].name == "RATIO");
		write("es_features.cfg", "<other/>");
		CHECK(!CustomFeatures::loadEsFeaturesFile() && !CustomFeatures::FeaturesLoaded);
	}
}   // namespace

int main()
{
	folder = (std::filesystem::temp_directory_path() / ("es-custom-features-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);
	testFeatures();
	testAdditionalFile();
	testDamagedFile();
	std::filesystem::remove_all(folder);

	if (failures == 0)
		std::puts("custom features tests passed");
	return failures == 0 ? 0 : 1;
}
