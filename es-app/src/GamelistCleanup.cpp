// Cleanup of a gamelist: entries that no longer exist are dropped, missing media are resolved from
// the conventional image, video and manual folders, new files are added (es-utils/src/gamelist.rs),
// and the unknown files left in those media folders are deleted.
#include "Gamelist.h"
#include "GamelistGames.h"
#include "GamelistInternal.h"
#include "GamelistWrite.h"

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

using Utils::RustText::view;

static void removeUnusedMedias(SystemData* system, const std::set<std::string>& inUse)
{
	for (const auto& file : Utils::FileSystem::getDirContent(system->getStartPath(), true))
	{
		if (!es_gamelist_is_media(view(file), view(system->getStartPath())) || inUse.contains(Utils::FileSystem::getCanonicalPath(file)) || Utils::FileSystem::isDirectory(file))
			continue;

		LOG(LogInfo) << "CleanupGamelist : Remove unknown file " << file << " to system " << system->getName();
		Utils::FileSystem::removeFile(file);
	}
}

void cleanupGamelist(SystemData* system)
{
	if (!system->isGameSystem() || system->isCollection() || (!Settings::HiddenSystemsShowGames() && !system->isVisible()))   //  || system->hasPlatformId(PlatformIds::IMAGEVIEWER)
		return;

	FolderData* rootFolder = system->getRootFolder();
	if (rootFolder == nullptr)
	{
		LOG(LogError) << "CleanupGamelist : Found no root folder for system \"" << system->getName() << "\"!";
		return;
	}

	std::string xmlReadPath = system->getGamelistPath(false);
	if (!Utils::FileSystem::exists(xmlReadPath))
		return;

	Utils::Xml::Document doc;
	std::string error;
	if (!doc.read(xmlReadPath, error))
	{
		LOG(LogError) << "CleanupGamelist : Error parsing XML file \"" << xmlReadPath << "\"!\n	" << error;
		return;
	}

	Utils::Xml::Node root = doc.root().child("gameList");
	if (!root)
	{
		LOG(LogError) << "CleanupGamelist : Could not find <gameList> node in gamelist \"" << xmlReadPath << "\"!";
		return;
	}

	const auto files = rootFolder->getFilesRecursive(GAME | FOLDER, false, nullptr, false);
	const EsText folder = view(system->getStartPath());
	const EsGamelistHost host = gamelistHost();

	// What was found since ES started is only in memory and in the recovery files, that are removed below
	const size_t updated = es_gamelist_update(root.document(), root.index(), GamelistGames(changedFiles(system)).get(), folder, &host);

	std::vector<std::string> inUse;
	const bool cleaned = es_gamelist_clean(root.document(), root.index(), GamelistGames(files).get(), folder, &host, &inUse, Utils::RustText::addItem);
	const bool dirty = updated > 0 || cleaned;

	removeUnusedMedias(system, { inUse.cbegin(), inUse.cend() });

	// Now write the file
	if (dirty)
	{
		std::string xmlWritePath(system->getGamelistPath(true));
		std::string oldXml = xmlWritePath + ".old";
		Utils::FileSystem::removeFile(oldXml);
		Utils::FileSystem::copyFile(xmlWritePath, oldXml);

		writeGamelist(system, doc);
	}
	else
		clearTemporaryGamelistRecovery(system);
}
