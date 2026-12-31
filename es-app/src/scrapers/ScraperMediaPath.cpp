#include "scrapers/Scraper.h"

#include "FileData.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

// Where a media of a game goes, in the folder of its system
std::string Scraper::getSaveAsPath(FileData* game, const MetaDataId metadataId, const std::string& extension)
{
	const std::string root = game->getSourceFileData()->getSystem()->getRootFolder()->getPath();
	std::string folder;
	std::string path;
	es_scraper_save_path(view(root), view(game->getPath()), metadataId, view(extension), &folder, append, &path, append);
	if (!Utils::FileSystem::exists(folder))
		Utils::FileSystem::createDirectory(folder);

	return path;
}
