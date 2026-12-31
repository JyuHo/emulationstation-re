// Gamelist entry points: where the recovery fragments live, the load of one system (its gamelist
// and the recovery fragments), and the cleanup of that directory. The XML parsing and writing have
// their own files, as do the recovery fragments and the maintenance passes.
#include "Gamelist.h"
#include "GamelistInternal.h"

#include "FileData.h"
#include "FileFilterIndex.h"
#include "Genres.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <map>
#include <set>
#include <stack>
#include <string>
#include <unordered_map>
#include <vector>

std::string getGamelistRecoveryPath(SystemData* system)
{
	std::string path;
	es_gamelist_recovery_folder(Utils::RustText::view(Paths::getDataPath()), Utils::RustText::view(system->getName()), &path, Utils::RustText::append);
	return path;
}

void clearTemporaryGamelistRecovery(SystemData* system)
{	
	auto path = getGamelistRecoveryPath(system);
	Utils::FileSystem::deleteDirectoryFiles(path, true);
}

void parseGamelist(SystemData* system, std::unordered_map<std::string, FileData*>& fileMap)
{
	std::string xmlpath = system->getGamelistPath(false);

	auto size = Utils::FileSystem::getFileSize(xmlpath);
	if (size != 0)
		loadGamelistFile(xmlpath, system, fileMap, SIZE_MAX, true);

	auto files = Utils::FileSystem::getDirContent(getGamelistRecoveryPath(system), true);
	for (const auto& file : files)
		loadGamelistFile(file, system, fileMap, size, true);

	if (size != SIZE_MAX)
		system->setGamelistHash(size);
}
