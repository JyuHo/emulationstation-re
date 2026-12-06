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

FileFilterIndex* SystemData::getIndex(bool createIndex)
{
	if (mFilterIndex == nullptr && createIndex)
	{
		mFilterIndex = new FileFilterIndex();
		indexAllGameFilters(mRootFolder);
		mFilterIndex->setUIModeFilters();
	}

	return mFilterIndex;
}

void SystemData::deleteIndex()
{
	if (mFilterIndex != nullptr)
	{
		delete mFilterIndex;
		mFilterIndex = nullptr;
	}
}

void SystemData::indexAllGameFilters(const FolderData* folder)
{
	const std::vector<FileData*>& children = folder->getChildren();

	for (auto it = children.cbegin(); it != children.cend(); ++it)
	{
		switch ((*it)->getType())
		{
		case GAME:
		{
			mFilterIndex->addToIndex(*it);
		}
		break;
		case FOLDER:
		{
			indexAllGameFilters((FolderData*)*it);
		}
		break;
		default:
			break;
		}
	}
}

void SystemData::createGroupedSystems()
{
	auto hiddenSystems = Settings::getInstance()->getHiddenSystems();

	std::map<std::string, std::vector<SystemData*>> map;

	for (const auto& sys : sSystemVector)
	{
		if (sys->isCollection() || sys->getSystemEnvData()->mGroup.empty())
			continue;

		if (Settings::getInstance()->getBool(sys->getSystemEnvData()->mGroup + ".ungroup") || Settings::getInstance()->getBool(sys->getName() + ".ungroup"))
			continue;

		if (sys->getName() == sys->getSystemEnvData()->mGroup)
		{
			sys->getSystemEnvData()->mGroup = "";
			continue;
		}
		else if (hiddenSystems.find(sys->getName()) != hiddenSystems.cend())
			continue;

		map[sys->getSystemEnvData()->mGroup].push_back(sys);
	}

	for (const auto& item : map)
	{
		// Don't group if system count is only 1
		if (item.second.size() == 1 && Settings::getInstance()->HideUniqueGroups())
		{
			auto groupSys = SystemData::getSystem(item.first);
			if (groupSys == nullptr)
			{
				item.second[0]->getSystemEnvData()->mAutoUngroup = true;
				continue;
			}
		}

		SystemData* system = nullptr;
		bool existingSystem = false;

		for (const auto& sys : sSystemVector)
		{
			if (sys->getName() == item.first)
			{
				existingSystem = true;
				system = sys;
				system->mIsGroupSystem = true;
				break;
			}
		}

		if (system == nullptr)
		{
			SystemEnvironmentData* envData = new SystemEnvironmentData;
			envData->mStartPath = "";
			envData->mLaunchCommand = "";

			SystemMetadata md;
			md.name = item.first;
			md.fullName = item.first;
			md.themeFolder = item.first;

			// Check if the system is described in es_systems but empty, to import metadata )
			auto sourceSystem = SystemData::loadSystem(item.first, false);
			if (sourceSystem != nullptr)
			{
				md.fullName = sourceSystem->getSystemMetadata().fullName;
				md.themeFolder = sourceSystem->getSystemMetadata().themeFolder;
				md.manufacturer = sourceSystem->getSystemMetadata().manufacturer;
				md.releaseYear = sourceSystem->getSystemMetadata().releaseYear;
				md.hardwareType = sourceSystem->getSystemMetadata().hardwareType;

				delete sourceSystem;
			}
			else if (item.second.size() > 0)
			{
				SystemData* syss = *item.second.cbegin();
				md.manufacturer = syss->getSystemMetadata().manufacturer;
				md.releaseYear = syss->getSystemMetadata().releaseYear;
				md.hardwareType = syss->getSystemMetadata().hardwareType;
			}

			system = new SystemData(md, envData, nullptr, false, true);
			system->mIsGroupSystem = true;
			system->mIsGameSystem = false;
		}

		if (hiddenSystems.find(system->getName()) != hiddenSystems.cend())
		{
			system->mHidden = true;

			if (!existingSystem)
				sSystemVector.push_back(system);

			for (const auto& childSystem : item.second)
				childSystem->getSystemEnvData()->mGroup = "";

			continue;
		}

		FolderData* root = system->getRootFolder();

		for (const auto& childSystem : item.second)
		{
			auto children = childSystem->getRootFolder()->getChildren();
			if (children.size() > 0)
			{
				auto folder = new FolderData(childSystem->getRootFolder()->getPath(), childSystem, false);
				folder->setMetadata(childSystem->getRootFolder()->getMetadata());

				if (folder->getMetadata(MetaDataId::Desc).empty())
				{
					char trstring[1024];

					std::string games_list;

					int games_counter = 0;
					auto games = childSystem->getRootFolder()->getFilesRecursive(GAME, true);
					for (const auto& game : games)
					{
						games_counter++;
						if (games_counter == 3)
							break;

						games_list += '\n';
						games_list += "- " + game->getName();
					}

					games_counter = childSystem->getGameCountInfo()->totalGames;

					snprintf(trstring, 1024, ngettext("This collection contains %i game: %s", "This collection contains %i games, including: %s", games_counter), games_counter, games_list.c_str());

					folder->setMetadata(MetaDataId::Desc, std::string(trstring));
				}

				root->addChild(folder);

				if (folder->getMetadata(MetaDataId::Image).empty())
				{
					const auto& theme = childSystem->getTheme();
					if (theme)
					{
						const ThemeData::ThemeElement* logoElem = theme->getElement("system", "logo", "image");
						if (logoElem && logoElem->has("path"))
						{
							std::string path = logoElem->get<std::string>("path");
							folder->setMetadata(MetaDataId::Image, path);
							folder->setMetadata(MetaDataId::Thumbnail, path);
							folder->enableVirtualFolderDisplay(true);
						}
					}
				}

				for (const auto& child : children)
					folder->addChild(child, false);

				folder->getMetadata().resetChangedFlag();
			}
		}

		if (root->getChildren().size() > 0 && !existingSystem)
		{
			system->loadTheme();

			auto defaultView = Settings::getInstance()->getString(system->getName() + ".defaultView");
			auto gridSizeOverride = Vector2f::parseString(Settings::getInstance()->getString(system->getName() + ".gridSize"));
			system->setSystemViewMode(defaultView, gridSizeOverride, false);

			sSystemVector.push_back(system);
		}

		root->getMetadata().resetChangedFlag();
	}
}
