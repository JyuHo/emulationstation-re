// Compares the merging of the system files with the old code on pugixml. Built with -DES_TESTS=ON, run with ctest.

#include "Log.h"
#include "SystemConfigFile.h"
#include "SystemConfigMerge.h"
#include "utils/FileSystemUtil.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <pugixml/src/pugixml.hpp>
#include <random>
#include <string>
#include <unistd.h>

// What the tested code needs from the rest of ES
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

std::string Utils::FileSystem::getFileName(const std::string& path)
{
	return std::filesystem::path(path).filename().string();
}

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	// What SystemData::loadAdditionnalConfig did with each file
	void oldMerge(pugi::xml_node& srcSystems, pugi::xml_node systemList)
	{
		for (pugi::xml_node system = systemList.child("system"); system; system = system.next_sibling("system"))
		{
			if (!system.child("name"))
				continue;

			std::string name = system.child("name").text().get();
			if (name.empty())
				continue;

			bool found = false;

			for (pugi::xml_node& srcSystem : srcSystems.children())
			{
				if (std::string(srcSystem.name()) != "system")
					continue;

				std::string srcName = srcSystem.child("name").text().get();
				if (srcName != name)
					continue;

				found = true;

				for (pugi::xml_node& child : system.children())
				{
					std::string tag = child.name();
					if (tag == "name")
						continue;

					srcSystem.remove_child(tag.c_str());

					if (tag == "emulators" || !std::string(child.text().get()).empty())
						srcSystem.append_copy(child);
				}

				break;
			}

			if (!found)
				srcSystems.append_copy(system);
		}
	}

	std::string readFile(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string randomSystems()
	{
		std::string data = pick({ "", "<?xml version=\"1.0\"?>\n", "<!-- mine -->" }) + "<systemList>\n";
		for (size_t count = generator() % 5; count > 0; --count)
		{
			data += pick({ "<system>", "<system>", "<system theme=\"x\">", "<other>" });
			const std::string end = data.ends_with("<other>") ? "</other>" : "</system>";
			for (size_t tags = generator() % 7; tags > 0; --tags)
				data += pick({ "<name>gb</name>", "<name>snes</name>", "<name>psx</name>", "<name/>", "<path>~/ROMs/gb</path>", "<path/>", "<extension>.gb .GB\n.zip</extension>", "<command><![CDATA[%EMULATOR% \"%ROM%\" && x]]></command>", "<theme></theme>", "<fullname>Game &amp; Boy</fullname>",
				    "<emulators/>", "<emulators><emulator name=\"a\"/></emulators>", "<emulators>\n<emulator name=\"b\" command=\"&quot;x&quot;\"><cores><core default=\"true\">c</core><core>d</core></cores></emulator>\n<emulator name=\"e\"/></emulators>" });
			data += end + pick({ "", "\n", "<!-- x -->" });
		}
		return data + "</systemList>";
	}

	void testMerge(const std::string& folder)
	{
		const std::string path = folder + "/es_systems.cfg";
		const std::string additionalPath = folder + "/es_systems_x.cfg";
		int different = 0;
		for (int i = 0; i < 10000; ++i)
		{
			std::string data = randomSystems();
			std::ofstream(path, std::ios::binary) << data;
			Utils::Xml::Document document;
			pugi::xml_document old;
			Utils::Xml::Node systems = SystemConfigFile::read(document, path);
			old.load_file(path.c_str());
			pugi::xml_node oldSystems = old.child("systemList");
			CHECK(systems && oldSystems, data);

			for (size_t files = 1 + generator() % 3; files > 0; --files)
			{
				const std::string additional = randomSystems();
				std::ofstream(additionalPath, std::ios::binary) << additional;
				Utils::Xml::Document other;
				pugi::xml_document oldOther;
				SystemConfigFile::merge(systems, SystemConfigFile::read(other, additionalPath));
				oldOther.load_file(additionalPath.c_str());
				oldMerge(oldSystems, oldOther.child("systemList"));
				data += "\n+ " + additional;
			}

			document.save(path, true);
			old.save_file(additionalPath.c_str());
			const std::string result = readFile(path);
			CHECK(result == readFile(additionalPath), data);
			different += result.size() > 60 ? 1 : 0;
		}
		CHECK(different > 5000, "enough systems: " + std::to_string(different));
	}

	void testDamaged(const std::string& folder)
	{
		const std::string path = folder + "/es_systems.cfg";
		Utils::Xml::Document document;
		CHECK(!SystemConfigFile::read(document, folder + "/none"), path);
		for (const char* data : { "", "<systemList><system>", "<other/>", "text" })
		{
			std::ofstream(path, std::ios::binary) << data;
			CHECK(!SystemConfigFile::read(document, path), data);
		}
		std::ofstream(path, std::ios::binary) << "<systemList><system><name>gb</name></system></systemList>";
		Utils::Xml::Node systems = SystemConfigFile::read(document, path);
		SystemConfigFile::merge(systems, Utils::Xml::Node());
		CHECK(systems.children("system").size() == 1, path);
	}
}   // namespace

int main()
{
	const std::string folder = (std::filesystem::temp_directory_path() / ("es-systems-parity-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);
	testMerge(folder);
	testDamaged(folder);
	std::filesystem::remove_all(folder);

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
