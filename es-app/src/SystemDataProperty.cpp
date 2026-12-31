#include "SystemData.h"
#include "SystemDataInternal.h"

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

BindableProperty SystemData::getProperty(const std::string& name)
{
	auto it = properties.find(name);
	if (it != properties.cend())
		return it->second(this);

	if (name == "ascollection" || name == "asCollection")
		return isCollection() ? BindableProperty(this) : BindableProperty::Null;

	if (name == "random")
	{
		if (mBindableRandom == nullptr)
			mBindableRandom = new BindableRandom(this);

		return BindableProperty(mBindableRandom);
	}

	if (name == "image" || name == "logo")
	{
		if (mTheme != nullptr)
		{
			const ThemeData::ThemeElement* logoElem = mTheme->getElement("system", "logo", "image");
			if (logoElem && logoElem->has("path"))
				return BindableProperty(logoElem->get<std::string>("path"), BindablePropertyType::Path);

			return BindableProperty("", BindablePropertyType::Path);
		}
	}

	if (name == "subSystems")
	{
		if (this == CollectionSystemManager::get()->getCustomCollectionsBundle())
			return (int)getRootFolder()->getChildCount();

		return Math::max(1, getGroupChildSystemNames(getName()).size());
	}

	// Statistics
	GameCountInfo* info = getGameCountInfo();
	if (info == nullptr)
		return BindableProperty::Null;

	if (name == "total")
	{
		std::string text;
		if (es_system_total_text(info->totalGames, info->visibleGames, &text, Utils::RustText::append))
			return text;

		return info->totalGames;
	}

	if (name == "played")
		return info->playCount;

	if (name == "favorites")
		return info->favoriteCount;

	if (name == "hidden")
		return info->hiddenCount;

	if (name == "gamesPlayed")
		return info->gamesPlayed;

	if (name == "mostPlayed")
		return info->mostPlayed;

	if (name == "gameTime" && info->playTime != 0)
	{
		std::string timeText;
		es_system_game_time_text(info->playTime, &timeText, Utils::RustText::append);
		return timeText;
	}

	if (name == "lastPlayedDate")
	{
		Utils::Time::DateTime dt = info->lastPlayedDate;
		if (dt.getTime() != 0)
		{
			time_t clockNow = dt.getTime();
			struct tm clockTstruct = *localtime(&clockNow);

			char clockBuf[256];
			strftime(clockBuf, sizeof(clockBuf), "%x", &clockTstruct);

			return BindableProperty(clockBuf, BindablePropertyType::String);
		}

		return BindableProperty::EmptyString;
	}

	if (name == "lastPlayedDateTime")
	{
		Utils::Time::DateTime dt = info->lastPlayedDate;
		if (dt.getTime() != 0)
			return info->lastPlayedDate;

		return BindableProperty::EmptyString;
	}

	return BindableProperty::Null;
}
