// Compares the reading of the files es_features*.cfg with the one of the C++ code that was replaced (reference/), on
// made-up files and on the one of ES, given as an argument. Built with -DES_TESTS=ON, run with ctest.

#include "CustomFeatures.h"
#include "es_rust_system_files.h"
#include "Log.h"
#include "Paths.h"
#include "reference/OldCustomFeatures.h"
#include "SystemConfigAdditions.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <random>
#include <string>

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

std::string Utils::FileSystem::getExtension(const std::string& path, bool)
{
	return std::filesystem::path(path).extension().string();
}

// All the folders of the configuration are the same one here
std::vector<std::string> SystemConfigFile::findAdditions(const std::string& prefix)
{
	const EsText only = Utils::RustText::view(folder);
	std::vector<std::string> files;
	es_system_additions({ &only, 1 }, Utils::RustText::view(prefix), false, &files, Utils::RustText::addItem);
	return files;
}

Utils::FileSystem::stringList Utils::FileSystem::getDirContent(const std::string& path, bool, bool)
{
	stringList list;
	for (const auto& entry : std::filesystem::directory_iterator(path))
		list.push_back(entry.path().string());
	return list;
}

namespace
{
	std::mt19937_64 generator(20261224);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	// Some of these attributes
	std::string attributes(std::initializer_list<const char*> list)
	{
		std::string result;
		for (const char* attribute : list)
			if (generator() % 4 == 0)
				result += std::string(" ") + attribute;
		return result;
	}

	std::string randomFeature()
	{
		std::string feature = pick({ "<feature", "<feature", "<sharedFeature", "<other" });
		feature += pick({ " name=\"A b\"", " name=\"Ratio\"", " name=\"save\"", " name=\"C\"", " name=\"\"", "" });
		feature += pick({ "", " value=\"ratio\"", " value=\"autosave\"", " value=\"rewind\"", " value=\"A_b\"", " value=\"\"" });
		feature += attributes({ "submenu=\"S\"", "submenu=\"\"", "preset=\"p\"", "preset-parameters=\"1:2\"", "group=\"G &amp; g\"", "order=\"2\"", "order=\"-1x\"", "requires=\"r\"", "description=\"d\"" }) + ">";
		for (size_t count = generator() % 3; count > 0; --count)
			feature += pick({ "<choice name=\"On off\"/>", "<choice name=\"1\" value=\"\"/>", "<choice value=\"x\"/>", "<!-- note -->", "text" });
		return feature + "</" + feature.substr(1, feature.find_first_of(" >") - 1) + ">";
	}

	std::string randomFeatures(size_t most)
	{
		std::string features;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			features += randomFeature();
		return generator() % 4 == 0 ? "<features>" + features + "</features>" : features;
	}

	std::string randomList()
	{
		return pick({ "", "", " features=\"\"", " features=\"ratio, netplay\"", " features=\"rewind,autosave ,A_b\"", " features=\"padtokeyboard,smooth,joystick2pad,unknown\"", " features=\"cheevos,videofilters,decoration\"" });
	}

	std::string randomSystems()
	{
		std::string systems;
		for (size_t count = generator() % 3; count > 0; --count)
			systems += "<system" + pick({ " name=\"gb\"", " name=\"nes, gb\"", " name=\"a,,a\"", "" }) + randomList() + ">" + randomFeatures(1) + "</system>";
		return generator() % 2 == 0 ? "<systems>" + systems + "</systems>" : systems;
	}

	std::string randomEmulator()
	{
		std::string cores;
		for (size_t count = generator() % 3; count > 0; --count)
			cores += "<core" + pick({ " name=\"x\"", " name=\"y, x\"", " name=\"z\"", "" }) + randomList() + ">" + randomFeatures(2) + randomSystems() + "</core>";
		if (generator() % 2 == 0)
			cores = "<cores>" + cores + "</cores>";
		return "<emulator" + pick({ " name=\"libretro\"", " name=\"one, two\"", " name=\"two\"", " name=\"\"", "" }) + randomList() + ">" + randomFeatures(2) + cores + randomSystems() + "</emulator>";
	}

