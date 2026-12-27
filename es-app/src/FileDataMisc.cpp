// Misc game properties.
//
// Genre, sort name, players range and the bindable property map used by
// themes and storyboards.
#include "FileData.h"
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

void FileData::setSelectedGame()
{
	TextToSpeech::getInstance()->say(getName(), false);

	Scripting::fireEvent("game-selected", getSourceFileData()->getSystem()->getName(), getPath(), getName());

	std::string desc = getMetadata(MetaDataId::Desc);
	if (!desc.empty())
		TextToSpeech::getInstance()->say(desc, true);

	// A RomM game selected in any view: fetch its missing cover/media in the background
	Romm::onGameShown(this);
}

// Returns the metadata genre, or the first genre of the gamelist entry. The
// sort name is normalized for locale-aware comparison, and the bindable
// property map exposes these values to themes and storyboards. Player ranges
// accept the legacy "1-2" form as well as a single maximum value, which keeps
// old gamelists compatible. The property map is built once and shared by all
// files, so lookups stay cheap during theme binding.
std::string FileData::getGenre()
{
	std::string genre = Genres::genreStringFromIds(Utils::String::split(getMetadata(MetaDataId::GenreIds), ',', true));
	if (genre.empty())
		genre = getMetadata(MetaDataId::Genre);

	return genre;
}

std::string FileData::getSortName() const
{
	// Try to get sortname first to get precedence over (scraped) name
	std::string sortName = getMetadata().get(MetaDataId::SortName);

	// If empty, fallback to the standard display name
	if (sortName.empty())
		sortName = const_cast<FileData*>(this)->getName();

	return sortName;
}

BindableProperty FileData::getProperty(const std::string& name)
{
	auto it = sFileProperties.find(name);
	if (it != sFileProperties.cend())
		return it->second(this);

	if (name == "nameShort")
	{
		auto name = getName();

		for (int i = 0; i < (int)name.size(); i++)
			if (name[i] == '(' || name[i] == '[')
				return name.substr(0, i);

		return name;
	}

	if (name == "nameExtra")
	{
		auto name = getName();

		for (int i = 0; i < (int)name.size(); i++)
			if (name[i] == '(' || name[i] == '[')
				return name.substr(i);

		return "";
	}

	if (name == "collection")
	{
		if (getSystem()->isCollection() || getSystem()->isGroupChildSystem())
		{
			FolderData* parent = getParent();

			if (getType() == FOLDER)
			{
				if (parent != nullptr && (parent->getSystem()->isCollection() || getSystem()->isGroupChildSystem() || getSystem()->isGroupSystem()))
					return BindableProperty(parent->getSystem());
			}

			if (getSystem()->isGroupChildSystem() && parent != nullptr)
			{
				auto group = getSystem()->getParentGroupSystem();
				if (group != nullptr)
				{
					std::string showFoldersMode = group->getFolderViewMode();
					if (showFoldersMode == "never")
						return BindableProperty(getBindableParent());
					else if (showFoldersMode == "having multiple games" && parent && parent->findUniqueGameForFolder() != nullptr)
						return BindableProperty(getBindableParent());
				}
			}

			if (getSystem()->isCollection() || getSystem()->isGroupChildSystem() || getSystem()->isGroupSystem())
				return BindableProperty(getSystem());
		}

		return BindableProperty::Null;   // getProperty("system");
	}

	if (name == "system")
	{
		auto sys = getSourceFileData()->getSystem();
		if (getPath() == ".." && sys->isGroupChildSystem())
		{
			SystemData* group = sys->getParentGroupSystem();
			if (group != nullptr)
				sys = group;
		}

		return BindableProperty(sys);
	}

	if (name == "directory")
	{
		if (!getSystem()->isCollection() && getSystem()->isGroupChildSystem())
		{
			SystemData* group = getSystem()->getParentGroupSystem();
			if (group != nullptr)
				return BindableProperty::EmptyString;
		}

		std::string showFoldersMode = getSystem()->getFolderViewMode();
		if (showFoldersMode == "never")
			return BindableProperty::EmptyString;

		auto parent = getParent();
		if (parent != nullptr)
		{
			if (showFoldersMode == "having multiple games")
			{
				auto fd = parent->findUniqueGameForFolder();
				if (fd != nullptr)
					return BindableProperty::EmptyString;
			}

			if (getSystem()->isCollection() && parent == getSystem()->getRootFolder())
				return BindableProperty::EmptyString;

			if (!parent->isVirtualFolderDisplay())
				return parent->getBreadCrumbPath();
		}

		return BindableProperty::EmptyString;
	}

	if (name == "type")
	{
		switch (getType())
		{
		case FOLDER:
			return BindableProperty("folder", BindablePropertyType::String);
		case PLACEHOLDER:
			return BindableProperty("placeholder", BindablePropertyType::String);
		default:
			return BindableProperty("game", BindablePropertyType::String);
		}
	}

	if (name == "stars")
	{
#define RATINGSTAR _U("\uF005")

		int stars = (int)Math::round(Math::clamp(0.0f, 1.0f, Utils::String::toFloat(getMetadata(MetaDataId::Rating))) * 5.0);

		std::string str;
		for (int i = 0; i < stars; i++)
			str += RATINGSTAR;

		return str;
	}

	if (name == "folder" || name == "isFolder")
		return getType() == FOLDER;

	if (name == "virtualfolder")
		return getType() == FOLDER && (getPath() == ".." || ((FolderData*)this)->isVirtualFolderDisplay());

	if (name == "placeHolder" || name == "isPlaceHolder" || name == "placeholder")
		return getType() == PLACEHOLDER;

	if (name == "playerCount" || name == "playercount")
	{
		std::string value = getMetadata().get("players");
		auto split = value.rfind('+');
		if (split != std::string::npos)
			return value.substr(0, split);

		split = value.rfind('-');
		if (split != std::string::npos)
			return value.substr(split + 1);

		return (int)Math::clamp(1, 9, Utils::String::toInteger(value));
	}

	if (name == "hasManual" || name == "hasmanual")
	{
		if (Settings::getInstance()->getBool("PreloadMedias"))
			return !getMetadata(MetaDataId::Manual).empty() || !getMetadata(MetaDataId::Magazine).empty();   // ? _("YES") : _("NO");

		return Utils::FileSystem::exists(getMetadata(MetaDataId::Manual)) || Utils::FileSystem::exists(getMetadata(MetaDataId::Magazine));   // ? _("YES") : _("NO");
	}

	if (name == "hasSaveState" || name == "hassavestate" || name == "savestate")
	{
		bool hasSaveState = SaveStateRepository::isEnabled(this) && getSourceFileData()->getSystem()->getSaveStateRepository()->hasSaveStates(this);
		return hasSaveState;
	}

	if (name == "releaseyear" || name == "releaseYear")
	{
		std::string releaseDateMeta = getMetadata(MetaDataId::ReleaseDate);
		if (releaseDateMeta.empty())
			return releaseDateMeta;

		Utils::Time::DateTime date = releaseDateMeta;
		if (!date.isValid())
			return std::string();

		return Utils::Time::timeToString(date.getTime(), "%Y");
	}

	MetaDataList& md = getMetadata();

	if (!md.exists(name))
		return BindableProperty::Null;

	std::string finalValue = md.get(name);

	auto type = md.getType(name);

	switch (type)
	{
	case MetaDataType::MD_PATH:
		return BindableProperty(finalValue, BindablePropertyType::Path);
	case MetaDataType::MD_INT:
		return Utils::String::toInteger(finalValue);
	case MetaDataType::MD_RATING:
		return Utils::String::toFloat(finalValue);
	case MetaDataType::MD_BOOL:
		return finalValue == "1" || finalValue == "true";
	case MetaDataType::MD_TIME:
	case MetaDataType::MD_DATE:
		return finalValue.empty() || finalValue == "0" ? "" : Utils::Time::timeToString(Utils::Time::DateTime(finalValue).getTime(), type == MetaDataType::MD_TIME ? "%Y%m%dT%H%M%S" : "%Y%m%d");
	default:
		break;
	}

	return finalValue;
}

