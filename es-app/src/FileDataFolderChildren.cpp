// Folder traversal and child management.
//
// FolderData owns the visible child list, applies the display filters and
// supports recursive listing for collections and virtual folders.
#include "FileData.h"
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

void FolderData::addChild(FileData* file, bool assignParent)
{
#if DEBUG
	assert(file->getParent() == nullptr || !assignParent);
#endif

	mChildren.push_back(file);
	invalidateParentChildIndex();

	if (assignParent)
		file->setParent(this);
}

void FolderData::removeChild(FileData* file)
{
#if DEBUG
	assert(mType == FOLDER);
	assert(file->getParent() == this);
#endif

	auto it = std::find(mChildren.begin(), mChildren.end(), file);
	if (it != mChildren.end())
	{
		file->setParent(nullptr);
		std::iter_swap(it, mChildren.end() - 1);
		mChildren.pop_back();
		invalidateParentChildIndex();
	}

	// File somehow wasn't in our children.
#if DEBUG
	assert(false);
#endif
}

void FolderData::bulkRemoveChildren(std::vector<FileData*>& mChildren, const std::unordered_set<FileData*>& filesToRemove)
{
	mChildren.erase(
	    std::remove_if(
	        mChildren.begin(),
	        mChildren.end(),
	        [&filesToRemove](FileData* file)
	        {
		        if (filesToRemove.count(file))
		        {
			        file->setParent(nullptr);
			        return true;
		        }
		        return false;
	        }),
	    mChildren.end());

	invalidateParentChildIndex();
}

FileData* FolderData::FindByPath(const std::string& path)
{
	std::stack<FileData*> stack;
	for (FileData* c : mChildren)
		if (c != nullptr)
			stack.push(c);

	while (!stack.empty())
	{
		FileData* item = stack.top();
		stack.pop();

		if (item->getPath() == path)
			return item;

		if (item->getType() != FOLDER)
			continue;

		const auto& sub = static_cast<FolderData*>(item)->mChildren;
		for (FileData* s : sub)
			if (s != nullptr)
				stack.push(s);
	}

	return nullptr;
}

void FolderData::createChildrenByFilenameMap(std::unordered_map<std::string, FileData*>& map)
{
	const std::vector<FileData*>& children = getChildren();

	for (std::vector<FileData*>::const_iterator it = children.cbegin(); it != children.cend(); ++it)
	{
		if ((*it)->getType() == FOLDER)
			((FolderData*)(*it))->createChildrenByFilenameMap(map);
		else
			map[(*it)->getKey()] = (*it);
	}
}

void FolderData::removeVirtualFolders()
{
	if (!mOwnsChildrens)
		return;

	std::unordered_set<FileData*> filesToRemove;

	for (const auto& file : mChildren)
	{
		if (file->getType() != FOLDER)
			continue;

		auto folder = static_cast<FolderData*>(file);
		if (!folder->mOwnsChildrens)
			filesToRemove.insert(file);
	}

	bulkRemoveChildren(mChildren, filesToRemove);

	// NOLINTNEXTLINE(bugprone-nondeterministic-pointer-iteration-order): deletion order does not matter
	for (const auto& file : filesToRemove)
		delete file;
}