	std::string randomFile()
	{
		if (generator() % 40 == 0)
			return pick({ "", "<features><emulator", "<other/>" });
		std::string file = "<features>";
		for (const char* group : { "sharedFeatures", "globalFeatures" })
			if (generator() % 5 != 0)
				file += std::string("<") + group + ">" + randomFeatures(5) + "</" + group + ">";
		for (size_t count = generator() % 4; count > 0; --count)
			file += randomEmulator();
		return file + "</features>";
	}

	template <typename Features>
	std::string describe(const Features& features)
	{
		std::string text;
		for (const auto& feature : features)
		{
			for (const std::string& part : { feature.name, feature.value, feature.description, feature.submenu, feature.preset, feature.preset_parameters, feature.group, feature.requiredSetting, std::to_string(feature.order) })
				text += part + "|";
			for (const auto& choice : feature.choices)
				text += choice.name + "=" + choice.value + ";";
			text += "\n";
		}
		return text;
	}

	template <typename Data>
	std::string describeData(const Data& data)
	{
		return "[" + data.name + "] " + std::to_string(data.features) + "\n" + describe(data.customFeatures);
	}

	// All that was read, by the old code or by the new one
	template <typename Features>
	std::string load()
	{
		std::string text = std::to_string(Features::loadEsFeaturesFile()) + std::to_string(Features::FeaturesLoaded);
		text += "shared\n" + describe(Features::SharedFeatures) + "global\n" + describe(Features::GlobalFeatures);
		for (const auto& [name, emulator] : Features::EmulatorFeatures)
		{
			text += name + "\n" + describeData(emulator);
			for (const auto& system : emulator.systemFeatures)
				text += "system " + describeData(system);
			for (const auto& core : emulator.cores)
			{
				text += "core " + describeData(core);
				for (const auto& system : core.systemFeatures)
					text += "core system " + describeData(system);
			}
		}
		return text;
	}

	int failures = 0;

	size_t compare(const std::string& files)
	{
		const std::string now = load<CustomFeatures>();
		const std::string before = load<OldFeatures::CustomFeatures>();
		if (now != before && ++failures <= 3)
			std::fprintf(stderr, "different for %s\n--- now\n%s\n--- before\n%s\n", files.c_str(), now.c_str(), before.c_str());
		return now.size();
	}
}   // namespace

int main(int count, char** arguments)
{
	struct TempFolder
	{
		std::string path;
		~TempFolder()
		{
			std::error_code error;
			std::filesystem::remove_all(path, error);
		}
	};

	std::string pattern = (std::filesystem::temp_directory_path() / "es-emulator-features-XXXXXX").string();
	if (mkdtemp(pattern.data()) == nullptr)
		return 1;
	const TempFolder temp{ pattern };
	folder = temp.path;

	size_t size = 0;
	for (int i = 0; i < 5000; ++i)
	{
		std::string files;
		for (const char* file : { "/es_features.cfg", "/es_features_a.cfg", "/es_features_b.cfg" })
		{
			const std::string content = randomFile();
			std::ofstream(folder + file, std::ios::binary) << content;
			files += content + "\n";
		}
		size += compare(files);
	}
	std::printf("%zu bytes read\n", size);
	if (size < 5000 * 200)
		++failures;   // the made-up files are not varied enough

	if (count > 1)
	{
		std::filesystem::copy_file(arguments[1], folder + "/es_features.cfg", std::filesystem::copy_options::overwrite_existing);
		size = compare("the file of ES");
		std::printf("%zu bytes read in the file of ES\n", size);
		if (size < 10000)
			++failures;
	}

	std::printf(failures == 0 ? "all tests passed\n" : "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
