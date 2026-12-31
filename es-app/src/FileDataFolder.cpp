// Folder traversal and child management.
//
// FolderData owns the visible child list, applies the display filters and
// supports recursive listing for collections and virtual folders.
#include "FileData.h"
#include "GameTree.h"
#include "GameVersions.h"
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
#include <memory>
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
#include "views/gamelist/GameNameFormatter.h"
#include "watchers/WatchersManager.h"
#include "es_rust.h"

using namespace Utils::Platform;
using Utils::RustText::view;

// Filters and sorts the folder children for the current view mode. Hidden
// entries are removed unless the current mode explicitly shows them, and the
// result is ordered according to the active sort. The recursion helpers below
// reuse the same filter so collections and virtual storage see identical lists.
const std::vector<FileData*> FolderData::getChildrenListToDisplay()
{
	std::vector<FileData*> ret;

	std::string showFoldersMode = getSystem()->getFolderViewMode();

	const std::string shv = Settings::getInstance()->getString(getSystem()->getName() + ".ShowHiddenFiles");
	const std::string hiddenSetting = (mSystem->isGameSystem() && !mSystem->isCollection())
	    ? Settings::getInstance()->getString(mSystem->getName() + ".HiddenExt")
	    : std::string();
	std::unique_ptr<EsFolderFilter, decltype(&es_folder_filter_close)> filter(
	    es_folder_filter_view(Settings::ShowHiddenFiles(), view(shv), Settings::getInstance()->getBool("ForceDisableFilters"),
	        UIModeController::getInstance()->isUIModeKiosk(), UIModeController::getInstance()->isUIModeKid(), mSystem->isGameSystem(),
	        mSystem->isCollection(), view(hiddenSetting)),
	    es_folder_filter_close);

	auto sys = CollectionSystemManager::get()->getSystemToView(mSystem);

	FileFilterIndex* idx = sys->getIndex(false);
	if (idx != nullptr && !idx->isFiltered())
		idx = nullptr;

	const std::vector<FileData*> items = showFoldersMode == "never" ? getFlatGameList(false, sys) : getChildren();

	std::map<FileData*, int> scoringBoard;
	auto hiddenVersions = GameVersions::hiddenVersions(items, mSystem->isCollection());

	bool refactorUniqueGameFolders = (showFoldersMode == "having multiple games");

	for (auto it = items.cbegin(); it != items.cend(); it++)
	{
		const bool isGame = (*it)->getType() == GAME;
		if (filter && es_folder_filter_hides_view(filter.get(), (*it)->getHidden(), isGame && (*it)->getKidGame(), isGame, view((*it)->getFileName())))
			continue;

		if ((*it)->getType() == GAME && hiddenVersions.count((*it)->getSourceFileData()))
			continue;

		if (idx != nullptr)
		{
			int score = idx->showFile(*it);
			if (score == 0)
				continue;

			scoringBoard[*it] = score;
		}

		if ((*it)->getType() == FOLDER && refactorUniqueGameFolders)
		{
			FolderData* pFolder = (FolderData*)(*it);
			if (pFolder->getChildCount() == 0)
				continue;

			if (pFolder->isVirtualStorage() && pFolder->getSourceFileData()->getSystem()->isGroupChildSystem() && pFolder->getSourceFileData()->getSystem()->getName() == "windows_installers")
			{
				ret.push_back(*it);
				continue;
			}

			auto fd = pFolder->findUniqueGameForFolder();
			if (fd != nullptr)
			{
				if (idx != nullptr && !idx->showFile(fd))
					continue;

				if (filter && es_folder_filter_hides_view(filter.get(), fd->getHidden(), fd->getKidGame(), true, view(fd->getFileName())))
					continue;

				ret.push_back(fd);

				continue;
			}
		}

		ret.push_back(*it);
	}

	FileSorts::Rules rules;
	if (idx != nullptr && idx->hasRelevency())
		rules.scores = &scoringBoard;
	else
	{
		rules.foldersFirst = Settings::ShowFoldersFirst();
		rules.favoritesFirst = getSystem()->getShowFavoritesFirst();
	}
	FileSorts::sort(ret, sys->getSortId(), rules);

	return ret;
}

std::shared_ptr<std::vector<FileData*>> FolderData::findChildrenListToDisplayAtCursor(FileData* toFind, std::stack<FileData*>& stack)
{
	auto items = getChildrenListToDisplay();

	for (const auto& item : items)
		if (toFind == item)
			return std::make_shared<std::vector<FileData*>>(items);

	for (const auto& item : items)
	{
		if (item->getType() != FOLDER)
			continue;

		stack.push(item);

		auto ret = ((FolderData*)item)->findChildrenListToDisplayAtCursor(toFind, stack);
		if (ret != nullptr)
			return ret;

		stack.pop();
	}

	if (stack.empty())
		return std::make_shared<std::vector<FileData*>>(items);

	return nullptr;
}

FileData* FolderData::findUniqueGameForFolder()
{
	auto games = this->getFilesRecursive(GAME);
	if (games.empty())
		return nullptr;

	const std::string shv = Settings::getInstance()->getString(getSystem()->getName() + ".ShowHiddenFiles");
	const bool showHidden = es_folder_show_hidden(Settings::ShowHiddenFiles(), view(shv), UIModeController::getInstance()->isUIModeKiosk());
	std::unique_ptr<bool[]> hidden(new bool[games.size()]);
	for (size_t i = 0; i < games.size(); ++i)
		hidden[i] = games[i]->getHidden();

	const int place = es_folder_unique_game(hidden.get(), games.size(), showHidden);
	return place >= 0 && static_cast<size_t>(place) < games.size() ? games[place] : nullptr;
}

// A virtual folder shows the games of a child system. The installers of Windows are given as a folder, not one by one.
FolderData::FolderData(const std::string& startpath, SystemData* system, bool ownsChildrens)
    : FileData({ this, Utils::RustText::view(startpath), nullptr, FOLDER, !ownsChildrens, !ownsChildrens && system->getName() == "windows_installers" }, system), mOwnsChildrens(ownsChildrens)
{
}

FolderData::~FolderData()
{
	clear();
}

void FolderData::clear()
{
	std::vector<FileData*> children;
	es_tree_take(getNode(), false, &children, GameTree::setFiles);
	if (!children.empty())
		invalidateParentChildIndex();

	if (mOwnsChildrens)
		for (auto* child : children)
			delete child;
}

void FolderData::removeFromVirtualFolders(FileData* game)
{
	es_tree_remove_shown(getNode(), game->getNode());
	invalidateParentChildIndex();
}
