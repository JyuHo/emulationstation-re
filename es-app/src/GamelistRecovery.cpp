// Recovery fragments of a gamelist: ES writes the metadata of a game to a per-game XML in the
// recovery folder, reads them on the next start, and removes them once the real gamelist holds the
// data. updateGamelist merges the dirty files back into gamelist.xml.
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

bool saveToGamelistRecovery(FileData* file)
{
	if (!Settings::getInstance()->getBool("SaveGamelistsOnExit"))
		return false;

	SystemData* system = file->getSourceFileData()->getSystem();
	if (!Settings::HiddenSystemsShowGames() && !system->isVisible())
		return false;

	std::string fp = file->getFullPath();
	fp = Utils::FileSystem::createRelativePath(file->getFullPath(), system->getRootFolder()->getFullPath(), true);
	fp = Utils::FileSystem::getParent(fp) + "/" + Utils::FileSystem::getStem(fp) + ".xml";

	std::string path = Utils::FileSystem::getAbsolutePath(fp, getGamelistRecoveryPath(system));
	path = Utils::FileSystem::getCanonicalPath(path);

	return saveToXml(file, path);
}

bool removeFromGamelistRecovery(FileData* file)
{
	SystemData* system = file->getSourceFileData()->getSystem();
	if (system == nullptr)
		return false;

	std::string fp = file->getFullPath();
	fp = Utils::FileSystem::createRelativePath(file->getFullPath(), system->getRootFolder()->getFullPath(), true);
	fp = Utils::FileSystem::getParent(fp) + "/" + Utils::FileSystem::getStem(fp) + ".xml";

	std::string path = Utils::FileSystem::getAbsolutePath(fp, getGamelistRecoveryPath(system));
	path = Utils::FileSystem::getCanonicalPath(path);

	if (Utils::FileSystem::exists(path))
		return Utils::FileSystem::removeFile(path);

	return false;
}

bool hasDirtyFile(SystemData* system)
{
	if (system == nullptr || !system->isGameSystem() || (!Settings::HiddenSystemsShowGames() && !system->isVisible()))   // || system->hasPlatformId(PlatformIds::IMAGEVIEWER))
		return false;

	FolderData* rootFolder = system->getRootFolder();
	if (rootFolder == nullptr)
		return false;

	for (auto file : rootFolder->getFilesRecursive(GAME | FOLDER))
		if (file->getMetadata().wasChanged())
			return true;

	return false;
}

std::vector<FileData*> changedFiles(SystemData* system)
{
	std::vector<FileData*> changed;
	for (FileData* file : system->getRootFolder()->getFilesRecursive(GAME | FOLDER, false, nullptr, false))
		if (file->getSystem() == system && file->getMetadata().wasChanged())
			changed.push_back(file);
	return changed;
}

// The real gamelist is read back, the nodes of the dirty files are removed and rewritten from their
// in-memory metadata, and the file is saved only when something changed. Reading it first keeps the
// entries and tags that this run did not touch, which the in-memory tree does not know about.
void updateGamelist(SystemData* system)
{
	// We do this by reading the XML again, adding changes and then writing it back,
	// because there might be information missing in our systemdata which would then miss in the new XML.
	// We have the complete information for every game though, so we can simply remove a game
	// we already have in the system from the XML, and then add it back from its GameData information...

	if (system == nullptr || Settings::IgnoreGamelist())
		return;

	if (!system->isGameSystem() || system->isCollection() || (!Settings::HiddenSystemsShowGames() && system->isHidden()))
		return;

	FolderData* rootFolder = system->getRootFolder();
	if (rootFolder == nullptr)
	{
		LOG(LogError) << "Found no root folder for system \"" << system->getName() << "\"!";
		return;
	}

	const std::vector<FileData*> dirtyFiles = changedFiles(system);

	if (dirtyFiles.size() == 0)
	{
		clearTemporaryGamelistRecovery(system);
		return;
	}

	Utils::Xml::Document doc;
	Utils::Xml::Node root;
	std::string xmlReadPath = system->getGamelistPath(false);

	if (Utils::FileSystem::exists(xmlReadPath))
	{
		// parse an existing file first
		std::string error;
		if (!doc.read(xmlReadPath, error))
			LOG(LogError) << "Error parsing XML file \"" << xmlReadPath << "\"!\n	" << error;

		root = doc.root().child("gameList");
		if (!root)
			LOG(LogError) << "Could not find <gameList> node in gamelist \"" << xmlReadPath << "\"!";

		// what could not be read is about to be lost
		if ((!error.empty() || !root) && !keepDamagedGamelist(xmlReadPath))
			return;
	}

	if (!root)   // an empty gamelist to append to
		root = doc.root().appendChild("gameList");

	const EsGamelistHost host = gamelistHost();
	const size_t numUpdated = es_gamelist_update(root.document(), root.index(), GamelistGames(dirtyFiles).get(), Utils::RustText::view(system->getStartPath()), &host);

	// Now write the file
	if (numUpdated > 0)
	{
		LOG(LogInfo) << "Added/Updated " << numUpdated << " entities in '" << xmlReadPath << "'";
		writeGamelist(system, doc);
	}
	else
		clearTemporaryGamelistRecovery(system);
}
