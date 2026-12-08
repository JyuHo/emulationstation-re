// Per-system settings.
//
// These accessors read the user settings scoped to the system name (display
// flags, favorites, tags, folder view mode) and create the save-state
// repository lazily on first use. Boolean getters return the configured
// default when the key is absent, which keeps new settings backward
// compatible with existing systems.cfg files. Display flags are evaluated in
// the order expected by the metadata icons.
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

void SystemData::resetSettings()
{
	for (const auto& sys : sSystemVector)
		sys->mShowFilenames.reset();
}

SaveStateRepository* SystemData::getSaveStateRepository()
{
	if (mSaveRepository == nullptr)
		mSaveRepository = new SaveStateRepository(this);

	return mSaveRepository;
}

bool SystemData::getShowFilenames()
{
	if (mShowFilenames == nullptr)
	{
		auto group = getParentGroupSystem();
		std::string name = group ? group->getName() : getName();

		auto curFn = Settings::getInstance()->getString(name + ".ShowFilenames");
		if (curFn.empty())
			mShowFilenames = std::make_shared<bool>(Settings::getInstance()->getBool("ShowFilenames"));
		else
			mShowFilenames = std::make_shared<bool>(curFn == "1");
	}

	return *mShowFilenames;
}

bool SystemData::getBoolSetting(const std::string& settingName)
{
	bool show = Settings::getInstance()->getBool(settingName);

	auto spf = Settings::getInstance()->getString(getName() + "." + settingName);
	if (spf == "1")
		return true;
	else if (spf == "0")
		return false;

	return show;
}

bool SystemData::getShowParentFolder()
{
	return getBoolSetting("ShowParentFolder");
}

std::string SystemData::getFolderViewMode()
{
	if (this == CollectionSystemManager::get()->getCustomCollectionsBundle())
		return "always";

	std::string showFoldersMode = Settings::getInstance()->getString("FolderViewMode");

	auto fvm = Settings::getInstance()->getString(getName() + ".FolderViewMode");
	if (!fvm.empty() && fvm != "auto")
		showFoldersMode = fvm;

	if ((fvm.empty() || fvm == "auto") && this == CollectionSystemManager::get()->getCustomCollectionsBundle())
		showFoldersMode = "always";
	else if (getName() == "windows_installers")
		showFoldersMode = "always";

	return showFoldersMode;
}

bool SystemData::getShowFavoritesFirst()
{
	if (!getShowFavoritesIcon())
		return false;

	return getBoolSetting("FavoritesFirst");
}

bool SystemData::getShowFavoritesIcon()
{
	return getName() != "favorites" && getName() != "recent";
}

bool SystemData::getShowCheevosIcon()
{
	if (getName() != "retroachievements" && SystemConf::getInstance()->getBool("global.retroachievements"))
		return isCollection() || isCheevosSupported();

	return false;
}

int SystemData::getShowTags()
{
	int show = Utils::String::toInteger(Settings::getInstance()->getString("ShowTags"));

	auto spf = Settings::getInstance()->getString(getName() + ".ShowTags");
	if (spf == "" || spf == "auto")
		return show;

	return Utils::String::toInteger(spf);
}

int SystemData::getShowFlags()
{
	if (!getShowFavoritesIcon())
		return false;

	if (hasPlatformId(PlatformIds::IMAGEVIEWER) || hasPlatformId(PlatformIds::PLATFORM_IGNORE))
		return false;

	int show = Utils::String::toInteger(Settings::getInstance()->getString("ShowFlags"));

	auto spf = Settings::getInstance()->getString(getName() + ".ShowFlags");
	if (spf == "" || spf == "auto")
		return show;

	return Utils::String::toInteger(spf);
}

BindableRandom::BindableRandom(SystemData* system)
{
	mSystem = system;
}

BindableProperty BindableRandom::getProperty(const std::string& name)
{
	if (mRandom.empty())
	{
		SystemRandomPlaylist::PlaylistType type = SystemRandomPlaylist::IMAGE;

		if (name == "thumbnail")
			type = SystemRandomPlaylist::THUMBNAIL;
		else if (name == "marquee")
			type = SystemRandomPlaylist::MARQUEE;
		else if (name == "fanart")
			type = SystemRandomPlaylist::FANART;
		else if (name == "titleshot")
			type = SystemRandomPlaylist::TITLESHOT;
		else if (name == "video")
			type = SystemRandomPlaylist::VIDEO;

		SystemRandomPlaylist rand(mSystem, type);

		mRandom = rand.getNextItem();
		if (mRandom.empty())
			mRandom = "--empty--";
	}

	if (mRandom == "--empty--")
		return std::string();

	return mRandom;
}
