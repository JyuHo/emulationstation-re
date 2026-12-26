// Declaration table of the metadata and the lookups built from it: initMetadata fills the keys,
// the defaults and the types once, and the XML and import halves read them through the accessors
// below. The table order is the order of the metadata editor and of the gamelist attributes.
#include "MetaData.h"
#include "MetaDataInternal.h"

#include "LocaleES.h"

#include <map>
#include <string>
#include <vector>

std::vector<MetaDataDecl> MetaDataList::mMetaDataDecls;

namespace
{
	std::map<MetaDataId, int> sIndexes;
	std::vector<std::string> sDefaults;
	std::vector<MetaDataType> sTypes;
	std::map<std::string, MetaDataId> sIds;

	// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
	const std::map<std::string, int> sScrapers = {
		{ "ScreenScraper", 0 },
		{ "TheGamesDB", 1 },
		{ "HfsDB", 2 },
		{ "ArcadeDB", 3 },
		{ "IGDB", 4 },
		{ "Steam", 5 },
		{ "SteamGridDB", 6 }
	};
}   // namespace

// The keys are the gamelist tags, and the table order is the order of the metadata editor. MD_PATH
// values are stored relative to the system start path; isAttribute writes one as an XML attribute.
void MetaDataList::initMetadata()
{
	MetaDataDecl gameDecls[] = {
		// key,             type,                   default,            statistic,  name in GuiMetaDataEd,  prompt in GuiMetaDataEd
		{ Name, "name", MD_STRING, "", false, _("Name"), _("this game's name"), true },
		{ Desc, "desc", MD_MULTILINE_STRING, "", false, _("Description"), _("this game's description"), true },

		{ Genre, "genre", MD_STRING, "", false, _("Genre"), _("enter game genre"), false },

		{ Tags, "tags", MD_STRING, "", false, _("Tags"), _("tags"), true },
		{ SortName, "sortname", MD_STRING, "", false, _("Sort name"), _("enter game sort name"), true },

		// Windows & recalbox gamelist.xml compatiblity -> Set as statistic to hide it from metadata editor
		{ Emulator, "emulator", MD_LIST, "", true, _("Emulator"), _("emulator"), false },
		{ Core, "core", MD_LIST, "", true, _("Core"), _("core"), false },

		{ Image, "image", MD_PATH, "", false, _("Image"), _("enter path to image"), true },
		{ Video, "video", MD_PATH, "", false, _("Video"), _("enter path to video"), false },
		{ Marquee, "marquee", MD_PATH, "", false, _("Logo"), _("enter path to logo"), true },
		{ Thumbnail, "thumbnail", MD_PATH, "", false, _("Box"), _("enter path to box"), false },

		{ FanArt, "fanart", MD_PATH, "", false, _("Fan art"), _("enter path to fan art"), true },
		{ TitleShot, "titleshot", MD_PATH, "", false, _("Title shot"), _("enter path to title shot"), true },
		{ Manual, "manual", MD_PATH, "", false, _("Manual"), _("enter path to manual"), true },
		{ Magazine, "magazine", MD_PATH, "", false, _("Magazine"), _("enter path to magazine"), true },
		{ Map, "map", MD_PATH, "", false, _("Map"), _("enter path to map"), true },
		{ Bezel, "bezel", MD_PATH, "", false, _("Bezel (16:9)"), _("enter path to bezel (16:9)"), true },

		// Non scrappable /editable medias
		{ Cartridge, "cartridge", MD_PATH, "", true, _("Cartridge"), _("enter path to cartridge"), true },
		{ BoxArt, "boxart", MD_PATH, "", true, _("Alt BoxArt"), _("enter path to alt boxart"), true },
		{ BoxBack, "boxback", MD_PATH, "", false, _("Box backside"), _("enter path to box background"), true },
		{ Wheel, "wheel", MD_PATH, "", true, _("Wheel"), _("enter path to wheel"), true },
		{ Mix, "mix", MD_PATH, "", true, _("Mix"), _("enter path to mix"), true },

		{ Rating, "rating", MD_RATING, "0.000000", false, _("Rating"), _("enter rating"), false },
		{ ReleaseDate, "releasedate", MD_DATE, "not-a-date-time", false, _("Release date"), _("enter release date"), false },
		{ Developer, "developer", MD_STRING, "", false, _("Developer"), _("this game's developer"), false },
		{ Publisher, "publisher", MD_STRING, "", false, _("Publisher"), _("this game's publisher"), false },

		{ Family, "family", MD_STRING, "", false, _("Game family"), _("this game's game family"), false },

		// GenreIds is not serialized
		{ GenreIds, "genres", MD_STRING, "", false, _("Genres"), _("enter game genres"), false },

		{ ArcadeSystemName, "arcadesystemname", MD_STRING, "", false, _("Arcade system"), _("this game's arcade system"), false },

		{ Players, "players", MD_STRING, "", false, _("Players"), _("this game's number of players"), false },
		{ Favorite, "favorite", MD_BOOL, "false", false, _("Favorite"), _("enter favorite"), false },
		{ Hidden, "hidden", MD_BOOL, "false", false, _("Hidden"), _("enter hidden"), true },
		{ KidGame, "kidgame", MD_BOOL, "false", false, _("Kidgame"), _("enter kidgame"), false },
		{ PlayCount, "playcount", MD_INT, "0", true, _("Play count"), _("enter number of times played"), false },
		{ LastPlayed, "lastplayed", MD_TIME, "0", true, _("Last played"), _("enter last played date"), false },

		{ Crc32, "crc32", MD_STRING, "", true, _("Crc32"), _("Crc32 checksum"), false },
		{ Md5, "md5", MD_STRING, "", true, _("Md5"), _("Md5 checksum"), false },

		{ GameTime, "gametime", MD_INT, "0", true, _("Game time"), _("how long the game has been played in total (seconds)"), false },

		{ Language, "lang", MD_STRING, "", false, _("Languages"), _("this game's languages"), false },
		{ Region, "region", MD_STRING, "", false, _("Region"), _("this game's region"), false },

		{ CheevosHash, "cheevosHash", MD_STRING, "", true, _("Cheevos Hash"), _("Cheevos checksum"), false },
		{ CheevosId, "cheevosId", MD_INT, "", true, _("Cheevos Game ID"), _("Cheevos Game ID"), false },

		{ ScraperId, "id", MD_INT, "", true, _("Screenscraper Game ID"), _("Screenscraper Game ID"), false, true },

		{ MultiDisk, "multidisk", MD_STRING, "", true, _("MultiDisk"), _("MultiDisk"), false },
		{ ParentGame, "parent", MD_PATH, "", false, _("Parent game"), _("enter path to parent game"), false },
		{ DefaultVersion, "defaultversion", MD_PATH, "", true, _("Default version"), _("version launched for this game"), false }
	};

	mMetaDataDecls = std::vector<MetaDataDecl>(gameDecls, gameDecls + sizeof(gameDecls) / sizeof(gameDecls[0]));

	sIndexes.clear();
	for (int i = 0; i < (int)mMetaDataDecls.size(); i++)
		sIndexes[mMetaDataDecls[i].id] = i;

	const int maxID = (int)mMetaDataDecls.size() + 1;
	sDefaults.assign(maxID, "");
	sTypes.assign(maxID, MD_STRING);

	for (auto iter = mMetaDataDecls.cbegin(); iter != mMetaDataDecls.cend(); iter++)
	{
		sDefaults[iter->id] = iter->defaultValue;
		sTypes[iter->id] = iter->type;
		sIds[iter->key] = iter->id;
	}
}

