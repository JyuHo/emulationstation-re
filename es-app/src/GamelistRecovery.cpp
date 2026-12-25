// Recovery fragments of a gamelist: ES writes the metadata of a game to a per-game XML in the
// recovery folder, reads them on the next start, and removes them once the real gamelist holds the
// data. updateGamelist merges the dirty files back into gamelist.xml.
#include "Gamelist.h"
#include "GamelistChanges.h"
#include "GamelistInternal.h"

#include "FileData.h"
#include "FileFilterIndex.h"
#include "Genres.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/XmlFile.h"

#include <pugixml/src/pugixml.hpp>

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

std::vector<FileData*> getChangedFiles(SystemData* system)
{
	std::vector<FileData*> changedFiles;
	for (auto file : system->getRootFolder()->getFilesRecursive(GAME | FOLDER, false, nullptr, false))
		if (file->getSystem() == system && file->getMetadata().wasChanged())
			changedFiles.push_back(file);

	return changedFiles;
}

int updateChangedFiles(pugi::xml_node& root, SystemData* system, const std::vector<FileData*>& changedFiles)
{
	int numUpdated = 0;

	std::map<std::string, pugi::xml_node> xmlMap;

	for (pugi::xml_node fileNode : root.children())
	{
		pugi::xml_node path = fileNode.child("path");
		if (path)
		{
			std::string nodePath = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(path.text().get(), system->getStartPath(), true));
			xmlMap[nodePath] = fileNode;
		}
	}

	// iterate through all files, checking if they're already in the XML
	for (auto file : changedFiles)
	{
		bool removed = false;

		// check if the file already exists in the XML
		// if it does, remove it before adding
		auto xmf = xmlMap.find(Utils::FileSystem::getCanonicalPath(file->getPath()));
		if (xmf != xmlMap.cend())
		{
			removed = true;
			root.remove_child(xmf->second);
		}

		const char* tag = (file->getType() == GAME) ? "game" : "folder";

		// it was either removed or never existed to begin with; either way, we can add it now
		if (addFileDataNode(root, file, tag, system))
			++numUpdated;   // Only if really added
		else if (removed)
			++numUpdated;   // Only if really removed
	}

	return numUpdated;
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

	const std::vector<FileData*> dirtyFiles = getChangedFiles(system);

	if (dirtyFiles.size() == 0)
	{
		clearTemporaryGamelistRecovery(system);
		return;
	}

	pugi::xml_document doc;
	pugi::xml_node root;
	std::string xmlReadPath = system->getGamelistPath(false);

	if (Utils::FileSystem::exists(xmlReadPath))
	{
		// parse an existing file first
		pugi::xml_parse_result result = doc.load_file(WINSTRINGW(xmlReadPath).c_str());
		if (!result)
			LOG(LogError) << "Error parsing XML file \"" << xmlReadPath << "\"!\n	" << result.description();

		bool complete = result;
		root = doc.child("gameList");
		if (!root)
		{
			LOG(LogError) << "Could not find <gameList> node in gamelist \"" << xmlReadPath << "\"!";
			root = doc.append_child("gameList");
			complete = false;
		}

		// what could not be read is about to be lost
		if (!complete && !Utils::FileSystem::keepDamagedFile(xmlReadPath))
		{
			LOG(LogError) << "Unable to keep a copy of the damaged gamelist \"" << xmlReadPath << "\": it is left as it is";
			return;
		}
	}
	else   // set up an empty gamelist to append to
		root = doc.append_child("gameList");

	const int numUpdated = updateChangedFiles(root, system, dirtyFiles);

	// Now write the file
	if (numUpdated > 0)
	{
		// make sure the folders leading up to this path exist (or the write will fail)
		std::string xmlWritePath(system->getGamelistPath(true));
		Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(xmlWritePath));

		LOG(LogInfo) << "Added/Updated " << numUpdated << " entities in '" << xmlReadPath << "'";

		if (!Utils::FileSystem::replaceXml(xmlWritePath, doc))
			LOG(LogError) << "Error saving gamelist.xml to \"" << xmlWritePath << "\" (for system " << system->getName() << ")!";
		else
			clearTemporaryGamelistRecovery(system);
	}
	else
		clearTemporaryGamelistRecovery(system);
}
