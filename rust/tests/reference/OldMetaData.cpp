#include "reference/OldMetaData.h"

#include "LocaleES.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

namespace OldMetaData
{
int parentChanges = 0;

// MetaDataTables.cpp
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
		// Added since: ES did not keep the dates of these ones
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

// MetaData.cpp
MetaDataList::MetaDataList(MetaDataListType type) : mType(type), mWasChanged(false), mRelativeTo(nullptr)
{
	memset(mIndices, -1, sizeof(mIndices));
}

void MetaDataList::set(MetaDataId id, const std::string& value)
{
	if (id == MetaDataId::Name)
	{
		if (mName == value)
			return;

		mName = value;
		mWasChanged = true;
		return;
	}

	auto idx = mIndices[id];
	if (idx >= 0 && mValues[idx] == value)
		return;

	if (id == MetaDataId::ParentGame)
		parentChanges++;

#define IS_TRIMCHAR(c) (c == ' ' || c == '\t' || c == '\r' || c == '\n')

	if (MetaDataDetail::valueType(id) == MD_PATH && mRelativeTo != nullptr)
	{
		if (idx < 0)
		{
			if (value.size())
			{
				mIndices[id] = (int8_t)mValues.size();
				mValues.push_back(value[0] == '.' && value[1] == '/' ? value : Utils::FileSystem::createRelativePath(value, mRelativeTo->getStartPath(), true));
			}
		}
		else
			mValues[idx] = value[0] == '.' && value[1] == '/' ? value : Utils::FileSystem::createRelativePath(value, mRelativeTo->getStartPath(), true);
	}
	else
	{
		if (idx < 0)
		{
			if (value.size())
			{
				mIndices[id] = (int8_t)mValues.size();
				mValues.push_back(value.size() && IS_TRIMCHAR(value[0]) && IS_TRIMCHAR(value.back()) ? Utils::String::trim(value) : value);
			}
		}
		else
			mValues[idx] = value.size() && IS_TRIMCHAR(value[0]) && IS_TRIMCHAR(value.back()) ? Utils::String::trim(value) : value;
	}

	mWasChanged = true;
}

const std::string MetaDataList::get(MetaDataId id, bool resolveRelativePaths) const
{
	if (id == MetaDataId::Name)
		return mName;

	auto idx = mIndices[id];
	if (idx >= 0)
	{

		if (resolveRelativePaths && MetaDataDetail::valueType(id) == MD_PATH && mRelativeTo != nullptr)
			return Utils::FileSystem::resolveRelativePath(mValues[idx]/*it->second*/, mRelativeTo->getStartPath(), true);

		return mValues[idx];
	}

	return MetaDataDetail::defaultValue(id);
}

void MetaDataList::set(const std::string& key, const std::string& value)
{
	if (!MetaDataDetail::isKnownKey(key))
		return;

	set(getId(key), value);
}

bool MetaDataList::exists(const std::string& key) const
{
	return MetaDataDetail::isKnownKey(key);
}

const std::string MetaDataList::get(const std::string& key, bool resolveRelativePaths) const
{
	if (!MetaDataDetail::isKnownKey(key))
		return "";

	return get(getId(key), resolveRelativePaths);
}

int MetaDataList::getInt(MetaDataId id) const
{
	return atoi(get(id).c_str());
}

float MetaDataList::getFloat(MetaDataId id) const
{
	return Utils::String::toFloat(get(id));
}

bool MetaDataList::wasChanged() const
{
	return mWasChanged;
}

void MetaDataList::resetChangedFlag()
{
	mWasChanged = false;
}

std::string MetaDataList::getRelativeRootPath()
{
	if (mRelativeTo)
		return mRelativeTo->getStartPath();

	return "";
}

// MetaDataXml.cpp
void MetaDataList::loadFromXML(MetaDataListType type, const Utils::Xml::Node& node, const OldSystem* system)
{
	mType = type;
	mRelativeTo = system;

	mUnKnownElements.clear();
	mScrapeDates.clear();

	std::string value;
	std::string relativeTo = mRelativeTo->getStartPath();

	bool preloadMedias = Settings::PreloadMedias();
	if (preloadMedias && Settings::ParseGamelistOnly())
		preloadMedias = false;

	for (Utils::Xml::Node xelement = node.firstChild(); xelement; xelement = xelement.next())
	{
		std::string name = xelement.name();

		if (name == "scrap")
		{
			if (!xelement.attribute("name").empty() && !xelement.attribute("date").empty())
			{
				int scraperId = MetaDataDetail::scraperId(xelement.attribute("name"));
				if (scraperId < 0)
					continue;

				Utils::Time::DateTime dateTime(xelement.attribute("date"));
				if (!dateTime.isValid())
					continue;

				mScrapeDates[scraperId] = dateTime;
			}

			continue;
		}

		if (!MetaDataDetail::isKnownKey(name))
		{
			if (name == "hash" || name == "path")
				continue;

			value = xelement.text();
			if (!value.empty())
				mUnKnownElements.emplace_back(name, value, true);

			continue;
		}

		const MetaDataDecl& mdd = getMDD()[MetaDataDetail::indexOf(getId(name))];
		if (mdd.isAttribute)
			continue;

		value = xelement.text();

		if (mdd.id == MetaDataId::Name)
		{
			mName = value;
			continue;
		}

		if (mdd.id == MetaDataId::GenreIds)
			continue;

		if (value == mdd.defaultValue)
			continue;

		if (mdd.type == MD_BOOL)
			value = Utils::String::toLower(value);

		if (preloadMedias && mdd.type == MD_PATH && (mdd.id == MetaDataId::Image || mdd.id == MetaDataId::Thumbnail || mdd.id == MetaDataId::Marquee || mdd.id == MetaDataId::Video) &&
		    !Utils::FileSystem::exists(Utils::FileSystem::resolveRelativePath(value, relativeTo, true)))
			continue;

		set(mdd.id, value);
	}

	for (const auto& [name, attribute] : node.attributes())
	{
		if (!MetaDataDetail::isKnownKey(name))
		{
			value = attribute;
			if (!value.empty())
				mUnKnownElements.emplace_back(name, value, false);

			continue;
		}

		const MetaDataDecl& mdd = getMDD()[MetaDataDetail::indexOf(getId(name))];
		if (!mdd.isAttribute)
			continue;

		value = attribute;

		if (value == mdd.defaultValue)
			continue;

		if (mdd.type == MD_BOOL)
			value = Utils::String::toLower(value);

		if (mdd.id == MetaDataId::Name)
			mName = value;
		else
			set(mdd.id, value);
	}
}

// Add migration for alternative formats & old tags
void MetaDataList::migrate(const Utils::Xml::Node& node)
{
	if (get(MetaDataId::Crc32).empty())
	{
		Utils::Xml::Node xelement = node.child("hash");
		if (xelement)
			set(MetaDataId::Crc32, xelement.text());
	}
}

void MetaDataList::appendToXML(Utils::Xml::Node& parent, bool ignoreDefaults, const std::string& relativeTo, bool fullPaths) const
{
	const std::vector<MetaDataDecl>& mdd = getMDD();

	for (auto mddIter = mdd.cbegin(); mddIter != mdd.cend(); mddIter++)
	{
		if (mddIter->id == 0)
		{
			parent.appendChild("name").setText(mName);
			continue;
		}

		// Don't save GenreIds
		if (mddIter->id == MetaDataId::GenreIds)
			continue;

		auto idx = mIndices[mddIter->id];
		if (idx >= 0)
		{
			// we have this value!
			// if it's just the default (and we ignore defaults), don't write it
			if (ignoreDefaults && mValues[idx] == mddIter->defaultValue)
				continue;

			// try and make paths relative if we can
			std::string value = mValues[idx];
			if (mddIter->type == MD_PATH)
			{
				if (fullPaths && mRelativeTo != nullptr)
					value = Utils::FileSystem::resolveRelativePath(value, mRelativeTo->getStartPath(), true);
				else
					value = Utils::FileSystem::createRelativePath(value, relativeTo, true);
			}

			if (mddIter->isAttribute)
				parent.addAttribute(mddIter->key, value);
			else
				parent.appendChild(mddIter->key).setText(value);
		}
	}

	for (const std::tuple<std::string, std::string, bool>& element : mUnKnownElements)
	{
		bool isElement = std::get<2>(element);
		if (isElement)
			parent.appendChild(std::get<0>(element)).setText(std::get<1>(element));
		else
			parent.addAttribute(std::get<0>(element), std::get<1>(element));
	}

	if (mScrapeDates.size() > 0)
	{
		for (const auto& scrapeDate : mScrapeDates)
		{
			std::string name = MetaDataDetail::scraperName(scrapeDate.first);

			if (!name.empty())
			{
				auto scraper = parent.appendChild("scrap");
				scraper.addAttribute("name", name);
				scraper.addAttribute("date", scrapeDate.second.getIsoString());
			}
		}
	}
}

void MetaDataList::setScrapeDate(const std::string& scraper)
{
	int id = MetaDataDetail::scraperId(scraper);
	if (id < 0)
		return;

	mScrapeDates[id] = Utils::Time::DateTime::now();
	mWasChanged = true;
}

Utils::Time::DateTime* MetaDataList::getScrapeDate(const std::string& scraper)
{
	int id = MetaDataDetail::scraperId(scraper);
	if (id >= 0)
	{
		auto itd = mScrapeDates.find(id);
		if (itd != mScrapeDates.cend())
			return &itd->second;
	}

	return nullptr;
}

// MetaDataImport.cpp
void MetaDataList::importScrappedMetadata(const MetaDataList& source)
{
	unsigned int type = MetaDataImportType::Types::ALL;

	if (Settings::getInstance()->getString("Scraper") == "ScreenScraper")
	{
		if (Settings::getInstance()->getString("ScrapperImageSrc").empty())
			type &= ~static_cast<unsigned int>(MetaDataImportType::Types::IMAGE);

		if (Settings::getInstance()->getString("ScrapperThumbSrc").empty())
			type &= ~static_cast<unsigned int>(MetaDataImportType::Types::THUMB);

		if (Settings::getInstance()->getString("ScrapperLogoSrc").empty())
			type &= ~static_cast<unsigned int>(MetaDataImportType::Types::MARQUEE);

		if (!Settings::getInstance()->getBool("ScrapeVideos"))
			type &= ~static_cast<unsigned int>(MetaDataImportType::Types::VIDEO);

		if (!Settings::getInstance()->getBool("ScrapeFanart"))
			type &= ~static_cast<unsigned int>(MetaDataImportType::Types::FANART);

		if (!Settings::getInstance()->getBool("ScrapeBoxBack"))
			type &= ~static_cast<unsigned int>(MetaDataImportType::Types::BOXBACK);

		if (!Settings::getInstance()->getBool("ScrapeTitleShot"))
			type &= ~static_cast<unsigned int>(MetaDataImportType::Types::TITLESHOT);

		if (!Settings::getInstance()->getBool("ScrapeMap"))
			type &= ~static_cast<unsigned int>(MetaDataImportType::Types::MAP);

		if (!Settings::getInstance()->getBool("ScrapeManual"))
			type &= ~static_cast<unsigned int>(MetaDataImportType::Types::MANUAL);

		if (!Settings::getInstance()->getBool("ScrapeCartridge"))
			type &= ~static_cast<unsigned int>(MetaDataImportType::Types::CARTRIDGE);
	}

	bool scapeNames = Settings::getInstance()->getBool("ScrapeNames");
	bool scrapeDescription = Settings::getInstance()->getBool("ScrapeDescription");

	for (const auto& mdd : getMDD())
	{
		if (mdd.isStatistic && mdd.id != MetaDataId::ScraperId)
			continue;

		if (mdd.id == MetaDataId::KidGame || mdd.id == MetaDataId::Tags)   // Not scrapped yet
			continue;

		if (mdd.id == MetaDataId::Name && !scapeNames)
		{
			if (!get(mdd.id).empty())
				continue;
		}

		if (mdd.id == MetaDataId::Desc && !scrapeDescription)
		{
			if (!get(mdd.id).empty())
				continue;
		}

		if (mdd.id == MetaDataId::Region || mdd.id == MetaDataId::Language)   // Not scrapped
			continue;

		if (mdd.id == MetaDataId::Favorite || mdd.id == MetaDataId::Hidden || mdd.id == MetaDataId::Emulator || mdd.id == MetaDataId::Core || mdd.id == MetaDataId::ParentGame)
			continue;

		// Corrected with the page of the metadata: they were erased
		if (mdd.id == MetaDataId::SortName || ((mdd.id == MetaDataId::Bezel || mdd.id == MetaDataId::Magazine) && source.get(mdd.id).empty()))
			continue;

		if (mdd.id == MetaDataId::Image && (source.get(mdd.id).empty() || (type & static_cast<unsigned int>(MetaDataImportType::Types::IMAGE)) != static_cast<unsigned int>(MetaDataImportType::Types::IMAGE)))
			continue;

		if (mdd.id == MetaDataId::Thumbnail && (source.get(mdd.id).empty() || (type & static_cast<unsigned int>(MetaDataImportType::Types::THUMB)) != static_cast<unsigned int>(MetaDataImportType::Types::THUMB)))
			continue;

		if (mdd.id == MetaDataId::Marquee && (source.get(mdd.id).empty() || (type & static_cast<unsigned int>(MetaDataImportType::Types::MARQUEE)) != static_cast<unsigned int>(MetaDataImportType::Types::MARQUEE)))
			continue;

		if (mdd.id == MetaDataId::Video && (source.get(mdd.id).empty() || (type & static_cast<unsigned int>(MetaDataImportType::Types::VIDEO)) != static_cast<unsigned int>(MetaDataImportType::Types::VIDEO)))
			continue;

		if (mdd.id == MetaDataId::TitleShot && (source.get(mdd.id).empty() || (type & static_cast<unsigned int>(MetaDataImportType::Types::TITLESHOT)) != static_cast<unsigned int>(MetaDataImportType::Types::TITLESHOT)))
			continue;

		if (mdd.id == MetaDataId::FanArt && (source.get(mdd.id).empty() || (type & static_cast<unsigned int>(MetaDataImportType::Types::FANART)) != static_cast<unsigned int>(MetaDataImportType::Types::FANART)))
			continue;

		if (mdd.id == MetaDataId::BoxBack && (source.get(mdd.id).empty() || (type & static_cast<unsigned int>(MetaDataImportType::Types::BOXBACK)) != static_cast<unsigned int>(MetaDataImportType::Types::BOXBACK)))
			continue;

		if (mdd.id == MetaDataId::Map && (source.get(mdd.id).empty() || (type & static_cast<unsigned int>(MetaDataImportType::Types::MAP)) != static_cast<unsigned int>(MetaDataImportType::Types::MAP)))
			continue;

		if (mdd.id == MetaDataId::Manual && (source.get(mdd.id).empty() || (type & static_cast<unsigned int>(MetaDataImportType::Types::MANUAL)) != static_cast<unsigned int>(MetaDataImportType::Types::MANUAL)))
			continue;

		if (mdd.id == MetaDataId::Cartridge && (source.get(mdd.id).empty() || (type & static_cast<unsigned int>(MetaDataImportType::Types::CARTRIDGE)) != static_cast<unsigned int>(MetaDataImportType::Types::CARTRIDGE)))
			continue;

		if (mdd.id == MetaDataId::Rating && source.getFloat(mdd.id) < 0)
			continue;

		set(mdd.id, source.get(mdd.id));
	}

	if (Utils::String::startsWith(source.getName(), "ZZZ(notgame)"))
		set(MetaDataId::Hidden, "true");
}
}   // namespace OldMetaData
