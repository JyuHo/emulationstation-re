#include "scrapers/IGDBPlatforms.h"

using namespace PlatformIds;

// Several EmulationStation platforms can share one identifier, such as the arcade boards.
const std::map<PlatformId, std::string>& igdbPlatformIds()
{
	static const std::map<PlatformId, std::string> map{
		// Arcade boards.
		{ ARCADE, "52" },   // Has special filtering
		{ TEKNOPARROT, "52" },
		{ THREEDO, "50" },
		{ NINTENDO_3DS, "37" },
		{ ADAM, "68" },
		// Commodore, Amstrad and Apple computers.
		{ AMIGA, "16" },
		{ AMIGACD32, "114" },
		{ AMIGACDTV, "158" },
		{ AMSTRAD_CPC, "25" },
		{ APPLE2GS, "115" },
		{ APPLE_II, "75" },
		// Acorn and Bally machines.
		{ ARCHIMEDES, "116" },
		{ ASTROCADE, "91" },
		// Atari consoles and computers.
		{ ATARI_2600, "59" },
		{ ATARI_5200, "66" },
		{ ATARI_7800, "60" },
		{ ATARI_800, "89769" },
		{ ATARI_JAGUAR, "62" },
		{ ATARI_JAGUAR_CD, "410" },
		{ ATARI_LYNX, "61" },
		{ ATARI_ST, "63" },
		{ ATARI_XE, "65" },
		{ ATOMISWAVE, "52" },
		// Acorn 8-bit computers.
		{ ACORN_ATOM, "116" },
		{ ACORN_BBC_MICRO, "69" },
		{ ACORN_ELECTRON, "134" },
		// Commodore 8-bit computers.
		{ VIC20, "71" },
		{ COMMODORE_64, "15" },
		{ PHILIPS_CDI, "117" },
		{ CHANNELF, "127" },
		{ COLECOVISION, "68" },
		// Computers: Moonlight streams the games of a PC with Windows (6) or DOS (13).
		{ PC, "13" },
		{ MOONLIGHT, "13,6" },   // "Windows"
		{ SEGA_DREAMCAST, "23" },
		{ FMTOWNS, "118" },
		// Nintendo handhelds.
		{ NINTENDO_GAME_AND_WATCH, "307" },
		{ NINTENDO_GAMECUBE, "21" },
		{ SEGA_GAME_GEAR, "35" },
		{ GAME_BOY_ADVANCE, "24" },
		{ GAME_BOY_COLOR, "22" },
		{ GAME_BOY, "33" },
		{ SEGA_GENESIS, "29" },
		{ GX4000, "25" },
		{ INTELLIVISION, "67" },
		{ SEGA_MASTER_SYSTEM, "64" },
		{ SEGA_PICO, "339" },
		{ THOMSON_TO_MO, "156" },
		{ MSX, "27" },
		// The disk drive shares the id of the console.
		{ NINTENDO_64, "4" },
		{ NINTENDO_64_DISK_DRIVE, "4" },
		{ NINTENDO_DS, "20" },
		// SNK consoles.
		{ NEOGEO_CD, "136" },
		{ NEOGEO, "79" },
		{ NINTENDO_ENTERTAINMENT_SYSTEM, "18" },
		{ NEOGEO_POCKET_COLOR, "120" },
		{ NEOGEO_POCKET, "119" },
		// NEC consoles and computers.
		{ PCFX, "274" },
		{ PC_88, "125" },
		{ PC_98, "149" },
		{ TURBOGRAFX_16, "86" },
		{ TURBOGRAFX_CD, "150" },
		{ COMMODORE_PET, "90" },
		{ COMMODORE_PLUS4, "94" },
		// Sony consoles.
		{ PLAYSTATION_3, "9" },
		{ PLAYSTATION_2, "8" },
		{ PLAYSTATION_VITA, "46" },
		{ PLAYSTATION_PORTABLE, "38" },
		{ PLAYSTATION, "131" },
		{ SATELLAVIEW, "306" },
		{ SEGA_SATURN, "32" },
		{ SUPER_CASSETTE_VISION, "376" },
		{ SCUMMVM, "6" },
		// Sega add-ons and first console.
		{ SEGA_32X, "30" },
		{ SEGA_CD, "78" },
		{ SEGA_SG1000, "84" },
		// MSU-1 games are Super Nintendo games.
		{ SUPER_NINTENDO, "19" },
		{ SUPER_NINTENDO_MSU1, "19" },
		{ WATARA_SUPERVISION, "415" },
		{ SUPERGRAFX, "128" },
		{ NINTENDO_SWITCH, "130" },
		{ TI99, "129" },
		{ TRS80_COLOR_COMPUTER, "126" },
		{ VECTREX, "70" },
		{ VIDEOPAC_ODYSSEY2, "133" },
		{ NINTENDO_VIRTUAL_BOY, "87" },
		{ NINTENDO_WII_U, "41" },
		{ NINTENDO_WII, "5" },
		// Bandai handhelds.
		{ WONDERSWAN_COLOR, "123" },
		{ WONDERSWAN, "57" },
		// Sharp computers.
		{ SHARP_X1, "77" },
		{ SHARP_X6800, "121" },
		// Microsoft consoles.
		{ XBOX_360, "12" },
		{ XBOX, "11" },
		// Sinclair computers.
		{ ZX81, "373" },
		{ ZX_SPECTRUM, "2" },
		{ FUJITSU_FM7, "152" },
		{ SEGA_CHIHIRO, "52" },
	};

	return map;
}
