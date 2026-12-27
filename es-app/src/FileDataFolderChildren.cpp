// Folder traversal and child management.
//
// FolderData owns the visible child list, applies the display filters and
// supports recursive listing for collections and virtual folders.
#include "FileData.h"
#include "GameTree.h"
#include "ControlCenter.h"
#include "GameLauncher.h"
#include "HotkeyExitWatcher.h"
#include "romm/RommMediaCache.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommWork.h"
#include "PadToKey.h"
#include "StateHotkey.h"
#include "bezel/GameBezel.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"
#include "AudioManager.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Log.h"
#include "MameNames.h"
#include "utils/Platform.h"
#include "Scripting.h"
#include "SystemData.h"
#include "VolumeControl.h"
#include "Window.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include <assert.h>
#include "SystemConf.h"
#include "InputManager.h"
#include "scrapers/ThreadedScraper.h"
#include "Gamelist.h"
#include "ApiSystem.h"
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <mutex>
#include "LangParser.h"
#include "resources/ResourceManager.h"
#include "RetroAchievements.h"
#include "SaveStateRepository.h"
#include "Genres.h"
#include "TextToSpeech.h"
#include "LocaleES.h"
#include "guis/GuiMsgBox.h"
#include "Paths.h"
#include "resources/TextureData.h"
#include "views/gamelist/GameNameFormatter.h"
#include "watchers/WatchersManager.h"

using namespace Utils::Platform;

std::vector<FileData*> FolderData::getChildren() const
{
	std::vector<FileData*> children;
	es_tree_children(getNode(), &children, GameTree::setFiles);
	return children;
}

void FolderData::setChildrenOrder(const std::vector<FileData*>& order)
{
	std::vector<EsTreeId> nodes;
	nodes.reserve(order.size());
	for (const FileData* file : order)
		nodes.push_back(file->getNode());
	es_tree_set_order(getNode(), nodes.data(), nodes.size());
}

void FolderData::addChild(FileData* file, bool assignParent)
{
	es_tree_add_child(getNode(), file->getNode(), assignParent);
	invalidateParentChildIndex();
}

void FolderData::removeChild(FileData* file)
{
	es_tree_remove_child(getNode(), file->getNode());
	invalidateParentChildIndex();
}

FileData* FolderData::FindByPath(const std::string& path) const
{
	return es_tree_find(getNode(), Utils::RustText::view(path));
}

void FolderData::createChildrenByFilenameMap(std::unordered_map<std::string, FileData*>& map)
{
	for (FileData* child : getChildren())
	{
		if (child->getType() == FOLDER)
			static_cast<FolderData*>(child)->createChildrenByFilenameMap(map);
		else
			map[child->getKey()] = child;
	}
}

void FolderData::removeVirtualFolders()
{
	if (!mOwnsChildrens)
		return;

	std::vector<FileData*> folders;
	es_tree_take(getNode(), true, &folders, GameTree::setFiles);
	invalidateParentChildIndex();
	for (FileData* folder : folders)
		delete folder;
}
