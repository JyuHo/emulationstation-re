// Scraper import: the fields the current scraper can provide are copied from the source list, and
// the media the user disabled are skipped. Names and descriptions only overwrite when the matching
// option is set, so a second scrape can fill the gaps without destroying edits.
#include "MetaData.h"

#include "Settings.h"
#include "utils/StringUtil.h"

#include <string>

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

		// No scraper gives a sort name, and not all of them have these medias: the game keeps its own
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
