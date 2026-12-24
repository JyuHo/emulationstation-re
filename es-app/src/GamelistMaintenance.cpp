// Maintenance passes of a gamelist: resetGamelistUsageData clears the play counters of a system, and
// packGamelist removes the entries and media paths whose files are gone, keeping a .old copy.
#include "Gamelist.h"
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

	std::set<std::string> files;

	for (const auto& file : Utils::FileSystem::getDirContent(system->getStartPath(), true))
		files.insert(Utils::FileSystem::getCanonicalPath(file));

	std::set<std::string> pathMdds;
	for (const auto& mdd : MetaDataList::getMDD())
		if (mdd.type == MetaDataType::MD_PATH)
			pathMdds.insert(mdd.key);

	bool dirty = false;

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

		auto file = files.find(gamePath);
		if (file == files.cend())
		{
			dirty = true;
			root.remove_child(fileNode);
			fileNode = next;
			continue;
		}

		auto it = fileNode.children().begin();
		while (it != fileNode.children().end())
		{
			pugi::xml_node xelement = *it;
			++it;

			std::string tag = xelement.name();
			if (pathMdds.find(tag) == pathMdds.cend())
				continue;

			std::string path = xelement.text().get();
			std::string mddFullPath = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(path, system->getStartPath(), true));

			if (mddFullPath.size() && files.find(mddFullPath) != files.cend())
				continue;

			if (mddFullPath.empty() || !Utils::FileSystem::exists(mddFullPath))
			{
				dirty = true;
				fileNode.remove_child(xelement);
			}
		}

		fileNode = next;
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
