// Folder traversal and child management.
//
// FolderData owns the visible child list, applies the display filters and
// supports recursive listing for collections and virtual folders.
#include "FileData.h"
#include "FileDataFolderRustHost.h"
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
#include "es_rust_folder_display.h"

using namespace Utils::Platform;
using Utils::RustText::view;

namespace
{
	void addDisplayItem(void* out, void* file) noexcept
	{
		static_cast<std::vector<FileData*>*>(out)->push_back(static_cast<FileData*>(file));
	}

	void addDisplayScore(void* out, void* file, int32_t score) noexcept
	{
		(*static_cast<std::map<FileData*, int>*>(out))[static_cast<FileData*>(file)] = score;
	}
}   // namespace

// Filters the children of the folder for the current view mode, keeps the scores of a search and
// gives the rules of the sort. Rust decides what is shown (rust/es-utils/src/folder_display.rs);
// C++ keeps the objects, the filter index and FileSorts.
const std::vector<FileData*> FolderData::getChildrenListToDisplay()
{
	std::vector<FileData*> ret;
	std::map<FileData*, int> scoringBoard;
	EsFolderDisplayRules rules = {};
	es_folder_display_list(&fileDataFolderDisplayHost(), this, &ret, addDisplayItem, &scoringBoard, addDisplayScore, &rules);

	FileSorts::Rules sortRules;
	if (rules.useScores)
		sortRules.scores = &scoringBoard;
	else
	{
		sortRules.foldersFirst = rules.foldersFirst;
		sortRules.favoritesFirst = rules.favoritesFirst;
	}

	SystemData* system = mSystem;
	if (CollectionSystemManager* manager = CollectionSystemManager::get())
		if (mSystem != nullptr)
			system = manager->getSystemToView(mSystem);
	FileSorts::sort(ret, system != nullptr ? system->getSortId() : 0, sortRules);

	return ret;
}

// The walk to the folder of the cursor is in Rust: it asks the displayed children of each folder
// and uses the stack of the caller, which keeps what the old recursion left in it.
std::shared_ptr<std::vector<FileData*>> FolderData::findChildrenListToDisplayAtCursor(FileData* toFind, std::stack<FileData*>& stack)
{
	EsFolderDisplayHost host = fileDataFolderDisplayHost();
	host.context = &stack;
	std::vector<FileData*> items;
	if (!es_folder_find_at_cursor(&host, this, toFind, &items, addDisplayItem))
		return nullptr;

	return std::make_shared<std::vector<FileData*>>(std::move(items));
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
