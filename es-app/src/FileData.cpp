// File metadata and identity.
//
// FileData is the common base for games, folders and collection proxies. This
// file keeps the constructors and the small identity/path accessors; media
// resolution, launch, flags, hashing and folder traversal are split into the
// companion FileData*.cpp files.
#include "FileData.h"
#include "LibraryHost.h"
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

namespace
{
	std::string textOf(const FileData* file, EsGameText what)
	{
		std::string text;
		const EsLibraryHost host = libraryHost();
		es_game_text(&host, file->getNode(), what, &text, Utils::RustText::append);
		return text;
	}

	// The entry of a collection has no fields of its own
	EsTreeId addToTree(EsTreeEntry entry, const MetaDataList& metadata, const SystemData* system)
	{
		entry.fields = entry.source == nullptr ? metadata.fields() : nullptr;
		entry.system = system != nullptr ? system->getLibraryId() : 0;
		return es_tree_add(&entry);
	}
}   // namespace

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
    : FileData({ this, Utils::RustText::view(path), nullptr, nullptr, 0, static_cast<uint8_t>(type), false, false }, system)
{
}

FileData::FileData(const EsTreeEntry& entry, SystemData* system)
    : mMetadata(entry.kind == GAME ? GAME_METADATA : FOLDER_METADATA), mNode(addToTree(entry, mMetadata, system)), mType(static_cast<FileType>(entry.kind)), mSystem(system)   // metadata is REALLY set in the constructor!
{
	// metadata needs at least a name field (since that's what getName() will return). An entry of a collection has none of its own
	if (entry.source == nullptr && entry.path.length != 0)
		mMetadata.set(MetaDataId::Name, getDisplayName());

	mMetadata.resetChangedFlag();
}

// Parent folder in the tree, or null for the root folder of a system.
FolderData* FileData::getParent() const
{
	return static_cast<FolderData*>(es_tree_parent(mNode));
}

// Path of the file in the tree, or nothing
std::string FileData::getOwnPath() const
{
	std::string path;
	es_tree_path(mNode, &path, Utils::RustText::append);
	return path;
}

// The paths and the names are made in Rust (rust/es-utils/src/file_paths.rs).

// Absolute path of the file on disk, or the folder of its system if it has none
std::string FileData::getPath() const
{
	return textOf(this, ES_GAME_PATH);
}

// The names of the folders that lead to the file, joined with " > "
const std::string FileData::getBreadCrumbPath()
{
	return textOf(this, ES_GAME_BREADCRUMB);
}

// Name of the file in the configuration files, as <system>["<file name>"], without '=' nor '#'.
const std::string FileData::getConfigurationName()
{
	return textOf(this, ES_GAME_CONFIGURATION);
}

inline SystemEnvironmentData* FileData::getSystemEnvData() const
{
	return mSystem->getSystemEnvData();
}

// Name of the system that the file belongs to.
std::string FileData::getSystemName() const
{
	return mSystem->getName();
}

FileData::~FileData()
{
	es_tree_remove(mNode);

	if (mType == GAME)
		mSystem->removeFromIndex(this);
}

// The stem of the file, translated for arcade and Neo Geo games
std::string FileData::getDisplayName() const
{
	return textOf(this, ES_GAME_DISPLAY_NAME);
}

std::string FileData::getCleanName()
{
	return Utils::String::removeParenthesis(getDisplayName());
}

void FileData::resetSettings()
{
}

// User-visible name: the one of the metadata, or the display name when the system shows file names
std::string FileData::getName() const
{
	return textOf(this, ES_GAME_NAME);
}

std::string FileData::getKey()
{
	return getFileName();
}

// The file that a collection entry takes its metadata and system from (itself otherwise).
FileData* FileData::getSourceFileData()
{
	return this;
}
