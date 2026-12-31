// Replacement of the gamelist.xml of a system: the recovery files are removed once it holds their data,
// and a file that ES could not read is kept aside, because the games after the error would be lost.
#include "GamelistWrite.h"
#include "GamelistInternal.h"

#include "Log.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/XmlDocument.h"

#include <string>

void writeGamelist(SystemData* system, const Utils::Xml::Document& document)
{
	// The folders leading up to this path must exist, or the write will fail
	std::string path(system->getGamelistPath(true));
	Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(path));

	if (!document.save(path))
		LOG(LogError) << "Error saving gamelist.xml to \"" << path << "\" (for system " << system->getName() << ")!";
	else
		clearTemporaryGamelistRecovery(system);
}

bool keepDamagedGamelist(const std::string& path)
{
	if (Utils::FileSystem::getFileSize(path) == 0)
		return true;   // nothing to lose

	std::string copy;
	es_gamelist_damaged_path(Utils::RustText::view(path), &copy, Utils::RustText::append);
	Utils::FileSystem::removeFile(copy);
	if (!Utils::FileSystem::copyFile(path, copy))
	{
		LOG(LogError) << "Unable to keep the damaged gamelist in \"" << copy << "\": it is left as it is";
		return false;
	}

	LOG(LogWarning) << "The damaged gamelist is kept in \"" << copy << "\"";
	return true;
}
