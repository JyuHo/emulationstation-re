#include "scrapers/Scraper.h"

#include "FileData.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

// Where a media of a game goes, in the folder of its system
std::string Scraper::getSaveAsPath(FileData* game, const MetaDataId metadataId, const std::string& extension)
{
	const EsMediaPlace place = es_scraper_media_place(metadataId);
	const std::string folder = game->getSourceFileData()->getSystem()->getRootFolder()->getPath() + "/" + Utils::RustText::text(place.folder) + "/";
	if (!Utils::FileSystem::exists(folder))
		Utils::FileSystem::createDirectory(folder);

	return folder + Utils::FileSystem::getStem(game->getPath()) + "-" + Utils::RustText::text(place.suffix) + extension;
}
