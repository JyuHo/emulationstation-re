#include "scrapers/GamesDBPlatformMap.h"

#ifdef GAMESDB_APIKEY

using namespace PlatformIds;

// TheGamesDB platform identifiers. Several EmulationStation platforms can share
// one identifier (the PC and arcade groups), and some identifiers list several
// console ids separated by a comma.
const std::map<PlatformIds::PlatformId, std::string>& gamesDBPlatformMap()
{
	static const std::map<PlatformId, std::string> map{
		{ THREEDO, "25" },
		{ AMIGA, "4911" },
		{ AMSTRAD_CPC, "4914" },
		{ APPLE_II, "4942" },
		{ ATARI_800, "4943" },
		// Atari consoles and computers.
		{ ATARI_2600, "22" },
		{ ATARI_5200, "26" },
		{ ATARI_7800, "27" },
		{ ATARI_JAGUAR, "28" },
		{ ATARI_JAGUAR_CD, "29" },
		{ ATARI_LYNX, "4924" },
		{ ATARI_ST, "4937" },
		{ ATARI_XE, "30" },
		{ BBC_MICRO, "5013" },
		{ COLECOVISION, "31" },
		// Commodore 8-bit machines.
		{ COMMODORE_64, "40" },
		{ COMMODORE_PET, "5008" },
		{ COMMODORE_PLUS4, "5007" },
		{ INTELLIVISION, "32" },
		{ MAC_OS, "37" },
		{ XBOX, "14" },
		{ XBOX_360, "15" },
		{ MSX, "4929" },
		{ NEOGEO, "24" },
		{ NEOGEO_POCKET, "4922" },
		{ NEOGEO_POCKET_COLOR, "4923" },
		// Nintendo handhelds and consoles.
		{ NINTENDO_3DS, "4912" },
		{ NINTENDO_64, "3" },
		{ NINTENDO_DS, "8" },
		{ FAMICOM_DISK_SYSTEM, "4936" },
		{ NINTENDO_ENTERTAINMENT_SYSTEM, "7" },
		{ GAME_BOY, "4" },
		{ GAME_BOY_ADVANCE, "5" },
		{ GAME_BOY_COLOR, "41" },
		{ NINTENDO_GAMECUBE, "2" },
		{ NINTENDO_WII, "9" },
		{ NINTENDO_WII_U, "38" },
		{ NINTENDO_VIRTUAL_BOY, "4918" },
		{ NINTENDO_GAME_AND_WATCH, "4950" },
		// Sega consoles.
		{ SEGA_32X, "33" },
		{ SEGA_CD, "21" },
		{ SEGA_DREAMCAST, "16" },
		{ SEGA_GAME_GEAR, "20" },
		{ SEGA_GENESIS, "18" },
		{ SEGA_MASTER_SYSTEM, "35" },
		{ SEGA_MEGA_DRIVE, "36" },
		{ SEGA_PICO, "4958" },
		{ SEGA_SATURN, "17" },
		{ SEGA_SG1000, "4949" },
		// Sony consoles.
		{ PLAYSTATION, "10" },
		{ PLAYSTATION_2, "11" },
		{ PLAYSTATION_3, "12" },
		{ PLAYSTATION_4, "4919" },
		{ PLAYSTATION_VITA, "39" },
		{ PLAYSTATION_PORTABLE, "13" },
		{ SUPER_NINTENDO, "6" },
		// NEC consoles.
		{ TURBOGRAFX_16, "34" },     // HuCards only
		{ TURBOGRAFX_CD, "4955" },   // CD-ROMs only
		{ WONDERSWAN, "4925" },
		{ WONDERSWAN_COLOR, "4926" },
		{ ZX_SPECTRUM, "4913" },
		{ VIDEOPAC_ODYSSEY2, "4927" },
		{ VECTREX, "4939" },
		{ TRS80_COLOR_COMPUTER, "4941" },
		{ TANDY, "4941" },
		{ SUPERGRAFX, "34" },   // The code is TurboGrafx 16, but they manage SUPERGRAFX into this one....
		{ AMIGACD32, "4947" },
		{ NEOGEO_CD, "4956" },
		{ PCFX, "4930" },
		{ POKEMINI, "4957" },
		{ SATELLAVIEW, "6" },
		{ SUFAMITURBO, "6" },
		{ PC_88, "4933" },
		{ PC_98, "4934" },
		{ SHARP_X1, "4977" },
		{ SHARP_X6800, "4931" },
		{ NINTENDO_SWITCH, "4971" },
		{ TI99, "4953" },
		{ VIC20, "4945" },
		{ CHANNELF, "4928" },
		{ SAMCOUPE, "4979" },
		{ CASSETTE_VISION, "4965" },
		{ SUPER_CASSETTE_VISION, "4966" },
		{ ARCHIMEDES, "4944" },
		{ ACORN_ELECTRON, "4954" },
		{ ASTROCADE, "4968" },
		{ FMTOWNS, "4932" },
		{ PHILIPS_CDI, "4917" },
		{ WATARA_SUPERVISION, "4959" },
		{ SONIC, "36,21" },   // Sega Mega Drive & Sega CD
		{ GP32, "5015" },
		{ VTECH_SOCRATES, "4998" },

		// 1 = PC
		// Computers and source ports share TheGamesDB PC id.
		{ PC, "1" },
		{ MOONLIGHT, "1" },
		{ PRBOOM, "1" },
		{ QUAKE, "1" },

		// 23 = Arcade
		// Arcade boards and arcade emulators.
		{ ARCADE, "23" },
		{ NAOMI, "23" },
		{ ATOMISWAVE, "23" },
		{ DAPHNE, "23" },
		{ TEKNOPARROT, "23" },

		// Variants that use their base platform id.
		{ SUPER_NINTENDO_MSU1, "6" },
		{ LCD_GAMES, "4951" },

		// Less common computers and handhelds.
		{ FUJITSU_FM7, "4978" },
		{ CASIO_PV1000, "4964" },
		{ TIGER_GAMECOM, "4940" },
		{ ENTEX_ADVENTURE_VISION, "4974" },
		{ EMERSON_ARCADIA_2001, "4963" },
		{ VTECH_CREATIVISION, "5005" },
		{ VTECH_VSMILE, "4988" },
		{ GAMATE, "5004" },
		{ CREATONIC_MEGA_DUCK, "4948" },
		{ TOMY_TUTOR, "4960" },
		{ APF_MP_1000, "4969" },
		{ TANDY_VIS, "4982" }

		/* Non existing systems
		{ AMIGACDTV, "129" },
		{ CAVESTORY, "135" },
		{ ATOMISWAVE, "53" },
		{ LUTRO, "206" },
		{ GX4000, "87" },
		{ ZX81, "77" },
		{ VISUALPINBALL, "198" },
		{ FUTUREPINBALL, "199" },
		{ ORICATMOS, "131" },
		{ SOLARUS, "223" },
		{ THOMSON_TO_MO, "141" },
		{ OPENBOR, "214" },
		{ UZEBOX, "216" },
		{ APPLE2GS, "217" },
		{ SPECTRAVIDEO, "218" },
		{ PALMOS, "219" },
		*/
	};

	return map;
}

#endif
