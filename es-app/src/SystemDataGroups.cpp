// System groups.
//
// Groups are virtual systems made of child systems; these helpers resolve the
// group name, its children and the parent group of a child.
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

bool SystemData::isGroupChildSystem()
{
	if (mEnvData != nullptr && !mEnvData->mGroup.empty())
	{
		if (mEnvData->mAutoUngroup)
			return false;

		return !Settings::getInstance()->getBool(mEnvData->mGroup + ".ungroup") && !Settings::getInstance()->getBool(getName() + ".ungroup");
	}

	return false;
}

std::unordered_set<std::string> SystemData::getAllGroupNames()
{
	auto hiddenSystems = Settings::getInstance()->getHiddenSystems();

	std::unordered_set<std::string> names;

	for (const auto& sys : SystemData::sSystemVector)
	{
		std::string name;
		if (sys->isGroupSystem())
			name = sys->getName();
		else if (sys->mEnvData != nullptr && !sys->mEnvData->mGroup.empty())
			name = sys->mEnvData->mGroup;

		if (!name.empty() && hiddenSystems.find(name) == hiddenSystems.cend())
			names.insert(name);
	}

	return names;
}

std::unordered_set<std::string> SystemData::getGroupChildSystemNames(const std::string& groupName)
{
	std::unordered_set<std::string> names;

	for (const auto& sys : SystemData::sSystemVector)
		if (sys->mEnvData != nullptr && sys->mEnvData->mGroup == groupName)
			names.insert(sys->getName());

	return names;
}

SystemData* SystemData::getParentGroupSystem()
{
	if (!isGroupChildSystem() || isGroupSystem())
		return this;

	for (const auto& sys : SystemData::sSystemVector)
		if (sys->isGroupSystem() && sys->getName() == mEnvData->mGroup && !mEnvData->mAutoUngroup)
			return sys;

	return this;
}
