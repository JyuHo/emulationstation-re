// The C++ code that es-utils/src/system_config.rs replaced.
#include "reference/CatalogSystemConfig.h"

#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

using namespace catalog;
using Utils::Xml::Node;

namespace OldSystemConfigFile
{
	Node findSystem(const Node& systems, const std::string& name)
	{
		for (const Node& system : systems.children("system"))
			if (system.child("name").text() == name)
				return system;

		return {};
	}

	void merge(Node& systems, const Node& additional)
	{
		for (const Node& system : additional.children("system"))
		{
			const std::string name = system.child("name").text();
			if (name.empty())
				continue;

			Node existing = findSystem(systems, name);
			if (!existing)
			{
				systems.appendCopy(system);
				continue;
			}

			for (Node child = system.firstChild(); child; child = child.next())
			{
				const std::string tag = child.name();
				if (tag == "name")
					continue;

				existing.child(tag).remove();
				if (tag == "emulators" || !child.text().empty())
					existing.appendCopy(child);
			}
		}
	}
}   // namespace OldSystemConfigFile

namespace OldCatalog
{
	struct SystemDefinition
	{
		const char* name;
		const char* fullName;
		const char* extensions;
		const char* platform;
		const char* theme;
	};

	// The definition of a system the catalog can install, or nullptr.
	const SystemDefinition* findSystemDefinition(const std::string& name);

	// A system name is used in a file name: only keep it when it cannot escape
	// the config directory. "+" is allowed (msx2+).
	bool isSafeSystemName(const std::string& name);

	// "es_systems_psx.cfg"
	std::string systemConfigFileName(const std::string& system);

	// The command that starts the installed emulator, ending with %ROM%, or an
	// empty string when installed.json has no command. Arguments are shell-quoted.
	std::string buildEmulatorCommand(const InstalledItem& item);

	// Comment put at the top of the files ES generates. Files without it are
	// user files: ES only adds/removes its emulator, and never deletes them.
	std::string generatedConfigMarker();

	// Adds <emulator name="id" catalog="true" command="..."/> to <emulators>,
	// creating the block when needed. Reuses an existing entry with the same name.
	Utils::Xml::Node addEmulator(Utils::Xml::Node system, const std::string& id, const std::string& command);

	// Appends a <system> entry for `system`.
	//
	// `existing` is the effective system entry (base config and extras merged),
	// or an empty node. When `full` is false only <name> and <emulators> are
	// written: the merge in SystemData replaces just <emulators>, so the base
	// entry keeps its path, extensions, platform and theme. When `full` is true
	// the other tags are copied from `existing`, or from `definition` when there
	// is no existing entry (a new system, not present in any config).
	Utils::Xml::Node appendSystem(Utils::Xml::Node systemList, const std::string& system,
	    const SystemDefinition* definition, const Utils::Xml::Node& existing,
	    const std::string& emulatorId, const std::string& command, bool full);

	// Creates or updates es_systems_<system>.cfg for every system of the emulator.
	// Existing system entries are copied (path, extensions, cores...) and the
	// emulator is added to them. Returns false on the first file it cannot write.
	bool writeSystemConfigs(const Emulator& emulator, const InstalledItem& item,
		const SystemConfigPaths& paths, std::string* error);

	// Removes the emulator from every es_systems_*.cfg of configDir. A generated
	// file left without any catalog emulator is deleted; user files are kept.
	bool removeSystemConfigs(const std::string& emulatorId, const std::string& configDir,
		std::string* error);

	namespace detail
	{
		// Whole file as text, or an empty string when it cannot be read.
		std::string readText(const std::string& path);

		// Loads a file with its comments, which keeps the generated marker on a rewrite.
		bool loadXml(Utils::Xml::Document& doc, const std::string& path);

		// "es_systems_<system>.cfg" as found in a config directory?
		bool isSystemConfig(const std::filesystem::path& path);

		// The base config followed by every es_systems_*.cfg of the config roots, merged in the same
		// order as SystemData::loadAdditionnalConfig.
		void loadEffectiveSystems(Utils::Xml::Document& effective, const SystemConfigPaths& paths);

		// Whether the file text carries the marker written at the top of the generated files.
		bool isGeneratedConfig(const std::string& text);

		// The old file stays whole until the new one is complete: a crash cannot leave a half-written config.
		bool saveSystemConfig(const Utils::Xml::Document& doc, const std::string& path);

		// Stores `message` in *error when the caller asked for it, and returns false.
		bool fail(std::string* error, const std::string& message);
	}   // namespace detail

