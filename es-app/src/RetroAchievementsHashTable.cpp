// Console ids of the RetroAchievements API and the hash computed for a game file: the platform
// picks the console, the file is hashed with the algorithm of that console, and an archive is
// opened first when the system extracts hashes from its contents.
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "ApiSystem.h"
#include "Log.h"
#include "PlatformId.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <libcheevos/cheevos.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace PlatformIds;

// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
const std::map<PlatformId, unsigned short> cheevosConsoleID{
	{ ARCADE, RC_CONSOLE_ARCADE },
	{ NEOGEO, RC_CONSOLE_ARCADE },

	{ SEGA_MEGA_DRIVE, RC_CONSOLE_MEGA_DRIVE },
	{ NINTENDO_64, RC_CONSOLE_NINTENDO_64 },
	{ SUPER_NINTENDO, RC_CONSOLE_SUPER_NINTENDO },
	{ GAME_BOY, RC_CONSOLE_GAMEBOY },
	{ GAME_BOY_ADVANCE, RC_CONSOLE_GAMEBOY_ADVANCE },
	{ GAME_BOY_COLOR, RC_CONSOLE_GAMEBOY_COLOR },
	{ NINTENDO_ENTERTAINMENT_SYSTEM, RC_CONSOLE_NINTENDO },
	{ TURBOGRAFX_16, RC_CONSOLE_PC_ENGINE },
	{ SUPERGRAFX, RC_CONSOLE_PC_ENGINE },
	{ SEGA_CD, RC_CONSOLE_SEGA_CD },
	{ SEGA_32X, RC_CONSOLE_SEGA_32X },
	{ SEGA_MASTER_SYSTEM, RC_CONSOLE_MASTER_SYSTEM },
	{ PLAYSTATION, RC_CONSOLE_PLAYSTATION },
	{ ATARI_LYNX, RC_CONSOLE_ATARI_LYNX },
	{ NEOGEO_POCKET, RC_CONSOLE_NEOGEO_POCKET },
	{ SEGA_GAME_GEAR, RC_CONSOLE_GAME_GEAR },
	{ NINTENDO_GAMECUBE, RC_CONSOLE_GAMECUBE },
	{ ATARI_JAGUAR, RC_CONSOLE_ATARI_JAGUAR },
	{ NINTENDO_DS, RC_CONSOLE_NINTENDO_DS },
	{ NINTENDO_WII, RC_CONSOLE_WII },
	{ NINTENDO_WII_U, RC_CONSOLE_WII_U },
	{ PLAYSTATION_2, RC_CONSOLE_PLAYSTATION_2 },
	{ XBOX, RC_CONSOLE_XBOX },
	{ VIDEOPAC_ODYSSEY2, RC_CONSOLE_MAGNAVOX_ODYSSEY2 },
	{ POKEMINI, RC_CONSOLE_POKEMON_MINI },
	{ ATARI_2600, RC_CONSOLE_ATARI_2600 },
	{ PC, RC_CONSOLE_MS_DOS },
	{ NINTENDO_VIRTUAL_BOY, RC_CONSOLE_VIRTUAL_BOY },
	{ MSX, RC_CONSOLE_MSX },
	{ COMMODORE_64, RC_CONSOLE_COMMODORE_64 },
	{ ZX81, RC_CONSOLE_ZX81 },
	{ ORICATMOS, RC_CONSOLE_ORIC },
	{ SEGA_SG1000, RC_CONSOLE_SG1000 },
	{ AMIGA, RC_CONSOLE_AMIGA },
	{ ATARI_ST, RC_CONSOLE_ATARI_ST },
	{ AMSTRAD_CPC, RC_CONSOLE_AMSTRAD_PC },
	{ CREATONIC_MEGA_DUCK, RC_CONSOLE_MEGADUCK },
	{ APPLE_II, RC_CONSOLE_APPLE_II },
	{ SEGA_SATURN, RC_CONSOLE_SATURN },
	{ SEGA_DREAMCAST, RC_CONSOLE_DREAMCAST },
	{ PLAYSTATION_PORTABLE, RC_CONSOLE_PSP },
	{ THREEDO, RC_CONSOLE_3DO },
	{ COLECOVISION, RC_CONSOLE_COLECOVISION },
	{ INTELLIVISION, RC_CONSOLE_INTELLIVISION },
	{ VECTREX, RC_CONSOLE_VECTREX },
	{ PC_88, RC_CONSOLE_PC8800 },
	{ PC_98, RC_CONSOLE_PC9800 },
	{ PCFX, RC_CONSOLE_PCFX },
	{ ATARI_5200, RC_CONSOLE_ATARI_5200 },
	{ ATARI_7800, RC_CONSOLE_ATARI_7800 },
	{ SHARP_X6800, RC_CONSOLE_X68K },
	{ WONDERSWAN, RC_CONSOLE_WONDERSWAN },
	{ WASM4, RC_CONSOLE_WASM4 },
	{ NEOGEO_CD, RC_CONSOLE_NEO_GEO_CD },
	{ CHANNELF, RC_CONSOLE_FAIRCHILD_CHANNEL_F },
	{ ZX_SPECTRUM, RC_CONSOLE_ZX_SPECTRUM },
	{ NINTENDO_GAME_AND_WATCH, RC_CONSOLE_GAME_AND_WATCH },
	{ NINTENDO_3DS, RC_CONSOLE_NINTENDO_3DS },
	{ VIC20, RC_CONSOLE_VIC20 },
	{ SUPER_CASSETTE_VISION, RC_CONSOLE_SUPER_CASSETTEVISION },
	{ FMTOWNS, RC_CONSOLE_FM_TOWNS },
	{ NOKIA_NGAGE, RC_CONSOLE_NOKIA_NGAGE },
	{ PHILIPS_CDI, RC_CONSOLE_CDI },
	{ WATARA_SUPERVISION, RC_CONSOLE_SUPERVISION },
	{ SHARP_X1, RC_CONSOLE_SHARPX1 },
	{ TIC80, RC_CONSOLE_TIC80 },
	{ THOMSON_TO_MO, RC_CONSOLE_THOMSONTO8 },
	{ ARDUBOY, RC_CONSOLE_ARDUBOY },
	{ SUPER_NINTENDO_MSU1, RC_CONSOLE_SUPER_NINTENDO },
	{ EMERSON_ARCADIA_2001, RC_CONSOLE_ARCADIA_2001 },
	{ ATARI_JAGUAR_CD, RC_CONSOLE_ATARI_JAGUAR_CD },
	{ TURBOGRAFX_CD, RC_CONSOLE_PC_ENGINE_CD },
	{ UZEBOX, RC_CONSOLE_UZEBOX }
};

// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
const std::set<unsigned short> consolesWithmd5hashes{
	RC_CONSOLE_APPLE_II,
	RC_CONSOLE_ATARI_2600,
	RC_CONSOLE_ATARI_JAGUAR,
	RC_CONSOLE_COLECOVISION,
	RC_CONSOLE_GAMEBOY,
	RC_CONSOLE_GAMEBOY_ADVANCE,
	RC_CONSOLE_GAMEBOY_COLOR,
	RC_CONSOLE_GAME_GEAR,
	RC_CONSOLE_INTELLIVISION,
	RC_CONSOLE_MAGNAVOX_ODYSSEY2,
	RC_CONSOLE_MASTER_SYSTEM,
	RC_CONSOLE_MEGA_DRIVE,
	RC_CONSOLE_MSX,
	RC_CONSOLE_NEOGEO_POCKET,
	RC_CONSOLE_ORIC,
	RC_CONSOLE_PC8800,
	RC_CONSOLE_POKEMON_MINI,
	RC_CONSOLE_SEGA_32X,
	RC_CONSOLE_SG1000,
	RC_CONSOLE_VECTREX,
	RC_CONSOLE_VIRTUAL_BOY,
	RC_CONSOLE_WONDERSWAN,
	RC_CONSOLE_SUPERVISION
};

// The library returns the hash of the file, and a failure still yields the zero hash: a game
// without achievements is better than a game that cannot start.
std::string RetroAchievements::getCheevosHashFromFile(int consoleId, const std::string& fileName)
{
	LOG(LogDebug) << "getCheevosHashFromFile : " << fileName;

	try
	{
		char hash[33];
		if (generateHashFromFile(hash, consoleId, fileName.c_str()))
			return hash;
	}
	catch (...)
	{
	}

	LOG(LogWarning) << "cheevos -> Unable to extract hash from file :" << fileName;
	return "00000000000000000000000000000000";
}

// The console comes from the platform ids of the system; arcade games are hashed with the console
// algorithm, a few consoles expose MD5 hashes directly, and an archive is opened first when the
// system extracts hashes from its contents. When the archive holds a single content file, that
// file is hashed instead of the archive.
std::string RetroAchievements::getCheevosHash(SystemData* system, const std::string& fileName)
{
	bool fromZipContents = system->shouldExtractHashesFromArchives();

	int consoleId = 0;

	for (auto pid : system->getPlatformIds())
	{
		auto it = cheevosConsoleID.find(pid);
		if (it != cheevosConsoleID.cend())
		{
			consoleId = it->second;
			break;
		}
	}

	if (consoleId == RC_CONSOLE_ARCADE)
		return getCheevosHashFromFile(consoleId, fileName);

	if (consoleId == 0 || consolesWithmd5hashes.find(consoleId) != consolesWithmd5hashes.cend())
		return ApiSystem::getInstance()->getMD5(fileName, fromZipContents);

	std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(fileName));
	if (ext != ".zip" && ext != ".7z")
		return getCheevosHashFromFile(consoleId, fileName);

	std::string contentFile = fileName;
	std::string ret;
	std::string tmpZipDirectory;

	if (fromZipContents)
	{
		tmpZipDirectory = Utils::FileSystem::combine(Utils::FileSystem::getTempPath(), Utils::FileSystem::getStem(fileName));
		Utils::FileSystem::deleteDirectoryFiles(tmpZipDirectory);

		if (ApiSystem::getInstance()->unzipFile(fileName, tmpZipDirectory))
		{
			auto fileList = Utils::FileSystem::getDirContent(tmpZipDirectory, true);

			std::vector<std::string> res;
			std::copy_if(fileList.cbegin(), fileList.cend(), std::back_inserter(res), [](const std::string& file)
			    { return Utils::FileSystem::getExtension(file) != ".txt"; });

			if (res.size() == 1)
				contentFile = *res.cbegin();
		}
	}

	if (consoleId != 0)
		ret = getCheevosHashFromFile(consoleId, contentFile);
	else
		ret = ApiSystem::getInstance()->getMD5(contentFile, false);

	if (!tmpZipDirectory.empty())
		Utils::FileSystem::deleteDirectoryFiles(tmpZipDirectory, true);

	return ret;
}
