// Cleanup of a gamelist: entries that no longer exist are dropped, missing media are resolved from
// the conventional image, video and manual folders, new files are added, and the unknown files
// left in those media folders are deleted. The media path resolution lives in GamelistMedia.cpp.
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

// The medias that the games have in memory: they are kept, whatever the file says.
static std::set<std::string> getMediasInUse(const std::map<std::string, FileData*>& files)
{
	std::set<std::string> medias;
	for (const auto& [path, file] : files)
		for (const auto& mdd : MetaDataList::getMDD())
			if (mdd.type == MetaDataType::MD_PATH)
				medias.insert(Utils::FileSystem::getCanonicalPath(file->getMetadata().get(mdd.id)));

	return medias;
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

	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(WINSTRINGW(xmlReadPath).c_str());
	if (!result)
	{
		LOG(LogError) << "CleanupGamelist : Error parsing XML file \"" << xmlReadPath << "\"!\n	" << result.description();
		return;
	}

	pugi::xml_node root = doc.child("gameList");
	if (!root)
	{
		LOG(LogError) << "CleanupGamelist : Could not find <gameList> node in gamelist \"" << xmlReadPath << "\"!";
		return;
	}

	std::map<std::string, FileData*> fileMap;
	for (auto file : rootFolder->getFilesRecursive(GAME | FOLDER, false, nullptr, false))
		fileMap[Utils::FileSystem::getCanonicalPath(file->getPath())] = file;

	// What was scraped since ES started is not in the file yet: without it, the new medias would be seen as unused
	bool dirty = !Settings::IgnoreGamelist() && updateChangedFiles(root, system, getChangedFiles(system)) > 0;

	std::set<std::string> knownXmlPaths;
	std::set<std::string> knownMedias = getMediasInUse(fileMap);

	for (pugi::xml_node fileNode = root.first_child(); fileNode;)
	{
		pugi::xml_node next = fileNode.next_sibling();

		pugi::xml_node path = fileNode.child("path");
		if (!path)
		{
			dirty = true;
			root.remove_child(fileNode);
			fileNode = next;
			continue;
		}

		std::string gamePath = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(path.text().get(), system->getStartPath(), true));

		auto file = fileMap.find(gamePath);
		if (file == fileMap.cend())
		{
			dirty = true;
			root.remove_child(fileNode);
			fileNode = next;
			continue;
		}

		knownXmlPaths.insert(gamePath);

		for (const auto& mdd : MetaDataList::getMDD())
		{
			if (mdd.type != MetaDataType::MD_PATH)
				continue;

			pugi::xml_node mddPath = fileNode.child(mdd.key.c_str());

			std::string mddFullPath = (mddPath ? Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(mddPath.text().get(), system->getStartPath(), true)) : "");
			if (!Utils::FileSystem::exists(mddFullPath))
			{
				dirty |= resolveMissingMedia(fileNode, mddPath, mdd, file->second, system, gamePath, knownMedias);
				continue;
			}

			knownMedias.insert(mddFullPath);
		}

		fileNode = next;
	}

	// iterate through all files, checking if they're already in the XML
	for (const auto& file : fileMap)
	{
		auto fileName = file.first;
		auto fileData = file.second;

		if (knownXmlPaths.find(fileName) != knownXmlPaths.cend())
			continue;

		const char* tag = (fileData->getType() == GAME) ? "game" : "folder";

		if (addFileDataNode(root, fileData, tag, system))
		{
			LOG(LogInfo) << "CleanupGamelist : Add " << fileName << " to system " << system->getName();
			dirty = true;
		}
	}

	// Cleanup unknown files in system rom path
	auto allFiles = Utils::FileSystem::getDirContent(system->getStartPath(), true);
	for (const auto& dirFile : allFiles)
	{
		if (knownXmlPaths.find(dirFile) != knownXmlPaths.cend())
			continue;

		if (knownMedias.find(dirFile) != knownMedias.cend())
			continue;

		if (dirFile.empty())
			continue;

		if (Utils::FileSystem::isDirectory(dirFile))
			continue;

		std::string parent = Utils::String::toLower(Utils::FileSystem::getFileName(Utils::FileSystem::getParent(dirFile)));
		if (parent != "images" && parent != "videos" && parent != "manuals" && parent != "downloaded_images" && parent != "downloaded_videos")
			continue;

		if (Utils::FileSystem::getParent(Utils::FileSystem::getParent(dirFile)) != system->getStartPath())
			if (Utils::FileSystem::getFileName(Utils::FileSystem::getParent(Utils::FileSystem::getParent(dirFile))) != "media")
				continue;

		std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(dirFile));
		if (ext == ".txt" || ext == ".xml" || ext == ".old")
			continue;

		LOG(LogInfo) << "CleanupGamelist : Remove unknown file " << dirFile << " to system " << system->getName();

		Utils::FileSystem::removeFile(dirFile);
	}

	// Now write the file
	if (dirty)
	{
		// Make sure the folders leading up to this path exist (or the write will fail)
		std::string xmlWritePath(system->getGamelistPath(true));
		Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(xmlWritePath));

		std::string oldXml = xmlWritePath + ".old";
		Utils::FileSystem::removeFile(oldXml);
		Utils::FileSystem::copyFile(xmlWritePath, oldXml);

		if (!Utils::FileSystem::replaceXml(xmlWritePath, doc))
			LOG(LogError) << "Error saving gamelist.xml to \"" << xmlWritePath << "\" (for system " << system->getName() << ")!";
		else
			clearTemporaryGamelistRecovery(system);
	}
	else
		clearTemporaryGamelistRecovery(system);
}
