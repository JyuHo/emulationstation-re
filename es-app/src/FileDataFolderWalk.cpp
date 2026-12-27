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

namespace
{
	// What the lists do not show
	struct Filter
	{
		bool showHiddenFiles = false;
		bool filterKidGame = false;
		std::set<std::string> hiddenExtensions;   // only for the games
		FileFilterIndex* index = nullptr;         // of the filters that the user chose

		bool isHidden(FileData* file) const
		{
			if ((!showHiddenFiles && file->getHidden()) || (filterKidGame && !file->getKidGame()))
				return true;

			return !hiddenExtensions.empty() && hiddenExtensions.count(Utils::String::toLower(Utils::FileSystem::getExtension(file->getFileName(), false))) != 0;
		}
	};

	EsTreeAnswer ask(void* context, FileData* file) noexcept
	{
		const Filter& filter = *static_cast<const Filter*>(context);
		if (filter.index != nullptr && filter.index->isFiltered() && !filter.index->showFile(file))
			return ES_TREE_SKIP;

		return filter.isHidden(file) ? ES_TREE_HIDE : ES_TREE_GIVE;
	}
}   // namespace

std::vector<FileData*> FolderData::getFlatGameList(bool displayedOnly, SystemData* system) const
{
	return getFilesRecursive(GAME, displayedOnly, system);
}

std::vector<FileData*> FolderData::getFilesRecursive(unsigned int typeMask, bool displayedOnly, SystemData* system, bool includeVirtualStorage) const
{
	std::vector<FileData*> out;
	if (!displayedOnly)
	{
		es_tree_walk(getNode(), static_cast<uint8_t>(typeMask), includeVirtualStorage, {}, &out, GameTree::setFiles);
		return out;
	}

	SystemData* pSystem = (system != nullptr ? system : mSystem);

	Filter filter;
	filter.showHiddenFiles = Settings::ShowHiddenFiles() && !UIModeController::getInstance()->isUIModeKiosk();

	auto shv = Settings::getInstance()->getString(getSystem()->getName() + ".ShowHiddenFiles");
	if (shv == "1")
		filter.showHiddenFiles = true;
	else if (shv == "0")
		filter.showHiddenFiles = false;

	if (typeMask == GAME && pSystem->isGameSystem() && !pSystem->isCollection())
		for (const auto& ext : Utils::String::split(Utils::String::toLower(Settings::getInstance()->getString(pSystem->getName() + ".HiddenExt")), ';'))
			filter.hiddenExtensions.insert(ext);

	filter.filterKidGame = UIModeController::getInstance()->isUIModeKid();
	filter.index = pSystem->getIndex(false);

	es_tree_walk(getNode(), static_cast<uint8_t>(typeMask), includeVirtualStorage, { &filter, ask }, &out, GameTree::setFiles);
	return out;
}