	namespace
	{
		// Systems the standalone emulators of es-re-catalog support. Paths use
		// ~/ROMs/<system>; the effective config is copied when it exists, so these
		// values matter when the system is not in the user's es_systems.cfg.
		const SystemDefinition SYSTEM_DEFINITIONS[] = {
			{ "psx",          "Sony PlayStation",              ".cue .chd .iso .pbp .m3u .bin .zip",                 "psx",          "psx" },
			{ "ps2",          "Sony PlayStation 2",            ".iso .chd .bin .cue .zip",                           "ps2",          "ps2" },
			{ "ps3",          "Sony PlayStation 3",            ".iso .pkg .bin .self .sprx .zip",                    "ps3",          "ps3" },
			{ "psp",          "Sony PlayStation Portable",     ".iso .cso .chd .pbp .zip",                           "psp",          "psp" },
			{ "psvita",       "Sony PlayStation Vita",         ".vpk .zip",                                          "psvita",       "psvita" },
			{ "ps4",          "Sony PlayStation 4",            ".pkg .zip .zar",                                     "ps4",          "ps4" },

			{ "nds",          "Nintendo DS",                   ".nds .zip",                                          "nds",          "nds" },
			{ "3ds",          "Nintendo 3DS",                  ".3ds .cia .cci .cxi .app .zip",                      "3ds",          "3ds" },
			{ "gamecube",     "Nintendo GameCube",             ".iso .gcm .rvz .wbfs .ciso .gcz .dol .elf",          "gc",           "gc" },
			{ "wii",          "Nintendo Wii",                  ".iso .wbfs .rvz .ciso .gcz .wad",                    "wii",          "wii" },
			{ "wiiu",         "Nintendo Wii U",                ".wud .wux .rpx .elf .iso .zip",                      "wiiu",         "wiiu" },
			{ "switch",       "Nintendo Switch",               ".nsp .xci .nsz .xcz .zip",                           "switch",       "switch" },
			{ "switch2",      "Nintendo Switch 2",             ".nup .nsp .xci .nsz .xcz .zip",                      "switch",       "switch2" },

			{ "xbox",         "Microsoft Xbox",                ".iso .xiso .bin .cue",                               "xbox",         "xbox" },
			{ "xbox360",      "Microsoft Xbox 360",            ".iso .xex .zar .zip",                                "xbox360",      "xbox360" },

			{ "dreamcast",    "Sega Dreamcast",                ".cdi .gdi .chd .cue .iso .zip",                      "dreamcast",    "dreamcast" },
			{ "naomi",        "Sega Naomi",                    ".zip .7z .chd .bin .dat",                            "naomi",        "naomi" },
			{ "atomiswave",   "Sammy Atomiswave",              ".zip .7z .chd .bin .dat",                            "atomiswave",   "atomiswave" },

			{ "dos",          "DOS",                           ".pc .dos .zip .iso .cue .chd .exe .bat .conf",       "pc",           "pc" },
			{ "scummvm",      "ScummVM",                       ".scummvm .svm .zip",                                 "scummvm",      "scummvm" },
			{ "atarist",      "Atari ST",                      ".st .stx .msa .img .ipf .zip",                       "atarist",      "atarist" },

			{ "c64",          "Commodore 64",                  ".d64 .d71 .d81 .tap .prg .crt .zip",                 "c64",          "c64" },
			{ "c128",         "Commodore 128",                 ".d64 .d71 .d81 .tap .prg .crt .zip",                 "c64",          "c128" },
			{ "c20",          "Commodore VIC-20",              ".prg .tap .crt .d64 .zip",                           "c20",          "c20" },
			{ "cplus4",       "Commodore Plus/4",              ".prg .tap .crt .d64 .zip",                           "cplus4",       "cplus4" },
			{ "pet",          "Commodore PET",                 ".prg .tap .d64 .zip",                                "pet",          "pet" },

			{ "msx1",         "MSX1",                          ".rom .dsk .cas .zip",                                "msx",          "msx" },
			{ "msx2",         "MSX2",                          ".rom .dsk .cas .zip",                                "msx2",         "msx2" },
			{ "msx2+",        "MSX2+",                         ".rom .dsk .cas .zip",                                "msx2+",        "msx2" },
			{ "msxturbor",    "MSX Turbo-R",                   ".rom .dsk .cas .zip",                                "msx2turbor",   "msxturbor" },
			{ "colecovision", "ColecoVision",                  ".rom .col .bin .zip",                                "colecovision", "colecovision" },
			{ "spectravideo", "Spectravideo SV-328",           ".rom .dsk .cas .zip",                                "spectravideo", "spectravideo" },
		};

		const char* const GENERATED_MARKER = "Generated by EmulationStation-RE from the emulator catalog";
	}

	const SystemDefinition* findSystemDefinition(const std::string& name)
	{
		for (const auto& definition : SYSTEM_DEFINITIONS)
			if (name == definition.name)
				return &definition;

		return nullptr;
	}

