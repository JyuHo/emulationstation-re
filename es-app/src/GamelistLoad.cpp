// Loading of a gamelist into the file tree: a game or folder listed in the XML is matched with the
// scanned file, created when the gamelist is trusted or when it sits below the index depth, and its
// metadata is read. Paths outside the system and unknown extensions are ignored.
#include "Gamelist.h"
#include "GamelistInternal.h"
#include "GamelistRemoteMedia.h"

#include "FileData.h"
#include "FileFilterIndex.h"
#include "Genres.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <pugixml/src/pugixml.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <stack>
#include <string>
#include <unordered_map>
#include <vector>

FileData* findOrCreateFile(SystemData* system, const std::string& path, FileType type, std::unordered_map<std::string, FileData*>& fileMap)
{
	auto pGame = fileMap.find(path);
	if (pGame != fileMap.end())
		return pGame->second;

	// first, verify that path is within the system's root folder
	FolderData* root = system->getRootFolder();
	bool contains = false;
	std::string relative = Utils::FileSystem::removeCommonPath(path, root->getPath(), contains);

	if (!contains)
	{
		LOG(LogWarning) << "File path \"" << path << "\" is outside system path \"" << system->getStartPath() << "\"";
		return nullptr;
	}

	auto pathList = Utils::FileSystem::getPathList(relative);
	auto path_it = pathList.begin();
	FolderData* treeNode = root;

	while (path_it != pathList.end())
	{
		std::string key = Utils::FileSystem::combine(treeNode->getPath(), *path_it);
		FileData* item = (fileMap.find(key) != fileMap.end()) ? fileMap[key] : nullptr;
		if (item != nullptr)
		{
			if (item->getType() == FOLDER)
				treeNode = (FolderData*)item;
			else
				return item;
		}

		// this is the end
		if (path_it == --pathList.end())
		{
			if (type == FOLDER)
			{
				LOG(LogWarning) << "gameList: folder doesn't already exist, won't create";
				return nullptr;
			}

			// Skip if the extension in the gamelist is unknown
			if (!system->getSystemEnvData()->isValidExtension(Utils::String::toLower(Utils::FileSystem::getExtension(path))))
			{
				LOG(LogWarning) << "gameList: file extension is not known by systemlist";
				return nullptr;
			}

			// Add final game
			item = new FileData(GAME, path, system);
			if (!item->isArcadeAsset())
			{
				fileMap[key] = item;
				treeNode->addChild(item);
			}

			return item;
		}

		if (item == nullptr)
		{
			// don't create folders unless it's leading up to a game
			// if type is a folder it's gonna be empty, so don't bother
			if (type == FOLDER)
			{
				LOG(LogWarning) << "gameList: folder doesn't already exist, won't create";
				return nullptr;
			}

			// create missing folder
			FolderData* folder = new FolderData(treeNode->getPath() + "/" + *path_it, system);
			fileMap[key] = folder;
			treeNode->addChild(folder);
			treeNode = folder;
		}

		path_it++;
	}

	return nullptr;
}

#include <fstream>

std::vector<FileData*> loadGamelistFile(const std::string xmlpath, SystemData* system, std::unordered_map<std::string, FileData*>& fileMap, size_t checkSize, bool fromFile)   // NOLINT(performance-unnecessary-value-param)
{
	std::vector<FileData*> ret;

	if (fromFile && (Utils::String::toLower(Utils::FileSystem::getExtension(xmlpath)) != ".xml" || !Utils::FileSystem::isRegularFile(xmlpath)))
		return ret;

	LOG(LogInfo) << "Parsing XML file \"" << xmlpath << "\"...";

	pugi::xml_document doc;

	pugi::xml_parse_result result;
	std::vector<char> buffer;

	if (fromFile)
	{
		buffer = Utils::FileSystem::readAllBytes(xmlpath);
		if (!buffer.size())
		{
			LOG(LogError) << "Error parsing XML file \"" << xmlpath << "\"!\n	" << result.description();
			return ret;
		}

		result = doc.load_buffer_inplace(buffer.data(), buffer.size(), pugi::parse_default);
	}
	else
		result = doc.load_string(xmlpath.c_str());

	if (!result)
	{
		LOG(LogError) << "Error parsing XML file \"" << xmlpath << "\"!\n	" << result.description();
		return ret;
	}

	pugi::xml_node root = doc.child("gameList");
	if (!root)
	{
		LOG(LogError) << "Could not find <gameList> node in gamelist \"" << xmlpath << "\"!";
		return ret;
	}

	if (checkSize != SIZE_MAX)
	{
		auto parentSize = root.attribute("parentHash").as_uint();
		if (parentSize != checkSize)
		{
			LOG(LogWarning) << "gamelist size don't match !";
			return ret;
		}
	}

	std::string relativeTo = system->getStartPath();
	bool trustGamelist = Settings::ParseGamelistOnly();
	int maxDepth = trustGamelist ? 0 : system->getIndexDirectoryDepth();

	for (pugi::xml_node fileNode : root.children())
	{
		FileType type = GAME;

		std::string tag = fileNode.name();

		if (tag == "folder")
			type = FOLDER;
		else if (tag != "game")
			continue;

		const std::string path = Utils::FileSystem::resolveRelativePath(fileNode.child("path").text().get(), relativeTo, false);

		FileData* file = nullptr;

		if (trustGamelist)
			file = findOrCreateFile(system, path, type, fileMap);
		else
		{
			auto pGame = fileMap.find(path);
			if (pGame != fileMap.end())
				file = pGame->second;
			else
			{
				bool beyondIndexDepth = false;
				// Games deeper than the index depth were not scanned: trust gamelist.xml for them
				if (fromFile && maxDepth > 0)
				{
					bool contains = false;
					std::string relative = Utils::FileSystem::removeCommonPath(path, relativeTo, contains);
					beyondIndexDepth = contains && (int)Utils::FileSystem::getPathList(relative).size() - 1 > maxDepth;
				}
				if ((!fromFile || beyondIndexDepth) && system->getSystemEnvData()->isValidExtension(Utils::String::toLower(Utils::FileSystem::getExtension(path))) && Utils::FileSystem::exists(path))
					file = findOrCreateFile(system, path, type, fileMap);
				else
				{
					LOG(LogWarning) << "File \"" << path << "\" does not exist or is arcade asset ! Ignoring.";
					continue;
				}
			}
		}

		if (file == nullptr)
		{
			LOG(LogError) << "Error finding/creating FileData for \"" << path << "\", skipping.";
			continue;
		}

		if (!trustGamelist || !file->isArcadeAsset())   // arcade assets already filtered when !trustGamelist
		{
			MetaDataList& mdl = file->getMetadata();
			std::map<MetaDataId, std::string> rommMedia = remoteMedia(file);

			mdl.loadFromXML(type == FOLDER ? FOLDER_METADATA : GAME_METADATA, fileNode, system);
			mdl.migrate(file, fileNode);
			restoreRemoteMedia(mdl, rommMedia);

			// Make sure name gets set if one didn't exist
			if (mdl.getName().empty())
				mdl.set(MetaDataId::Name, file->getDisplayName());

			if (!trustGamelist && !file->getHidden() && Utils::FileSystem::isHidden(path))
				mdl.set(MetaDataId::Hidden, "true");

			Genres::convertGenreToGenreIds(&mdl);

			if (checkSize != SIZE_MAX)
				mdl.setDirty();
			else
				mdl.resetChangedFlag();

			ret.push_back(file);
		}
	}

	return ret;
}
