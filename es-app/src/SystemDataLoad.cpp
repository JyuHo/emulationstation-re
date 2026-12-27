#include "SystemData.h"

#include "SystemConf.h"
#include "romm/RommCatalog.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
#include "utils/RustText.h"
#include "utils/ThreadPool.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Gamelist.h"
#include "Log.h"
#include "MameNames.h"
#include "es_rust_game_scan.h"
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
					Utils::Json::Document doc;
					doc.parse(json);

					const std::vector<Utils::Json::Value> values = doc.root().children();
					if (doc.root().isArray() && !values.empty() && values.front().isText() && stamp == values.front().text())
					{
						fromCache = true;

						for (const Utils::Json::Value& v : values)
						{
							if (v.isText())
							{
								std::string file = v.text();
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
					Utils::Json::Document doc;
					doc.root().setArray();
					doc.root().append().setText(stamp);

					for (const auto& ct : it->getContentFiles())
					{
						auto relativePath = Utils::FileSystem::createRelativePath(ct, relativeTo, true);
						doc.root().append().setText(relativePath);

						files.push_back(ct);
					}

					std::string multidisk = doc.toString();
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
		if ((*folder)->getChildCount())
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

namespace
{
	// What a scan gives to the tree of the games
	struct Scan
	{
		SystemData* system;
		std::unordered_map<std::string, FileData*>& fileMap;
		std::vector<FileData*> found;   // the first one is the folder of the system
	};

	bool isGame(void* context, EsText path, EsText extension) noexcept
	{
		SystemData* system = static_cast<Scan*>(context)->system;
		return system->getSystemEnvData()->isValidExtension(RustText::text(extension)) && !system->isArcadeAsset(RustText::text(path));
	}

	void addFound(void* context, EsText path, size_t parent, bool isFolder) noexcept
	{
		Scan& scan = *static_cast<Scan*>(context);
		const std::string file = RustText::text(path);
		FileData* item = isFolder ? new FolderData(file, scan.system) : new FileData(GAME, file, scan.system);
		static_cast<FolderData*>(scan.found[parent])->addChild(item);
		scan.fileMap[file] = item;
		scan.found.push_back(item);
	}
}   // namespace

bool SystemData::isArcadeAsset(const std::string& path)
{
	return (hasPlatformId(PlatformIds::ARCADE) || hasPlatformId(PlatformIds::NEOGEO)) && MameNames::getInstance()->isBiosOrDevice(Utils::FileSystem::getStem(path));
}

void SystemData::scanGames(std::unordered_map<std::string, FileData*>& fileMap, int maxDepth)
{
	EsScanRules rules{};
	rules.system = RustText::view(mMetadata.name);
	rules.maxDepth = static_cast<size_t>(maxDepth);
	rules.showsHidden = Settings::ShowHiddenFiles();
	rules.readsMedias = Settings::PreloadMedias() && (!mHidden || Settings::HiddenSystemsShowGames());
	rules.useCache = Settings::UseFileCache();

	const auto showHidden = Settings::getInstance()->getString(getName() + ".ShowHiddenFiles");
	if (showHidden == "1" || showHidden == "0")
		rules.showsHidden = showHidden == "1";

	Scan scan{ this, fileMap, { mRootFolder } };
	const EsScanHost host{ &scan, isGame, addFound };
	const std::string folder = mRootFolder->getPath();
	es_game_scan(RustText::view(folder), &rules, &host);
}
