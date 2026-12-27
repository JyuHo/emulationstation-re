// The fields of the games as the editor shows them: Rust knows what they are, and their translated names are here.
#include "MetaData.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

using Utils::RustText::view;

std::vector<MetaDataDecl> MetaDataList::mMetaDataDecls;

void MetaDataList::initMetadata()
{
	struct Label
	{
		MetaDataId id;
		std::string name;
		std::string prompt;
	};
	const Label labels[] = {
		{ Name, _("Name"), _("this game's name") },
		{ Desc, _("Description"), _("this game's description") },
		{ Genre, _("Genre"), _("enter game genre") },
		{ Tags, _("Tags"), _("tags") },
		{ SortName, _("Sort name"), _("enter game sort name") },
		{ Emulator, _("Emulator"), _("emulator") },
		{ Core, _("Core"), _("core") },
		{ Image, _("Image"), _("enter path to image") },
		{ Video, _("Video"), _("enter path to video") },
		{ Marquee, _("Logo"), _("enter path to logo") },
		{ Thumbnail, _("Box"), _("enter path to box") },
		{ FanArt, _("Fan art"), _("enter path to fan art") },
		{ TitleShot, _("Title shot"), _("enter path to title shot") },
		{ Manual, _("Manual"), _("enter path to manual") },
		{ Magazine, _("Magazine"), _("enter path to magazine") },
		{ Map, _("Map"), _("enter path to map") },
		{ Bezel, _("Bezel (16:9)"), _("enter path to bezel (16:9)") },
		{ Cartridge, _("Cartridge"), _("enter path to cartridge") },
		{ BoxArt, _("Alt BoxArt"), _("enter path to alt boxart") },
		{ BoxBack, _("Box backside"), _("enter path to box background") },
		{ Wheel, _("Wheel"), _("enter path to wheel") },
		{ Mix, _("Mix"), _("enter path to mix") },
		{ Rating, _("Rating"), _("enter rating") },
		{ ReleaseDate, _("Release date"), _("enter release date") },
		{ Developer, _("Developer"), _("this game's developer") },
		{ Publisher, _("Publisher"), _("this game's publisher") },
		{ Family, _("Game family"), _("this game's game family") },
		{ GenreIds, _("Genres"), _("enter game genres") },
		{ ArcadeSystemName, _("Arcade system"), _("this game's arcade system") },
		{ Players, _("Players"), _("this game's number of players") },
		{ Favorite, _("Favorite"), _("enter favorite") },
		{ Hidden, _("Hidden"), _("enter hidden") },
		{ KidGame, _("Kidgame"), _("enter kidgame") },
		{ PlayCount, _("Play count"), _("enter number of times played") },
		{ LastPlayed, _("Last played"), _("enter last played date") },
		{ Crc32, _("Crc32"), _("Crc32 checksum") },
		{ Md5, _("Md5"), _("Md5 checksum") },
		{ GameTime, _("Game time"), _("how long the game has been played in total (seconds)") },
		{ Language, _("Languages"), _("this game's languages") },
		{ Region, _("Region"), _("this game's region") },
		{ CheevosHash, _("Cheevos Hash"), _("Cheevos checksum") },
		{ CheevosId, _("Cheevos Game ID"), _("Cheevos Game ID") },
		{ ScraperId, _("Screenscraper Game ID"), _("Screenscraper Game ID") },
		{ MultiDisk, _("MultiDisk"), _("MultiDisk") },
		{ ParentGame, _("Parent game"), _("enter path to parent game") },
		{ DefaultVersion, _("Default version"), _("version launched for this game") }
	};

	mMetaDataDecls.clear();
	EsMetadataField field{};
	for (size_t i = 0; es_metadata_field(i, &field); i++)
	{
		const auto id = static_cast<MetaDataId>(field.id);
		for (const Label& label : labels)
			if (label.id == id)
				mMetaDataDecls.emplace_back(id, Utils::RustText::text(field.key), static_cast<MetaDataType>(field.kind), Utils::RustText::text(field.defaultValue),
				    field.isStatistic, label.name, label.prompt, field.isForFolders, field.isAttribute);
	}
}

MetaDataType MetaDataList::getType(MetaDataId id) const
{
	return static_cast<MetaDataType>(es_metadata_kind(id));
}

MetaDataType MetaDataList::getType(const std::string& name) const
{
	return getType(getId(name));
}

MetaDataId MetaDataList::getId(const std::string& key) const
{
	return exists(key) ? static_cast<MetaDataId>(es_metadata_find(view(key))) : MetaDataId::Name;
}

bool MetaDataList::exists(const std::string& key) const
{
	return es_metadata_find(view(key)) >= 0;
}
