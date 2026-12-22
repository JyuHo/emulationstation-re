#include "SystemData.h"

#include "SystemConf.h"
#include "romm/RommCatalog.h"
#include "utils/FileSystemUtil.h"
#include "utils/ThreadPool.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Gamelist.h"
#include "Log.h"
#include "utils/Platform.h"
#include "Settings.h"
#include "ThemeData.h"
#include "views/UIModeController.h"
#include <fstream>
#include "Window.h"
#include "LocaleES.h"
#include "utils/StringUtil.h"
#include "utils/Randomizer.h"
#include "views/ViewController.h"
#include "ThreadedHasher.h"
#include <unordered_set>
#include <algorithm>
#include <functional>
#include "SaveStateRepository.h"
#include "Paths.h"
#include "SystemRandomPlaylist.h"
#include "ThemeData.h"

#include <rapidjson/rapidjson.h>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

using namespace Utils;

// Multi-disk helpers and folder population.
//
// The loader merges the parts of a multi-disk game into a single logical
// entry and then walks the folder tree, creating the FileData objects and
// applying the gamelist metadata. Keeping these helpers together makes the
// recursive walk easier to follow.
void SystemData::removeMultiDiskContent(std::unordered_map<std::string, FileData*>& fileMap)
{
	if (mEnvData == nullptr || !(mEnvData->isValidExtension(".cue") || mEnvData->isValidExtension(".ccd") || mEnvData->isValidExtension(".gdi") || mEnvData->isValidExtension(".m3u")))
		return;

	StopWatch stopWatch("RemoveMultiDiskContent - " + getName() + " :", LogDebug);

	std::vector<std::string> files;

	std::vector<FolderData*> folders;

	std::stack<FolderData*> stack;
	stack.push(mRootFolder);

	while (stack.size())
	{
		FolderData* current = stack.top();
		stack.pop();

		bool loadFromJson = !Settings::BuildMultiDiskContentCache();

		auto relativeTo = mRootFolder->getPath();

		for (const auto& it : current->getChildren())
		{
			// RomM games not on the device: no file to read, their discs already hidden by the catalog
			if (it->getType() == GAME && !it->isRemote() && it->hasContentFiles())
			{
				std::string stamp = "mtime:" + std::to_string((long long)Utils::FileSystem::getFileModificationDate(it->getPath()).getTime());

				bool fromCache = false;

				std::string json = loadFromJson ? it->getMetadata().get("multidisk") : "";
				if (!json.empty())
				{
					rapidjson::Document doc;
					doc.Parse(json.c_str());

					if (doc.IsArray() && doc.Size() > 0 && doc[0].IsString() && stamp == doc[0].GetString())
					{
						fromCache = true;

						for (auto& v : doc.GetArray())
						{
							if (v.IsString())
							{
								std::string file = v.GetString();
								if (Utils::String::startsWith(file, "mtime:") || Utils::String::endsWith(file, "/"))
									continue;

								file = Utils::FileSystem::getAbsolutePath(file, relativeTo);
								files.push_back(file);
							}
						}
					}
				}
				if (!fromCache)
				{
					rapidjson::Document doc;
					doc.SetArray();

					auto& allocator = doc.GetAllocator();
					doc.PushBack(rapidjson::Value(stamp.c_str(), allocator), allocator);

					for (const auto& ct : it->getContentFiles())
					{
						auto relativePath = Utils::FileSystem::createRelativePath(ct, relativeTo, true);
						doc.PushBack(rapidjson::Value(relativePath.c_str(), allocator), allocator);

						files.push_back(ct);
					}

					rapidjson::StringBuffer buffer;
					rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
					doc.Accept(writer);

					std::string multidisk = buffer.GetString();
					if (it->getMetadata().get("multidisk") != multidisk)
					{
						it->getMetadata().set("multidisk", multidisk);
						it->getMetadata().setDirty();
					}
				}
			}
			else if (it->getType() == FOLDER)
			{
				folders.push_back((FolderData*)it);
				stack.push((FolderData*)it);
			}
		}
	}

	for (const auto& file : files)
	{
		auto it = fileMap.find(file);
		if (it != fileMap.cend() && it->second->getType() == GAME)
		{
			delete it->second;
			fileMap.erase(it);
		}
	}

	// Remove empty folders
	for (auto folder = folders.crbegin(); folder != folders.crend(); ++folder)
	{
		if ((*folder)->getChildren().size())
			continue;

		auto it = fileMap.find((*folder)->getPath());
		if (it != fileMap.cend())
		{
			fileMap.erase(it);
			delete (*folder);
		}
	}
}

void SystemData::setIsGameSystemStatus()
{
	// we exclude non-game systems from specific operations
	// if/when there are more in the future, maybe this can be a more complex method, with a proper list
	// but for now a simple string comparison is more performant
	mIsGameSystem = (mMetadata.name != "retropie" && mMetadata.name != "retrobat");
}

