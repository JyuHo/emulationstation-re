#include "FileData.h"
#include "GameVersions.h"
#include "FileDataInternal.h"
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

#include "es_rust_discs.h"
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

bool FileData::hasContentFiles()
{
	// The entries of the collections have none of their own
	const std::string path = getOwnPath();
	if (path.empty() || getSourceFileData() != this)
		return false;

	std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(path));
	if (es_disc_names_files(Utils::RustText::view(ext)))
		return getSourceFileData()->getSystemEnvData()->isValidExtension(ext) && getSourceFileData()->getSystemEnvData()->mSearchExtensions.size() > 1;

	return false;
}

std::set<std::string> FileData::getContentFiles()
{
	std::set<std::string> files;

	const std::string path = getOwnPath();
	if (path.empty() || getSourceFileData() != this)
		return files;

	if (Utils::FileSystem::isDirectory(path))
	{
		for (const auto& file : Utils::FileSystem::getDirContent(path, true, true))
			files.insert(file);
	}
	else if (hasContentFiles())
	{
		const std::string folder = Utils::FileSystem::getParent(path) + "/";
		const bool isPlaylist = Utils::String::toLower(Utils::FileSystem::getExtension(path)) == ".m3u";

		std::vector<std::string> names;
		es_disc_files(Utils::RustText::view(path), Utils::RustText::view(Utils::FileSystem::readAllText(path)), &names, Utils::RustText::addItem);
		for (const auto& name : names)
		{
			if (!isPlaylist)
				files.insert(folder + name);
			else if (Utils::FileSystem::isAbsolute(name))
				files.insert(Utils::FileSystem::getGenericPath(name));
			else if (name[0] != '/')
				files.insert(Utils::FileSystem::getCanonicalPath(folder + name));
		}
	}

	return files;
}

void FileData::deleteGameFiles()
{
	if (mType != FileType::GAME)
		return;

	if (isRemote())   // nothing on disk yet
		return;

	std::string path = getPath();
	if (path.empty() || getSystemEnvData()->mStartPath == path)
		return;

	for (const auto& mdd : mMetadata.getMDD())
	{
		// <parent> and <defaultversion> are other games of the group, not files of this one
		if (mMetadata.getType(mdd.id) != MetaDataType::MD_PATH || GameVersions::isGameLink(mdd.id))
			continue;

		std::string path = mMetadata.get(mdd.id);
		if (Utils::FileSystem::exists(path) && !Utils::FileSystem::isDirectory(path))
			Utils::FileSystem::removeFile(mMetadata.get(mdd.id));
	}

	if (Utils::FileSystem::isDirectory(path))
	{
		Utils::FileSystem::deleteDirectoryFiles(path, true);
		return;
	}

	Utils::FileSystem::removeFile(path);

	for (const auto& contentFile : getContentFiles())
		Utils::FileSystem::removeFile(contentFile);
}
