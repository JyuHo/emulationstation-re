// Platform table of the HfsDB scraper: the ES platform ids of the supported systems, the media
// types the API provides, and whether a system can be scraped. The table is a function-local static
// so the API ids stay in one file.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBScraper.h"
#include "scrapers/HfsDBInternal.h"

#include <map>
#include <set>
#include <string>

using namespace PlatformIds;

namespace HfsDBDetail
{
	// The ids are the API's own; a comma-separated value covers a system exposed under two ids, and the
	// arcade systems share the id that the description search uses.
	const std::map<PlatformId, std::string>& platformIds()
	{
		static const std::map<PlatformId, std::string> ids{
			{ ARCADE, "29794" },   // Has special filtering
			{ TEKNOPARROT, "29794" },

			{ THREEDO, "82826" },
			{ NINTENDO_3DS, "148845" },
			{ ADAM, "240844" },
			{ AMIGA, "36003" },
			{ AMIGACD32, "136126" },
			{ AMIGACDTV, "35808" },
			{ AMIGA, "36003" },
			{ AMSTRAD_CPC, "239404" },
			{ APPLE2GS, "240837" },
			{ APPLE_II, "139807" },
			{ ARCHIMEDES, "137569" },
			{ ASTROCADE, "75808" },
			{ ATARI_2600, "84224" },
			{ ATARI_5200, "84223" },
			{ ATARI_7800, "84225" },
			{ ATARI_800, "89769" },
			{ ATARI_JAGUAR, "84220" },
			{ ATARI_JAGUAR_CD, "84220" },
			{ ATARI_LYNX, "33756" },
			{ ATARI_ST, "82160" },
			{ ATARI_XE, "240841" },
			{ ATOMISWAVE, "29731" },
			{ ACORN_ATOM, "138925" },
			{ ACORN_BBC_MICRO, "190502" },
			{ ACORN_ELECTRON, "124274" },
			{ VIC20, "174662" },
			{ COMMODORE_64, "168000" },
			{ CAVESTORY, "75768" },
			{ PHILIPS_CDI, "190532" },
			{ CHANNELF, "35853" },
			{ COLECOVISION, "83499" },
			{ PC, "82805" },
			{ MOONLIGHT, "82805,84756" },   // "Windows"
			{ SEGA_DREAMCAST, "83702" },
			{ EASYRPG, "82805" },
			//	{ FLASH, "139081" },
			{ FMTOWNS, "238067" },
			{ NINTENDO_GAME_AND_WATCH, "190542" },
			{ NINTENDO_GAMECUBE, "82825" },
			{ SEGA_GAME_GEAR, "33807" },
			{ GAME_BOY_ADVANCE, "89234" },
			{ GAME_BOY_COLOR, "89235" },
			{ GAME_BOY, "36022" },
			{ SEGA_GENESIS, "33149" },
			{ GX4000, "30250" },
			{ INTELLIVISION, "84444" },
			{ SEGA_MASTER_SYSTEM, "82166" },
			{ SEGA_PICO, "175183" },
			{ THOMSON_TO_MO, "183673" },
			{ MSX, "113089" },
			{ NOKIA_NGAGE, "128704" },
			{ NINTENDO_64, "32765" },
			{ NINTENDO_64_DISK_DRIVE, "33139" },
			{ NAOMI, "36453" },
			{ NINTENDO_DS, "98132" },
			{ NEOGEO_CD, "237944" },
			{ NEOGEO, "29794" },
			{ NINTENDO_ENTERTAINMENT_SYSTEM, "36012" },
			{ NEOGEO_POCKET_COLOR, "33980" },
			{ NEOGEO_POCKET, "33980" },
			{ ORICATMOS, "240911" },
			{ PCFX, "240904" },
			{ PC_88, "240898" },
			{ PC_98, "240901" },
			{ TURBOGRAFX_16, "30273" },
			{ TURBOGRAFX_CD, "138489" },
			{ COMMODORE_PET, "240850" },
			{ COMMODORE_PLUS4, "240851" },
			{ PLAYSTATION_3, "91841" },
			{ PLAYSTATION_2, "83494" },
			{ PLAYSTATION_VITA, "91844" },
			{ PLAYSTATION_PORTABLE, "91845" },
			{ PLAYSTATION, "82937" },
			{ SATELLAVIEW, "190500" },
			{ SEGA_SATURN, "82924" },
			{ SUPER_CASSETTE_VISION, "189145" },
			{ SCUMMVM, "82805" },
			{ SEGA_32X, "33731" },
			{ SEGA_CD, "83493" },
			{ SEGA_SG1000, "75225" },
			{ SUPER_NINTENDO, "82351" },
			{ SUPER_NINTENDO_MSU1, "82351" },
			{ SOLARUS, "82805" },
			{ SUFAMITURBO, "190497" },
			{ WATARA_SUPERVISION, "190515" },
			{ SUPER_GAME_BOY, "36022" },
			{ SUPERGRAFX, "30443" },
			{ NINTENDO_SWITCH, "83485" },
			{ TI99, "240924" },
			{ TRS80_COLOR_COMPUTER, "240922" },
			{ VECTREX, "80424" },
			{ VIDEOPAC_ODYSSEY2, "35882" },
			{ NINTENDO_VIRTUAL_BOY, "36396" },
			{ NINTENDO_WII_U, "88837" },
			{ NINTENDO_WII, "89530" },
			{ WONDERSWAN_COLOR, "36345" },
			{ WONDERSWAN, "36312" },
			{ SHARP_X1, "248941" },
			{ SHARP_X6800, "239578" },
			{ XBOX_360, "145692" },
			{ XBOX, "144719" },
			{ ZX81, "190538" },
			{ ZX_SPECTRUM, "100295" },
			{ FUJITSU_FM7, "240860" },
			{ CASIO_PV1000, "190512" },
			{ ENTEX_ADVENTURE_VISION, "35850" },
			{ EMERSON_ARCADIA_2001, "129592" },
			{ VTECH_CREATIVISION, "190291" },
			{ HARTUNG_GAME_MASTER, "240872" },
			{ CREATONIC_MEGA_DUCK, "239486" },
			{ FUNTECH_SUPER_A_CAN, "240863" },
			{ TOMY_TUTOR, "240926" },
			{ APF_MP_1000, "139722" },
			{ CAMPUTER_LYNX, "240842" },
			{ EPOCH_GAMEPOCKET, "190501" },
			{ GP32, "240869" },
			{ VTECH_SOCRATES, "240929" },
			{ SEGA_CHIHIRO, "75535" }
		};

		return ids;
	}
}   // namespace HfsDBDetail

const std::set<Scraper::ScraperMediaSource>& HfsDBScraper::getSupportedMedias()
{
	static std::set<ScraperMediaSource> mdds = {
		ScraperMediaSource::Screenshot,
		ScraperMediaSource::Box2d,
		ScraperMediaSource::Box3d,
		ScraperMediaSource::Marquee,
		ScraperMediaSource::Wheel,
		ScraperMediaSource::TitleShot,
		ScraperMediaSource::Video,
		ScraperMediaSource::FanArt,
		ScraperMediaSource::Manual,
		ScraperMediaSource::BoxBack
	};

	return mdds;
}

bool HfsDBScraper::isSupportedPlatform(SystemData* system)
{
	std::string platformQueryParam;
	auto& platforms = system->getPlatformIds();

	for (auto platform : platforms)
		if (HfsDBDetail::platformIds().find(platform) != HfsDBDetail::platformIds().cend())
			return true;

	return false;
}

#endif
