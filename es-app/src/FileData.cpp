// File metadata and identity.
//
// FileData is the common base for games, folders and collection proxies. This
// file keeps the constructors and the small identity/path accessors; media
// resolution, launch, flags, hashing and folder traversal are split into the
// companion FileData*.cpp files.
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
#include "views/gamelist/GameNameFormatter.h"
#include "watchers/WatchersManager.h"

using namespace Utils::Platform;

FileData* FileData::mRunningGame = nullptr;

// A save state the control center asked to load once the current game has stopped.
std::mutex sRestartLock;
FileData* sRestartGame = nullptr;
std::string sRestartFile;
time_t sRestartTime = 0;
int sRestartSlot = -99;

void FileData::requestRestartAtState(SaveState* state)
{
	if (state == nullptr)
		return;

	std::lock_guard<std::mutex> lock(sRestartLock);
	sRestartGame = this;
	sRestartFile = state->fileName;
	sRestartTime = static_cast<time_t>(state->creationDate);
	sRestartSlot = state->slot;
}

FileData::FileData(FileType type, const std::string& path, SystemData* system)
    : FileData({ this, Utils::RustText::view(path), nullptr, static_cast<uint8_t>(type), false, false }, system)
{
}

FileData::FileData(const EsTreeEntry& entry, SystemData* system)
    : mMetadata(entry.kind == GAME ? GAME_METADATA : FOLDER_METADATA), mNode(es_tree_add(&entry)), mType(static_cast<FileType>(entry.kind)), mSystem(system), mDisplayName(nullptr)   // metadata is REALLY set in the constructor!
{
	// metadata needs at least a name field (since that's what getName() will return). An entry of a collection has none of its own
	if (entry.source == nullptr && entry.path.length != 0)
		mMetadata.set(MetaDataId::Name, getDisplayName());

	mMetadata.resetChangedFlag();
}

FolderData* FileData::getParent() const
{
	return static_cast<FolderData*>(es_tree_parent(mNode));
}

std::string FileData::getOwnPath() const
{
	std::string path;
	es_tree_path(mNode, &path, Utils::RustText::append);
	return path;
}

// Absolute path of the file on disk (or of the virtual collection entry).
std::string FileData::getPath() const
{
	const std::string path = getOwnPath();
	return path.empty() ? getSystemEnvData()->mStartPath : path;
}

// Path relative to the system root, used by the breadcrumb and search views.
const std::string FileData::getBreadCrumbPath()
{
	std::vector<std::string> paths;

	FileData* root = getSystem()->getParentGroupSystem() != nullptr ? getSystem()->getParentGroupSystem()->getRootFolder() : getSystem()->getRootFolder();

	FileData* parent = (getType() == GAME ? getParent() : this);
	parent = (getType() == GAME ? getParent() : this);
	while (parent != nullptr)
	{
		if (parent == root->getSystem()->getRootFolder() && !parent->getSystem()->isCollection())
			break;

		if (parent->getSystem()->getName() == CollectionSystemManager::get()->getCustomCollectionsBundle()->getName())
			break;

		if (parent->getSystem()->isGroupChildSystem() &&
		    parent->getSystem()->getParentGroupSystem() != nullptr &&
		    parent->getParent() == parent->getSystem()->getParentGroupSystem()->getRootFolder() &&
		    parent->getSystem()->getName() != "windows_installers")
			break;

		paths.push_back(parent->getName());
		parent = parent->getParent();
	}

	std::reverse(paths.begin(), paths.end());
	return Utils::String::join(paths, " > ");
}

const std::string FileData::getConfigurationName()
{
	std::string gameConf = Utils::FileSystem::getFileName(getPath());
	gameConf = Utils::String::replace(gameConf, "=", "");
	gameConf = Utils::String::replace(gameConf, "#", "");
	gameConf = getSourceFileData()->getSystem()->getName() + std::string("[\"") + gameConf + std::string("\"]");
	return gameConf;
}

inline SystemEnvironmentData* FileData::getSystemEnvData() const
{
	return mSystem->getSystemEnvData();
}

std::string FileData::getSystemName() const
{
	return mSystem->getName();
}

FileData::~FileData()
{
	if (mDisplayName)
		delete mDisplayName;

	es_tree_remove(mNode);
	FolderData::invalidateParentChildIndex();

	if (mType == GAME)
		mSystem->removeFromIndex(this);
}

// User-visible name: metadata name, then the file name as a fallback.
std::string& FileData::getDisplayName()
{
	if (mDisplayName == nullptr)
	{
		std::string stem = Utils::FileSystem::getStem(getPath());
		if (mSystem && (mSystem->hasPlatformId(PlatformIds::ARCADE) || mSystem->hasPlatformId(PlatformIds::NEOGEO)))
			stem = MameNames::getInstance()->getRealName(stem);

		mDisplayName = new std::string(stem);
	}

	return *mDisplayName;
}

std::string FileData::getCleanName()
{
	return Utils::String::removeParenthesis(getDisplayName());
}

void FileData::resetSettings()
{
}

std::string FileData::getName()
{
	if (mSystem != nullptr && mSystem->getShowFilenames())
		return getDisplayName();

	return mMetadata.getName();
}

std::string FileData::getKey()
{
	return getFileName();
}

FileData* FileData::getSourceFileData()
{
	return this;
}