MetaDataType MetaDataList::getType(MetaDataId id) const
{
	return MetaDataDetail::valueType(id);
}

MetaDataType MetaDataList::getType(const std::string name) const   // NOLINT(performance-unnecessary-value-param)
{
	return getType(getId(name));
}

MetaDataId MetaDataList::getId(const std::string& key) const
{
	return sIds[key];
}

namespace MetaDataDetail
{
	int indexOf(MetaDataId id)
	{
		auto it = sIndexes.find(id);
		return it == sIndexes.cend() ? -1 : it->second;
	}

	const std::string& defaultValue(MetaDataId id)
	{
		return sDefaults[id];
	}

	MetaDataType valueType(MetaDataId id)
	{
		return sTypes[id];
	}

	bool isKnownKey(const std::string& key)
	{
		return sIds.find(key) != sIds.cend();
	}

	const std::map<std::string, int>& scraperIds()
	{
		return sScrapers;
	}

	int scraperId(const std::string& name)
	{
		auto it = sScrapers.find(name);
		return it == sScrapers.cend() ? -1 : it->second;
	}

	std::string scraperName(int id)
	{
		for (auto& scraper : sScrapers)
			if (scraper.second == id)
				return scraper.first;

		return "";
	}
}   // namespace MetaDataDetail
