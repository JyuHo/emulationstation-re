#include "ThemeData.h"

#include "Paths.h"
#include "Settings.h"
#include "ThemeSetRust.h"
#include "utils/FileSystemUtil.h"
#include "utils/VectorEx.h"

#include <map>
#include <string>
#include <vector>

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
			if (ThemeSetRust::hidden(Utils::FileSystem::getFileName(*it)))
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

std::string ThemeData::getThemeFromCurrentSet(const std::string& system)
{
	std::map<std::string, ThemeSet> themeSets = ThemeData::getThemeSets();
	if (themeSets.empty())
		return "";

	const ThemeSetRust::Selected selected = ThemeSetRust::select(themeSets, Settings::getInstance()->getString("ThemeSet"), system);
	if (!selected.found)
		return "";

	if (selected.changed)
		Settings::getInstance()->setString("ThemeSet", selected.name);

	return selected.path;
}
