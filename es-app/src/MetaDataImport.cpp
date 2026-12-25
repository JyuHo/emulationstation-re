// What a scraper found goes into the game, except the medias that the settings of ScreenScraper turn off. The names
// and the descriptions that the game already has are only replaced if the settings ask for it.
#include "MetaData.h"
#include "MetaDataInternal.h"

#include "Settings.h"
#include "es_rust.h"

namespace
{
	uint64_t skippedMedias()
	{
		Settings* settings = Settings::getInstance();
		if (settings->getString("Scraper") != "ScreenScraper")
			return 0;

		uint64_t skipped = 0;
		const auto skipUnless = [&skipped](bool isWanted, MetaDataId id)
		{
			if (!isWanted)
				skipped |= uint64_t{ 1 } << id;
		};
		skipUnless(!settings->getString("ScrapperImageSrc").empty(), MetaDataId::Image);
		skipUnless(!settings->getString("ScrapperThumbSrc").empty(), MetaDataId::Thumbnail);
		skipUnless(!settings->getString("ScrapperLogoSrc").empty(), MetaDataId::Marquee);
		skipUnless(settings->getBool("ScrapeVideos"), MetaDataId::Video);
		skipUnless(settings->getBool("ScrapeFanart"), MetaDataId::FanArt);
		skipUnless(settings->getBool("ScrapeBoxBack"), MetaDataId::BoxBack);
		skipUnless(settings->getBool("ScrapeTitleShot"), MetaDataId::TitleShot);
		skipUnless(settings->getBool("ScrapeMap"), MetaDataId::Map);
		skipUnless(settings->getBool("ScrapeManual"), MetaDataId::Manual);
		return skipped;
	}
}   // namespace

void MetaDataList::importScrappedMetadata(const MetaDataList& source)
{
	Settings* settings = Settings::getInstance();
	const MetaDataDetail::Folder folder(mSystemFolder);
	const MetaDataDetail::Folder sourceFolder(source.mSystemFolder);
	const EsMetadataHost host = MetaDataDetail::host();
	es_metadata_import(mFields.get(), source.mFields.get(), settings->getBool("ScrapeNames"), settings->getBool("ScrapeDescription"),
	    skippedMedias(), folder.get(), sourceFolder.get(), &host);
}
