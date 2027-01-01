// What a scraper found goes into the game, except the medias that the settings of ScreenScraper turn off. The names
// and the descriptions that the game already has are only replaced if the settings ask for it.
#include "MetaData.h"
#include "MetaDataInternal.h"

#include "Settings.h"
#include "es_rust.h"
#include "es_rust_app_custom_filters.h"
#include "utils/RustText.h"

namespace
{
	const EsScraperSettingsHost kSettingsHost = {
		nullptr,
		[](void*, EsText key, void* out, EsAppend append)
		{
		    const std::string value = Settings::getInstance()->getString(Utils::RustText::text(key));
		    append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
		},
		[](void*, EsText key)
		{ return Settings::getInstance()->getBool(Utils::RustText::text(key)); },
	};
}   // namespace

void MetaDataList::importScrappedMetadata(const MetaDataList& source)
{
	Settings* settings = Settings::getInstance();
	const MetaDataDetail::Folder folder(mSystemFolder);
	const MetaDataDetail::Folder sourceFolder(source.mSystemFolder);
	const EsMetadataHost host = MetaDataDetail::host();
	const uint64_t skipped = es_metadata_skipped_scraped_medias(&kSettingsHost);
	es_metadata_import(mFields.get(), source.mFields.get(), settings->getBool("ScrapeNames"), settings->getBool("ScrapeDescription"),
	    skipped, folder.get(), sourceFolder.get(), &host);
}
