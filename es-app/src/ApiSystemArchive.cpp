#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
#include "es_rust_game_hashes.h"
#include "utils/RustText.h"
#include "Settings.h"
#include "Log.h"
#include "HttpReq.h"
#include "AudioManager.h"
#include "VolumeControl.h"
#include "InputManager.h"
#include "EmulationStation.h"
#include "SystemConf.h"
#include "Sound.h"
#include "utils/Platform.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ThreadPool.h"
#include "RetroAchievements.h"
#include "utils/ZipFile.h"
#include "Paths.h"
#include "utils/VectorEx.h"
#include "LocaleES.h"

#include <stdlib.h>
#include <sstream>
#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <fstream>
#include <SDL3/SDL.h>

/*
#include "ApiSystemScripts.h"
*/

// The hash of a game, or of the only file of its archive with `fromZipContents` (rust/es-utils/src/game_hashes.rs)
// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::string ApiSystem::getMD5(const std::string fileName, bool fromZipContents)
{
	LOG(LogDebug) << "getMD5 >> " << fileName;

	std::string md5;
	es_game_md5(Utils::RustText::view(fileName), fromZipContents, &md5, Utils::RustText::append);

	LOG(LogDebug) << "getMD5 << " << md5;
	return md5;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::string ApiSystem::getCRC32(const std::string fileName, bool fromZipContents)
{
	LOG(LogDebug) << "getCRC32 >> " << fileName;

	std::string crc;
	es_game_crc32(Utils::RustText::view(fileName), fromZipContents, &crc, Utils::RustText::append);

	LOG(LogDebug) << "getCRC32 << " << crc;
	return crc;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool ApiSystem::unzipFile(const std::string fileName, const std::string destFolder, const std::function<bool(const std::string)>& shouldExtract)
{
	LOG(LogDebug) << "unzipFile >> " << fileName << " to " << destFolder;

	if (!Utils::FileSystem::exists(destFolder))
		Utils::FileSystem::createDirectory(destFolder);

	if (Utils::String::toLower(Utils::FileSystem::getExtension(fileName)) == ".zip")
	{
		LOG(LogDebug) << "unzipFile is using ZipFile";

		Utils::Zip::ZipFile file;
		if (file.load(fileName))
		{
			std::string lastFolder;
			for (const auto& name : file.namelist())
			{
				if (!Utils::Zip::ZipFile::staysInFolder(name))
				{
					LOG(LogWarning) << "unzipFile: " << name << " leads out of the folder, it is not extracted";
					continue;
				}

				if (Utils::String::endsWith(name, "/"))
				{
					Utils::FileSystem::createDirectory(Utils::FileSystem::combine(destFolder, name.substr(0, name.length() - 1)));
					continue;
				}

				const std::string target = Utils::FileSystem::combine(destFolder, name);
				if (shouldExtract != nullptr && !shouldExtract(target))
					continue;

				// not all the archives have entries for their folders
				const std::string folder = Utils::FileSystem::getParent(target);
				if (folder != lastFolder)
					Utils::FileSystem::createDirectory(folder);
				lastFolder = folder;

				file.extract(name, destFolder);
			}

			LOG(LogDebug) << "unzipFile << OK";
			return true;
		}

		LOG(LogDebug) << "unzipFile << KO Bad format ?" << fileName;
		return false;
	}

	LOG(LogDebug) << "unzipFile is using 7z";

	std::string cmd;
	es_seven_zip(&cmd, Utils::RustText::append);
	cmd += " x " + Utils::String::shellQuote(Utils::FileSystem::getPreferredPath(fileName)) + " -y -o" + Utils::String::shellQuote(Utils::FileSystem::getPreferredPath(destFolder));
	bool ret = executeScript(cmd);
	LOG(LogDebug) << "unzipFile <<";
	return ret;
}