// Parses the players metadata into a [min, max] range.
std::pair<int, int> FileData::parsePlayersRange()
{
	std::string players = getMetadata(MetaDataId::Players);
	if (players.empty())
		return std::pair<int, int>(-1, -1);

	auto key = players;

	int min = 1;

	auto split = key.rfind('+');
	if (split != std::string::npos)
		key = Utils::String::replace(key, "+", "-99999");

	split = key.rfind('-');
	if (split != std::string::npos)
	{
		min = Utils::String::toInteger(key.substr(0, split));
		key = key.substr(split + 1);
	}

	int max = Utils::String::toInteger(key);

	return std::pair<int, int>(min, max);
}

IBindable* FileData::getBindableParent()
{
	SystemData* sys = getSystem();

	SystemData* group = sys->getParentGroupSystem();

	if (group != nullptr && sys->isGroupChildSystem())
		return group;

	if (group != nullptr && group != sys)
	{
		std::string showFoldersMode = group->getFolderViewMode();
		if (showFoldersMode == "never")
			return group;

		if (showFoldersMode == "having multiple games")
		{
			for (const auto& child : group->getRootFolder()->getChildren())
			{
				if (child->getType() == FOLDER && ((FolderData*)child)->getChildCount() == 1)
					if (((FolderData*)child)->getChildren()[0] == this)
						return group;
			}
		}
	}

	FolderData* parent = getParent();

	if (getPath() == "..")
	{
		if (sys->isCollection())
		{
			parent = sys->getRootFolder()->getParent();
			if (parent != nullptr)
				return parent->getSystem();
		}

		if (group != nullptr && sys->isGroupChildSystem())
			return group;
	}

	while (parent != nullptr)
	{
		sys = parent->getSystem();

		//	if (sys->isCollection())
		//		return sys;

		parent = parent->getParent();
	}

	return sys;
}