	bool isSafeSystemName(const std::string& name)
	{
		if (name.empty() || name.size() > 64 || name[0] == '.' || name[0] == '-')
			return false;

		for (char c : name)
		{
			if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-' && c != '.' && c != '+')
				return false;
		}

		return true;
	}

	std::string systemConfigFileName(const std::string& system)
	{
		return "es_systems_" + system + ".cfg";
	}

	std::string buildEmulatorCommand(const InstalledItem& item)
	{
		if (item.command.empty())
			return "";

		std::string command;
		for (const auto& argument : item.command)
		{
			if (!command.empty())
				command += ' ';
			command += Utils::String::shellQuote(argument);
		}

		return command + " %ROM%";
	}

	std::string generatedConfigMarker()
	{
		return GENERATED_MARKER;
	}

	namespace fs = std::filesystem;

	Node addEmulator(Node system, const std::string& id, const std::string& command)
	{
		Node emulators = system.child("emulators");
		if (!emulators)
			emulators = system.appendChild("emulators");

		for (Node& emulator : emulators.children("emulator"))
		{
			if (id != emulator.attribute("name"))
				continue;

			// An entry the user already had is not ours: leave its command alone,
			// and do not mark it, so an uninstall does not remove it.
			if (emulator.booleanAttribute("catalog") && !command.empty())
				emulator.setAttribute("command", command);
			return emulator;
		}

		Node emulator = emulators.appendChild("emulator");
		emulator.addAttribute("name", id);
		emulator.addAttribute("catalog", "true");
		if (!command.empty())
			emulator.addAttribute("command", command);
		return emulator;
	}

	Node appendSystem(Node systemList, const std::string& system,
	    const SystemDefinition* definition, const Node& existing,
	    const std::string& emulatorId, const std::string& command, bool full)
	{
		Node node = systemList.appendChild("system");
		node.appendChild("name").setText(system);

		if (full && existing)
		{
			for (Node child = existing.firstChild(); child; child = child.next())
				if (child.name() != "name" && child.name() != "emulators")
					node.appendCopy(child);
		}
		else if (full && definition)
		{
			node.appendChild("fullname").setText(definition->fullName);
			node.appendChild("path").setText("~/ROMs/" + system);
			node.appendChild("extension").setText(definition->extensions);
			node.appendChild("command").setText(command.empty() ? "%EMULATOR% %ROM%" : command);
			node.appendChild("platform").setText(definition->platform);
			node.appendChild("theme").setText(definition->theme);
		}

		Node emulators = node.appendChild("emulators");
		for (const Node& emulator : existing.child("emulators").children("emulator"))
			emulators.appendCopy(emulator);

		addEmulator(node, emulatorId, command);
		return node;
	}

	namespace detail
	{
		namespace fs = std::filesystem;

		std::string readText(const std::string& path)
		{
			std::ifstream in(path, std::ios::binary);
			std::ostringstream out;
			out << in.rdbuf();
			return out.str();
		}

		// Keep the generated-file comment when a file is parsed and saved again.
		bool loadXml(Utils::Xml::Document& doc, const std::string& path)
		{
			std::string error;
			return doc.read(path, error, true);
		}

		bool isSystemConfig(const fs::path& path)
		{
			auto name = path.filename().string();
			return Utils::String::startsWith(name, "es_systems_") && path.extension() == ".cfg";
		}

		void loadEffectiveSystems(Utils::Xml::Document& effective, const SystemConfigPaths& paths)
		{
			Node systems = effective.root().appendChild("systemList");

			auto loadFile = [&](const std::string& path)
			{
				Utils::Xml::Document doc;
				if (!path.empty() && loadXml(doc, path))
					OldSystemConfigFile::merge(systems, doc.root().child("systemList"));
			};

			loadFile(paths.baseConfigPath);

			std::set<std::string> seen;
			for (const auto& root : paths.roots)
			{
				std::error_code ec;
				if (root.empty() || !seen.insert(root).second || !fs::is_directory(root, ec))
					continue;

				for (const auto& entry : fs::directory_iterator(root, ec))
				{
					if (ec)
						break;
					if (entry.is_regular_file(ec) && isSystemConfig(entry.path()))
						loadFile(entry.path().string());
				}
			}
		}

		bool isGeneratedConfig(const std::string& text)
		{
			return text.find(generatedConfigMarker()) != std::string::npos;
		}

		bool saveSystemConfig(const Utils::Xml::Document& doc, const std::string& path)
		{
			return doc.save(path, false, "  ");
		}

		bool fail(std::string* error, const std::string& message)
		{
			if (error)
				*error = message;
			return false;
		}
	}   // namespace detail

