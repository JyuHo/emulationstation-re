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

bool FileData::hasContentFiles()
{
	if (mPath.empty())
		return false;

	std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(mPath));
	if (ext == ".m3u" || ext == ".cue" || ext == ".ccd" || ext == ".gdi")
		return getSourceFileData()->getSystemEnvData()->isValidExtension(ext) && getSourceFileData()->getSystemEnvData()->mSearchExtensions.size() > 1;

	return false;
}

static std::vector<std::string> getTokens(const std::string& string)
{
	std::vector<std::string> tokens;

	bool inString = false;
	int startPos = 0;
	int i = 0;
	for (;;)
	{
		char c = string[i];

		switch (c)
		{
		case '\"':
			inString = !inString;
			if (inString)
				startPos = i + 1;
			[[fallthrough]];

		case '\0':
		case ' ':
		case '\t':
		case '\r':
		case '\n':
			if (!inString)
			{
				std::string value = string.substr(startPos, i - startPos);
				if (!value.empty())
					tokens.push_back(value);

				startPos = i + 1;
			}
			break;
		default:
			break;
		}

		if (c == '\0')
			break;

		i++;
	}

	return tokens;
}

std::set<std::string> FileData::getContentFiles()
{
	std::set<std::string> files;

	if (mPath.empty())
		return files;

	if (Utils::FileSystem::isDirectory(mPath))
	{
		for (const auto& file : Utils::FileSystem::getDirContent(mPath, true, true))
			files.insert(file);
	}
	else if (hasContentFiles())
	{
		auto path = Utils::FileSystem::getParent(mPath);
		auto ext = Utils::String::toLower(Utils::FileSystem::getExtension(mPath));

		if (ext == ".cue")
		{
			std::string start = "FILE";

			std::ifstream cue(WINSTRINGW(mPath));
			if (cue && cue.is_open())
			{
				std::string line;
				while (std::getline(cue, line))
				{
					if (!Utils::String::startsWith(line, start))
						continue;

					auto tokens = getTokens(line);
					if (tokens.size() > 1)
						files.insert(path + "/" + tokens[1]);
				}

				cue.close();
			}
		}
		else if (ext == ".ccd")
		{
			std::string stem = Utils::FileSystem::getStem(mPath);
			files.insert(path + "/" + stem + ".cue");
			files.insert(path + "/" + stem + ".img");
			files.insert(path + "/" + stem + ".bin");
			files.insert(path + "/" + stem + ".sub");
		}
		else if (ext == ".m3u" || ext == ".xbox360")
		{
			std::ifstream m3u(WINSTRINGW(mPath));
			if (m3u && m3u.is_open())
			{
				std::string line;
				while (std::getline(m3u, line))
				{
					auto trim = Utils::String::trim(line);
					if (trim.empty() || trim[0] == '#')
						continue;

					trim = Utils::String::replace(trim, "\\", "/");

					if (Utils::FileSystem::isAbsolute(trim))
						files.insert(Utils::FileSystem::getGenericPath(trim));
					else if (trim[0] == '/')
						continue;
					else
					{
						std::string candidate = path;
						candidate += '/';
						candidate += trim;
						files.insert(Utils::FileSystem::getCanonicalPath(candidate));
					}
				}

				m3u.close();
			}
		}
		else if (ext == ".gdi")
		{
			std::ifstream gdi(WINSTRINGW(mPath));
			if (gdi && gdi.is_open())
			{
				std::string line;
				while (std::getline(gdi, line))
				{
					auto tokens = getTokens(line);
					if (tokens.size() > 5 && tokens[4].find('.') != std::string::npos)
						files.insert(path + "/" + tokens[4]);
				}

				gdi.close();
			}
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
