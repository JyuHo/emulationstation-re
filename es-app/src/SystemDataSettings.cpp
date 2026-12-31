// Per-system settings.
//
// These accessors read the user settings scoped to the system name (display
// flags, favorites, tags, folder view mode) and create the save-state
// repository lazily on first use. Boolean getters return the configured
// default when the key is absent, which keeps new settings backward
// compatible with existing systems.cfg files. Display flags are evaluated in
// the order expected by the metadata icons.
#include "SystemData.h"

#include "es_rust.h"
#include "utils/RustText.h"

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
	using Utils::RustText::view;

	if (mShowFilenames == nullptr)
	{
		auto group = getParentGroupSystem();
		std::string name = group ? group->getName() : getName();

		auto curFn = Settings::getInstance()->getString(name + ".ShowFilenames");
		mShowFilenames = std::make_shared<bool>(es_system_show_filenames(Settings::getInstance()->getBool("ShowFilenames"), view(curFn)));
	}

	return *mShowFilenames;
}

bool SystemData::getBoolSetting(const std::string& settingName)
{
	bool show = Settings::getInstance()->getBool(settingName);
	auto spf = Settings::getInstance()->getString(getName() + "." + settingName);
	return es_system_bool_setting(show, Utils::RustText::view(spf));
}

bool SystemData::getShowParentFolder()
{
	return getBoolSetting("ShowParentFolder");
}

std::string SystemData::getFolderViewMode()
{
	using Utils::RustText::view;

	const std::string showFoldersMode = Settings::getInstance()->getString("FolderViewMode");
	const std::string fvm = Settings::getInstance()->getString(getName() + ".FolderViewMode");
	const bool isBundle = this == CollectionSystemManager::get()->getCustomCollectionsBundle();

	std::string mode;
	es_system_folder_view_mode(view(showFoldersMode), view(fvm), isBundle, getName() == "windows_installers", &mode, Utils::RustText::append);
	return mode;
}

bool SystemData::getShowFavoritesFirst()
{
	if (!getShowFavoritesIcon())
		return false;

	return getBoolSetting("FavoritesFirst");
}

bool SystemData::getShowFavoritesIcon()
{
	return es_system_show_favorites_icon(Utils::RustText::view(getName()));
}

bool SystemData::getShowCheevosIcon()
{
	using Utils::RustText::view;

	if (!es_system_cheevos_icon_applies(view(getName()), SystemConf::getInstance()->getBool("global.retroachievements")))
		return false;

	return es_system_show_cheevos_icon(isCollection(), isCheevosSupported());
}

int SystemData::getShowTags()
{
	using Utils::RustText::view;

	const std::string show = Settings::getInstance()->getString("ShowTags");
	const std::string spf = Settings::getInstance()->getString(getName() + ".ShowTags");
	return es_system_choice_setting(view(show), view(spf));
}

int SystemData::getShowFlags()
{
	using Utils::RustText::view;

	if (!getShowFavoritesIcon())
		return false;

	if (hasPlatformId(PlatformIds::IMAGEVIEWER) || hasPlatformId(PlatformIds::PLATFORM_IGNORE))
		return false;

	const std::string show = Settings::getInstance()->getString("ShowFlags");
	const std::string spf = Settings::getInstance()->getString(getName() + ".ShowFlags");
	return es_system_choice_setting(view(show), view(spf));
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
