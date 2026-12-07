// System definitions and the small helpers of the catalog system files: which systems a
// standalone emulator can be added to, and how their names become file names and commands.
#include "catalog/CatalogSystemConfig.h"

#include "utils/StringUtil.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace catalog
{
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
}
