#include "ThemeData.h"

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/NinePatchComponent.h"
#include "components/VideoVlcComponent.h"
#include "components/PostProcessShaderComponent.h"
#include "components/StackPanelComponent.h"
#include "components/ClockComponent.h"
#include "components/NetworkIconComponent.h"
#include "components/BatteryIconComponent.h"
#include "components/BatteryTextComponent.h"
#include "components/WebImageComponent.h"
#include "components/RatingComponent.h"
#include "components/RectangleComponent.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/Platform.h"
#include "Log.h"
#include "Settings.h"
#include "SystemConf.h"
#include <algorithm>
#include "LocaleES.h"
#include "anim/ThemeStoryboard.h"
#include "Paths.h"
#include "utils/HtmlColor.h"
#include "utils/VectorEx.h"
#include <unordered_set>

#define MINIMUM_THEME_FORMAT_VERSION 3
#define CURRENT_THEME_FORMAT_VERSION 6

std::map<std::string, ThemeSet> ThemeData::getThemeSets()
{
	// Later paths win: system themes first, user themes last
	std::vector<std::string> paths;
	for (auto it = Paths::getSystemDataPaths().crbegin(); it != Paths::getSystemDataPaths().crend(); ++it)
		paths.push_back(*it + "/themes");
	paths.push_back(Paths::getThemesPath());
	paths.push_back(Paths::getUserThemesPath());

	std::map<std::string, ThemeSet> sets;

	for (const auto& path : VectorHelper::distinct(paths, [](auto x)
	         { return x; }))
	{
		if (!Utils::FileSystem::isDirectory(path))
			continue;

		Utils::FileSystem::stringList dirContent = Utils::FileSystem::getDirContent(path);

		for (Utils::FileSystem::stringList::const_iterator it = dirContent.cbegin(); it != dirContent.cend(); ++it)
		{
			if (Utils::String::startsWith(Utils::FileSystem::getFileName(*it), "."))
				continue;

			if (Utils::FileSystem::isDirectory(*it))
			{
				ThemeSet set = { *it };
				sets[set.getName()] = set;
			}
		}
	}

	return sets;
}

std::string ThemeData::getCurrentThemeRootPath()
{
	auto themeSets = ThemeData::getThemeSets();
	if (themeSets.empty())
		return "";

	std::map<std::string, ThemeSet>::const_iterator set = themeSets.find(Settings::getInstance()->getString("ThemeSet"));
	if (set == themeSets.cend())
	{
		// currently selected theme set is missing, so just pick the first available set
		set = themeSets.cbegin();
		Settings::getInstance()->setString("ThemeSet", set->first);
	}

	return set->second.path;
}

std::string ThemeData::getThemeFromCurrentSet(const std::string& system)
{
	std::map<std::string, ThemeSet> themeSets = ThemeData::getThemeSets();
	if (themeSets.empty())
	{
		// no theme sets available
		return "";
	}

	std::map<std::string, ThemeSet>::const_iterator set = themeSets.find(Settings::getInstance()->getString("ThemeSet"));
	if (set == themeSets.cend())
	{
		// currently selected theme set is missing, so just pick the first available set
		set = themeSets.cbegin();
		Settings::getInstance()->setString("ThemeSet", set->first);
	}

	return set->second.getThemePath(system);
}
