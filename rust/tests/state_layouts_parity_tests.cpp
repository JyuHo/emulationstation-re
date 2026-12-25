// Compares the places of the saved states and the commands that start them with the ones of the C++ code that was
// replaced (reference/), on made-up files. Built with -DES_TESTS=ON, run with ctest.

#include "SaveStateLayouts.h"
#include "es_rust.h"
#include "reference/OldSaveStates.h"
#include "utils/RustText.h"
#include "utils/XmlDocument.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 5)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for %s\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261224);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	bool oneIn(size_t count)
	{
		return generator() % count == 0;
	}

	std::string randomEmulatorName()
	{
		return pick({ "libretro", "libretro", "pcsx2", "dolphin", "duckstation", "ppsspp", "mupen64plus", "azahar", "other" });
	}

	std::string randomCoreName()
	{
		return pick({ "a", "b", "c", "pcsx2" });
	}

	// An attribute or an element, that can be left out
	void addValue(std::string& attributes, std::string& elements, const std::string& name, const std::string& value)
	{
		if (oneIn(2))
			attributes += " " + name + "=\"" + value + "\"";
		else if (oneIn(2))
			elements += "<" + name + ">" + value + "</" + name + ">";
	}

	std::string randomCore()
	{
		std::string attributes;
		std::string elements;
		addValue(attributes, elements, "name", randomCoreName());
		addValue(attributes, elements, "enabled", pick({ "true", "false", "" }));
		addValue(attributes, elements, "system", pick({ "psx", "n64", "" }));
		addValue(attributes, elements, "directory", pick({ "mine", "{{system}}/x", "" }));
		return "<core" + attributes + ">" + elements + "</core>";
	}

	std::string randomEmulator()
	{
		std::string attributes = oneIn(20) ? "" : " name=\"" + randomEmulatorName() + "\"";
		std::string elements;
		addValue(attributes, elements, "enabled", pick({ "true", "true", "false", "" }));
		addValue(attributes, elements, "directory", pick({ "{{system}}/{{core}}", "{{system}}/{{emulator}}/{{core}}", "x", "" }));
		addValue(attributes, elements, "defaultCoreDirectory", pick({ "{{system}}", "" }));
		for (const char* name : { "file", "image", "autosave_file", "autosave_image" })
			addValue(attributes, elements, name, pick({ "{{romfilename}}.state{{slot}}", "x &amp; y", "" }));
		for (const char* name : { "romGroup", "slotGroup", "extraGroup", "firstslot" })
			addValue(attributes, elements, name, pick({ "0", "1", "3", "-1", "2x", "" }));
		for (const char* name : { "nofileextension", "autosave", "incremental" })
			addValue(attributes, elements, name, pick({ "true", "false", "1", "" }));
		addValue(attributes, elements, "gameKey", pick({ "rom", "ps2", "" }));
		for (size_t count = generator() % 4; count > 0; --count)
			elements += randomCore();
		return "<emulator" + attributes + ">" + elements + "</emulator>";
	}

	SaveStateLayouts::System randomSystem()
	{
		SaveStateLayouts::System system = { pick({ "psx", "n64", "wii" }), randomEmulatorName(), randomCoreName(), {} };
		for (size_t count = generator() % 5; count > 0; --count)
		{
			SaveStateLayouts::Emulator emulator = { randomEmulatorName(), {} };
			for (size_t cores = generator() % 4; cores > 0; --cores)
				emulator.cores.push_back(randomCoreName());
			system.emulators.push_back(emulator);
		}
		return system;
	}

	template <typename Layouts>
	std::string describe(const Layouts& layouts)
	{
		std::string text;
		for (const auto& layout : layouts)
		{
			for (const std::string& part : { layout->emulator, layout->core, layout->gameKey, layout->directory, layout->file, layout->image, layout->autosave_file, layout->autosave_image })
				text += part + "|";
			for (const int number : { layout->romGroup, layout->slotGroup, layout->extraGroup, layout->firstslot, int(layout->nofileextension), int(layout->autosave), int(layout->incremental), int(layout->racommands) })
				text += std::to_string(number) + "|";
			text += "\n";
		}
		return text;
	}

	void testLayouts()
	{
		size_t count = 0;
		for (int i = 0; i < 20000; ++i)
		{
			std::string xml = "<savestates>";
			for (size_t emulators = generator() % 5; emulators > 0; --emulators)
				xml += randomEmulator();
			xml += "</savestates>";

			Utils::Xml::Document document;
			std::string error;
			CHECK(document.parse(xml, error), xml);
			const Utils::Xml::Node list = oneIn(5) ? Utils::Xml::Node() : document.root().child("savestates");
			const SaveStateLayouts::System system = randomSystem();
			const std::string now = describe(SaveStateLayouts::read(system, list));
			const std::string before = describe(OldStates::getSaveStateConfigs(system, list));
			CHECK(now == before, xml + "\n" + now + "---\n" + before);
			count += now.empty() ? 0 : 1;
		}
		std::printf("%zu systems with states\n", count);
		CHECK(count > 10000, "the made-up files");
	}

	void testCommands()
	{
		for (int i = 0; i < 50000; ++i)
		{
			const std::string command = pick({ "run", "" }) + pick({ " -emulator libretro", " -emulator   x", " -emulator", "" }) + pick({ " -core a_b", " -core  c", " -core", "" }) + pick({ " -rom \"/a b.zip\"", "" });
			const std::string file = pick({ "/states/a b.state1", "" });
			const std::string emulator = pick({ "pcsx2", "" });
			const std::string core = pick({ "core", "" });
			EsStateStart start = {};
			start.file = Utils::RustText::view(file);
			start.emulator = Utils::RustText::view(emulator);
			start.core = Utils::RustText::view(core);
			start.slot = std::vector<int>{ -99, -2, -1, 0, 1, 12 }[generator() % 6];
			start.nextSlot = std::vector<int>{ -99, 0, 1, 13 }[generator() % 4];
			start.changesEmulator = oneIn(2);
			start.isRetroArch = oneIn(2);
			start.canIncrement = oneIn(2);
			start.increments = oneIn(2);
			start.usesCurrentSlot = oneIn(2);

			std::string now;
			es_state_command(Utils::RustText::view(command), &start, &now, Utils::RustText::append);
			const std::string before = OldStates::command(command, start, file, emulator, core);
			CHECK(now == before, now + " | " + before);
		}
	}
}   // namespace

int main()
{
	testLayouts();
	testCommands();
	std::printf(failures == 0 ? "all tests passed\n" : "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
