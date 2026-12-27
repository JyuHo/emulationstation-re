// Maintenance passes of a gamelist: resetGamelistUsageData clears the play counters of a system, and
// packGamelist removes the entries and media paths whose files are gone, keeping a .old copy.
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

	auto files = Utils::FileSystem::getDirContent(system->getStartPath(), true);
	std::vector<EsText> paths;
	paths.reserve(files.size());
	for (std::string& file : files)
	{
		file = Utils::FileSystem::getCanonicalPath(file);
		paths.push_back(Utils::RustText::view(file));
	}

	const EsGamelistHost host = gamelistHost();
	const bool dirty = es_gamelist_pack(root.document(), root.index(), { paths.data(), paths.size() }, Utils::RustText::view(system->getStartPath()), &host);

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
