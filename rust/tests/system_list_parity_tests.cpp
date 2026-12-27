// Compares what is read of es_systems.cfg, and the order of the systems in the menu, with the C++ code that Rust
// replaced (reference/), on made-up systems and on the files given. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldSystems.h"

#include <cstdio>
#include <random>

namespace
{
	using OldSystems::System;
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261224);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	const std::string& pick(const std::vector<std::string>& list)
	{
		return list[below(list.size())];
	}

	void check(const std::string& old, const std::string& now, const std::string& what)
	{
		if (old != now && ++failures <= 10)
			printf("FAILED %s\n--- old\n%s\n--- new\n%s\n", what.c_str(), old.c_str(), now.c_str());
	}

	std::string joined(const auto& items)
	{
		std::string result;
		for (const std::string& item : items)
			result += "[" + item + "]";
		return result;
	}

	std::vector<std::string> strings(EsTexts texts)
	{
		std::vector<std::string> result;
		for (size_t i = 0; i < texts.count; i++)
			result.push_back(text(texts.items[i]));
		return result;
	}

	std::string described(const System& system)
	{
		const auto& md = system.md;
		std::string result = joined(std::vector<std::string>{ md.name, md.fullName, md.themeFolder, md.manufacturer, std::to_string(md.releaseYear), md.hardwareType, system.path, system.cmd, system.group });
		result += "\nextensions " + joined(system.extensions) + "\nplatforms ";
		for (const uint32_t platform : system.platformIds)
			result += std::to_string(platform) + " ";
		result += "\nunknown " + joined(system.unknownPlatforms);
		for (const auto& emulator : system.systemEmulators)
		{
			result += "\nemulator " + joined(std::vector<std::string>{ emulator.name, emulator.customCommandLine }) + joined(emulator.incompatibleExtensions);
			for (const auto& core : emulator.cores)
				result += "\n core " + joined(std::vector<std::string>{ core.name, core.customCommandLine }) + joined(core.incompatibleExtensions) + (core.netplay ? " netplay" : "") + (core.isDefault ? " default" : "");
		}
		return result;
	}

	System load(const Utils::Xml::Node& node)
	{
		System result;
		es_system_read(node.document(), node.index(), &result, [](void* out, const EsSystem* system)
		    {
			auto& data = *static_cast<System*>(out);
			data.md = { text(system->name), text(system->fullName), text(system->theme), text(system->manufacturer), system->year, text(system->hardware) };
			data.path = text(system->path);
			data.cmd = text(system->command);
			data.group = text(system->group);
			for (const std::string& extension : strings(system->extensions))
				data.extensions.insert(extension);
			data.platformIds = { system->platforms.items, system->platforms.items + system->platforms.count };
			data.unknownPlatforms = strings(system->unknownPlatforms); });
		es_system_emulators(
		    node.document(), node.index(), &result, [](void* out, const EsSystemEmulator* emulator)
		    { static_cast<System*>(out)->systemEmulators.push_back({ text(emulator->name), {}, text(emulator->command), strings(emulator->incompatibleExtensions) }); },
		    [](void* out, const EsSystemCore* core)
		    { static_cast<System*>(out)->systemEmulators.back().cores.push_back({ text(core->name), core->hasNetplay, core->isDefault, text(core->command), strings(core->incompatibleExtensions) }); });
		return result;
	}

	std::string randomList(const std::vector<std::string>& words)
	{
		std::string list;
		for (size_t i = below(5); i > 0; i--)
			list += pick(words) + pick({ " ", ",", ", ", "\n", "\t" });
		return list;
	}

	void addEmulator(Utils::Xml::Node parent)
	{
		static const std::vector<std::string> extensions = { ".zip", ".ZIP", ".7z", ".Sfc" };
		static const std::vector<std::string> answers = { "true", "false", "TRUE", "" };
		Utils::Xml::Node emulator = parent.appendChild(below(10) ? "emulator" : "other");
		if (below(8))
			emulator.addAttribute("name", pick({ "libretro", "mame", "" }));
		if (below(3) == 0)
			emulator.addAttribute("command", "run %ROM%");
		if (below(3) == 0)
			emulator.addAttribute("incompatible_extensions", randomList(extensions));
		Utils::Xml::Node cores = below(4) ? emulator.appendChild("cores") : emulator;
		for (size_t i = below(4); i > 0; i--)
		{
			Utils::Xml::Node core = cores.appendChild(below(10) ? "core" : "other");
			if (below(2))
				core.addAttribute("name", pick({ "snes9x", "bsnes", "" }));
			if (below(2))
				core.setText(pick({ "fceumm", "mgba" }));
			if (below(2))
				core.addAttribute("netplay", pick(answers));
			if (below(2))
				core.addAttribute("default", pick(answers));
			if (below(3) == 0)
				core.addAttribute("command", "core");
			if (below(3) == 0)
				core.addAttribute("incompatible_extensions", randomList(extensions));
		}
	}

	void testReading(int count)
	{
		for (int i = 0; i < count; i++)
		{
			Utils::Xml::Document doc;
			Utils::Xml::Node system = doc.root().appendChild("system");
			const auto add = [&system](const char* name, const std::string& value)
			{
				if (below(6))
					system.appendChild(name).setText(value);
			};
			add("name", pick({ "snes", "imageviewer", "" }));
			add("fullname", pick({ "Super Nintendo", "\xC3\x89t\xC3\xA9" }));
			add("manufacturer", pick({ "Nintendo", "" }));
			add("release", pick({ "1990", "abc", " 12", "-3" }));
			add("hardware", pick({ "console", "arcade" }));
			add("theme", pick({ "", "super" }));
			add("path", pick({ "~/roms", "/roms/snes" }));
			add("command", "run");
			add("group", pick({ "", "nintendo" }));
			add("extension", randomList({ ".zip", ".ZIP", ".7z", ".Sfc", "sfc" }));
			add("platform", randomList({ "snes", "SNES", "nes", "arcade", "unknown", "invalid", "no", "ignore", "neogeo", "mame", "gb" }));
			Utils::Xml::Node emulators = below(4) ? system.appendChild("emulators") : system;
			for (size_t emulator = below(4); emulator > 0; emulator--)
				addEmulator(emulators);
			check(described(OldSystems::load(system)), described(load(system)), "system " + std::to_string(i));
		}
	}

	std::string names(const std::vector<const System*>& systems)
	{
		std::string result;
		for (const System* system : systems)
			result += system->md.name + "/" + system->md.hardwareType + "/" + std::to_string(system->md.releaseYear) + " ";
		return result;
	}

	std::vector<const System*> sorted(const std::vector<const System*>& systems, const std::string& sort, bool hasManufacturers, bool hasAllSystems)
	{
		std::vector<EsSortedSystem> list;
		for (const System* system : systems)
			list.push_back({ view(system->md.name), view(system->md.fullName), view(system->md.manufacturer), view(system->md.hardwareType), system->md.releaseYear, system->collection });
		std::vector<uint32_t> places(systems.size());
		es_system_order({ list.data(), list.size() }, view(sort), hasManufacturers, hasAllSystems, places.data());
		std::vector<const System*> result;
		for (const uint32_t place : places)
			result.push_back(systems[place]);
		return result;
	}

	void testOrder(const std::vector<System>& all, const std::string& what)
	{
		std::vector<const System*> systems;
		for (const System& system : all)
			systems.push_back(&system);
		for (const char* sort : { "", "alpha", "manufacturer", "hardware", "hardware-year", "releaseDate", "subgroup" })
			for (const bool hasManufacturers : { false, true })
				for (const bool hasAllSystems : { false, true })
				{
					std::vector<const System*> old = systems;
					OldSystems::sortSystems(old, sort, hasManufacturers, hasAllSystems);
					check(names(old), names(sorted(systems, sort, hasManufacturers, hasAllSystems)), what + ", " + sort);
				}
	}

	void testOrders(int count)
	{
		for (int i = 0; i < count; i++)
		{
			std::vector<System> systems(below(40));
			for (System& system : systems)
			{
				system.md.name = below(12) ? pick({ "snes", "SNES", "nes", "gb", "gba", "psx", "neogeo" }) + std::to_string(below(9)) : pick({ "retropie", "retrobat" });
				system.md.fullName = pick({ "Super Nintendo", "super nintendo", "NES", "\xC3\xA9t\xC3\xA9", "\xC3\x89T\xC3\x89", "" });
				system.md.manufacturer = pick({ "Nintendo", "nintendo", "Sega", "" });
				system.md.releaseYear = static_cast<int>(below(4)) * 5 + 1980;
				system.collection = below(4) == 0;
				system.md.hardwareType = system.collection ? pick({ "custom collection", "auto collection" }) : pick({ "console", "Console", "portable", "arcade" });
			}
			testOrder(systems, "order " + std::to_string(i));
		}
	}

	void testFile(const std::string& path)
	{
		Utils::Xml::Document doc;
		std::string error;
		check("read", doc.read(path, error) ? "read" : error, path);
		std::vector<System> systems;
		for (const auto& system : doc.root().child("systemList").children("system"))
		{
			systems.push_back(OldSystems::load(system));
			check(described(systems.back()), described(load(system)), path + ", " + systems.back().md.name);
		}
		testOrder(systems, path);
		printf("%s: %zu systems\n", path.c_str(), systems.size());
	}
}   // namespace

int main(int argc, char** argv)
{
	testReading(20000);
	testOrders(1500);
	for (int i = 1; i < argc; i++)
		testFile(argv[i]);
	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
