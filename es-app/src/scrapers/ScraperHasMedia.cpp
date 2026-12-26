// The medias of a game that the filters of the scraper look at: the ones that the site has and that the player wants.
// Rust has the list: rust/es-utils/src/scraper.rs.
#include "scrapers/Scraper.h"

#include "FileData.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

namespace
{
	bool isWanted(void* /*context*/, EsText setting, bool isSource)
	{
		const std::string name = Utils::RustText::text(setting);
		return isSource ? !Settings::getInstance()->getString(name).empty() : Settings::getInstance()->getBool(name);
	}

	bool isThere(void* game, uint8_t id)
	{
		const std::string path = static_cast<FileData*>(game)->getMetadata(static_cast<MetaDataId>(id));
		return !path.empty() && Utils::FileSystem::exists(path);
	}

	bool isMissing(void* game, uint8_t id)
	{
		return !isThere(game, id);
	}
}   // namespace

uint32_t Scraper::getMediaSet()
{
	uint32_t result = 0;
	for (const auto media : getSupportedMedias())
		result |= 1U << media;
	return result;
}

bool Scraper::hasAnyMedia(FileData* file)
{
	return es_scraper_any_media(getMediaSet(), file, isWanted, isThere);
}

bool Scraper::hasMissingMedia(FileData* file)
{
	return es_scraper_any_media(getMediaSet(), file, isWanted, isMissing);
}