int SystemData::getIndexDirectoryDepth()
{
	// Global value depth of subfolders to index under roms/<system> (0 = unlimited by default)
	int maxDepth = Settings::IndexDirectoryDepth();
	// Per-system override
	auto sysDepth = Settings::getInstance()->getString(getName() + ".IndexDirectoryDepth");
	if (!sysDepth.empty() && sysDepth != "auto")
		maxDepth = Utils::String::toInteger(sysDepth);

	return maxDepth > 0 ? maxDepth : 0;
}

void SystemData::populateFolder(FolderData* folder, std::unordered_map<std::string, FileData*>& fileMap, int depth, int maxDepth)
{
	const std::string& folderPath = folder->getPath();

	if (!Utils::FileSystem::isDirectory(folderPath))
		return;
	/*
	// [Obsolete] make sure that this isn't a symlink to a thing we already have
	// Deactivated because it's slow & useless : users should to be carefull not to make recursive simlinks
	if (Utils::FileSystem::isSymlink(folderPath))
	{
	    //if this symlink resolves to somewhere that's at the beginning of our path, it's gonna recurse
	    if(folderPath.find(Utils::FileSystem::getCanonicalPath(folderPath)) == 0)
	    {
	        LOG(LogWarning) << "Skipping infinitely recursive symlink \"" << folderPath << "\"";
	        return;
	    }
	}
	*/
	std::string filePath;
	std::string extension;
	bool isGame;
	bool showHidden = Settings::ShowHiddenFiles();
	bool preloadMedias = Settings::PreloadMedias();

	auto shv = Settings::getInstance()->getString(getName() + ".ShowHiddenFiles");
	if (shv == "1")
		showHidden = true;
	else if (shv == "0")
		showHidden = false;

	Utils::FileSystem::fileList dirContent = Utils::FileSystem::getDirectoryFiles(folderPath);
	for (const auto& fileInfo : dirContent)
	{
		filePath = fileInfo.path;

		// skip hidden files and folders
		if (!showHidden && fileInfo.hidden)
			continue;

		// this is a little complicated because we allow a list of extensions to be defined (delimited with a space)
		// we first get the extension of the file itself:
		extension = Utils::String::toLower(Utils::FileSystem::getExtension(filePath));

		// fyi, folders *can* also match the extension and be added as games - this is mostly just to support higan
		// see issue #75: https://github.com/Aloshi/EmulationStation/issues/75

		isGame = false;
		if (mEnvData->isValidExtension(extension))
		{
			FileData* newGame = new FileData(GAME, filePath, this);

			// preventing new arcade assets to be added
			if (!newGame->isArcadeAsset())
			{
				folder->addChild(newGame);
				fileMap[filePath] = newGame;
				isGame = true;
			}
		}

		// add directories that also do not match an extension as folders
		if (!isGame && fileInfo.directory)
		{
			std::string fn = Utils::String::toLower(Utils::FileSystem::getFileName(filePath));

			// Never look in "artwork", reserved for mame roms artwork
			if (fn == "artwork")
				continue;

			if (preloadMedias && (!mHidden || Settings::HiddenSystemsShowGames()))
			{
				// Recurse list files in medias folder, just to let OS build filesystem cache
				if (fn == "media" || fn == "medias")
				{
					Utils::FileSystem::getDirContent(filePath, true);
					continue;
				}

				// List files in folder, just to get OS build filesystem cache
				if (fn == "manuals" || fn == "images" || fn == "videos" || Utils::String::startsWith(fn, "downloaded_"))
				{
					Utils::FileSystem::getDirectoryFiles(filePath);
					continue;
				}
			}

			static std::set<std::string> excludedFolders = { "media", "medias", "images", "manuals", "videos", "assets", "html_arrm", "bezels", "fonts", "logs", "screenshots" };

			// Don't loose time looking in downloaded_images, downloaded_videos & media folders
			if (fn[0] == '.' || excludedFolders.find(fn) != excludedFolders.cend() || Utils::String::startsWith(fn, "downloaded_"))
				continue;

			// Hardcoded optimisation : WiiU has so many files in content & meta directories
			if (mMetadata.name == "wiiu" && (fn == "content" || fn == "meta"))
				continue;

			// Hardcoded optimisation : vpinball 'roms' subfolder must be excluded
			if (mMetadata.name == "vpinball" && fn == "roms")
				continue;

			// Index subfolder depth limit (maxDepth = 2 -> roms/<system>/<game>/<subfolder>/ is scanned, nothing deeper)
			if (maxDepth > 0 && depth >= maxDepth)
				continue;

			FolderData* newFolder = new FolderData(filePath, this);
			populateFolder(newFolder, fileMap, depth + 1, maxDepth);

			// ignore folders that do not contain games
			if (newFolder->getChildren().size() == 0)
				delete newFolder;
			else
			{
				const std::string& key = newFolder->getPath();
				if (fileMap.find(key) == fileMap.end())
				{
					folder->addChild(newFolder);
					fileMap[key] = newFolder;
				}
			}
		}
	}
}