	using detail::fail;
	using detail::isGeneratedConfig;
	using detail::isSystemConfig;
	using detail::loadEffectiveSystems;
	using detail::loadXml;
	using detail::readText;
	using detail::saveSystemConfig;
	using OldSystemConfigFile::findSystem;
	using Utils::Xml::Document;
	namespace fs = std::filesystem;

	bool writeSystemConfigs(const Emulator& emulator, const InstalledItem& item,
	    const SystemConfigPaths& paths, std::string* error)
	{
		if (error)
			error->clear();

		const std::string command = buildEmulatorCommand(item);

		Document effective;
		loadEffectiveSystems(effective, paths);
		auto effectiveList = effective.root().child("systemList");

		std::error_code ec;
		fs::create_directories(paths.configDir, ec);
		if (ec)
			return fail(error, "cannot create " + paths.configDir);

		for (const auto& system : emulator.systems)
		{
			if (!isSafeSystemName(system))
				continue;

			const SystemDefinition* definition = findSystemDefinition(system);
			auto effectiveSystem = findSystem(effectiveList, system);
			const bool hasSystem = effectiveSystem.child("path") && effectiveSystem.child("extension");
			auto path = (fs::path(paths.configDir) / systemConfigFileName(system)).string();

			Document out;
			Node outList;
			Node target;
			const bool newFile = !fs::exists(path, ec);

			// The user already has this emulator in the effective system: the
			// catalog install will still be preferred by es-launcher, so there
			// is no file to create for it.
			if (newFile && effectiveSystem)
			{
				bool userEmulator = false;
				for (auto entry : effectiveSystem.child("emulators").children("emulator"))
					if (emulator.id == entry.attribute("name") && !entry.booleanAttribute("catalog"))
						userEmulator = true;

				if (userEmulator)
					continue;
			}

			if (!newFile)
			{
				if (!loadXml(out, path))
					return fail(error, "cannot parse " + path);

				outList = out.root().child("systemList");
				if (!outList)
					return fail(error, path + " has no <systemList>");

				target = findSystem(outList, system);
			}
			else
			{
				outList = out.root().appendChild("systemList");
			}

			if (!target)
			{
				if (!hasSystem && !definition)
					continue;

				// A generated file only needs <name> and <emulators> when the
				// base config already has the system: the merge keeps its path,
				// extensions, platform and theme.
				target = appendSystem(outList, system, definition,
				    hasSystem ? effectiveSystem : Node(),
				    emulator.id, command, !hasSystem);
			}
			else
			{
				addEmulator(target, emulator.id, command);
			}

			if (newFile)
				out.root().prependComment(generatedConfigMarker() + ". Remove this file to customize it.");

			if (!hasSystem && definition && !paths.homePath.empty())
				fs::create_directories(fs::path(paths.homePath) / "ROMs" / system, ec);

			if (!saveSystemConfig(out, path))
				return fail(error, "cannot write " + path);
		}

		return true;
	}

	bool removeSystemConfigs(const std::string& emulatorId, const std::string& configDir,
	    std::string* error)
	{
		if (error)
			error->clear();

		std::error_code ec;
		if (!fs::is_directory(configDir, ec))
			return true;

		for (const auto& entry : fs::directory_iterator(configDir, ec))
		{
			if (ec)
				return fail(error, "cannot read " + configDir);
			if (!entry.is_regular_file(ec) || !isSystemConfig(entry.path()))
				continue;

			const auto path = entry.path().string();
			const std::string text = readText(path);
			if (text.find("catalog=\"true\"") == std::string::npos)
				continue;

			Document doc;
			if (!loadXml(doc, path))
				return fail(error, "cannot parse " + path);

			auto list = doc.root().child("systemList");
			if (!list)
				return fail(error, path + " has no <systemList>");

			bool changed = false;
			for (auto system : list.children("system"))
			{
				auto emulators = system.child("emulators");
				if (!emulators)
					continue;

				for (Node& emulator : emulators.children("emulator"))
				{
					if (emulatorId != emulator.attribute("name") || !emulator.booleanAttribute("catalog"))
						continue;

					emulator.remove();
					changed = true;
				}
			}

			if (!changed)
				continue;

			if (isGeneratedConfig(text))
			{
				bool remaining = false;
				for (auto system : list.children("system"))
					for (auto emulator : system.child("emulators").children("emulator"))
						if (emulator.booleanAttribute("catalog"))
							remaining = true;

				if (!remaining)
				{
					fs::remove(path, ec);
					if (ec)
						return fail(error, "cannot remove " + path);
					continue;
				}
			}

			if (!saveSystemConfig(doc, path))
				return fail(error, "cannot write " + path);
		}

		return true;
	}
}   // namespace OldCatalog
