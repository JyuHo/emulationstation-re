// Maintenance passes of a gamelist: resetGamelistUsageData clears the play counters of a system, and
// packGamelist removes the entries and media paths whose files are gone, keeping a .old copy.
#include "Gamelist.h"
#include "GamelistInternal.h"
#include "GamelistWrite.h"

#include "FileData.h"
#include "FileFilterIndex.h"
#include "Genres.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <map>
#include <set>
#include <stack>
#include <string>
#include <unordered_map>
#include <vector>

void resetGamelistUsageData(SystemData* system)
{
	if (!system->isGameSystem() || system->isCollection() || (!Settings::HiddenSystemsShowGames() && !system->isVisible()))   //  || system->hasPlatformId(PlatformIds::IMAGEVIEWER)
		return;

	FolderData* rootFolder = system->getRootFolder();
	if (rootFolder == nullptr)
	{
		LOG(LogError) << "resetGamelistUsageData : Found no root folder for system \"" << system->getName() << "\"!";
		return;
	}

	std::stack<FolderData*> stack;
	stack.push(rootFolder);

	while (stack.size())
	{
		FolderData* current = stack.top();
		stack.pop();

		for (auto it : current->getChildren())
		{
			if (it->getType() == FOLDER)
			{
				stack.push((FolderData*)it);
				continue;
			}

			it->setMetadata(MetaDataId::GameTime, "");
			it->setMetadata(MetaDataId::PlayCount, "");
			it->setMetadata(MetaDataId::LastPlayed, "");
		}
	}
}

void packGamelist(SystemData* system)
{
	if (!system->isGameSystem() || system->isCollection())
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

	std::set<std::string> files;

	for (const auto& file : Utils::FileSystem::getDirContent(system->getStartPath(), true))
		files.insert(Utils::FileSystem::getCanonicalPath(file));

	std::set<std::string> pathMdds;
	for (const auto& mdd : MetaDataList::getMDD())
		if (mdd.type == MetaDataType::MD_PATH)
			pathMdds.insert(mdd.key);

	bool dirty = false;

	for (Utils::Xml::Node fileNode = root.firstChild(); fileNode;)
	{
		Utils::Xml::Node next = fileNode.next();

		Utils::Xml::Node path = fileNode.child("path");
		if (!path)
		{
			dirty = true;
			fileNode.remove();
			fileNode = next;
			continue;
		}

		std::string gamePath = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(path.text(), system->getStartPath(), true));

		auto file = files.find(gamePath);
		if (file == files.cend())
		{
			dirty = true;
			fileNode.remove();
			fileNode = next;
			continue;
		}

		for (Utils::Xml::Node xelement = fileNode.firstChild(); xelement;)
		{
			Utils::Xml::Node current = xelement;
			xelement = xelement.next();

			std::string tag = current.name();
			if (pathMdds.find(tag) == pathMdds.cend())
				continue;

			std::string path = current.text();
			std::string mddFullPath = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(path, system->getStartPath(), true));

			if (mddFullPath.size() && files.find(mddFullPath) != files.cend())
				continue;

			if (mddFullPath.empty() || !Utils::FileSystem::exists(mddFullPath))
			{
				dirty = true;
				current.remove();
			}
		}

		fileNode = next;
	}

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
