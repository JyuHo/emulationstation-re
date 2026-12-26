// Compares the files of the choices of the themes in Rust with the C++ code they replaced: GuiMenuThemeFiles.cpp and
// GuiMenuThemeSubsets.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <iterator>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced
	std::map<std::string, std::string> settings;

	struct System
	{
		std::string name;
		std::string themeFolder;
	};

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	std::string setting(const std::string& name)
	{
		const auto it = settings.find(name);
		return it == settings.cend() ? "" : it->second;
	}

	std::string oldSettingName(const std::string& subset)
	{
		std::string settingName = "subset." + subset;
		if (subset == "colorset")
			settingName = "ThemeColorSet";
		else if (subset == "iconset")
			settingName = "ThemeIconSet";
		else if (subset == "menu")
			settingName = "ThemeMenu";
		else if (subset == "systemview")
			settingName = "ThemeSystemView";
		else if (subset == "gamelistview")
			settingName = "ThemeGamelistView";
		else if (subset == "region")
			settingName = "ThemeRegionName";
		return settingName;
	}

	void oldLine(std::string& fileData, const std::string& name, const std::string& value)
	{
		if (!value.empty())
			fileData += name + '=' + value + '\r';
	}

	// saveSubsetSettings
	std::string oldFile(const std::vector<std::string>& subsets, const std::vector<System>& systems)
	{
		std::string fileData;
		for (const auto& subset : subsets)
		{
			const std::string settingName = oldSettingName(subset);
			oldLine(fileData, settingName == "subset." + subset ? settingName : subset, setting(settingName));
			for (const auto& system : systems)
			{
				const std::string name = "subset." + system.themeFolder + "." + subset;
				oldLine(fileData, name, setting(name));
			}
		}
		if (setting("GamelistViewStyle") != "automatic")
			oldLine(fileData, "GamelistViewStyle", setting("GamelistViewStyle"));
		oldLine(fileData, "DefaultGridSize", setting("DefaultGridSize"));
		for (const auto& system : systems)
		{
			oldLine(fileData, system.name + ".defaultView", setting(system.name + ".defaultView"));
			oldLine(fileData, system.name + ".gridSize", setting(system.name + ".gridSize"));
		}
		return fileData;
	}

	// loadSubsetSettings
	std::string oldRead(const std::string& content)
	{
		std::string set;
		std::string line;
		std::istringstream file(content);
		while (std::getline(file, line, '\r'))
		{
			const size_t idx = line.find('=');
			if (idx == std::string::npos || line.find('#') == 0 || line.find(';') == 0)
				continue;

			const std::string name = line.substr(0, idx);
			const std::string value = line.substr(idx + 1);
			if (name.empty() || value.empty())
				continue;
			const std::string settingName = oldSettingName(name);
			if (settingName != "subset." + name)
				set += settingName + "|" + value + "\n";
			else if (name == "GamelistViewStyle" || name == "DefaultGridSize" || name.find(".defaultView") != std::string::npos ||
			    name.find(".gridSize") != std::string::npos || name.rfind("subset.", 0) == 0)
				set += name + "|" + value + "\n";
		}
		return set;
	}

	const std::string choices[] = { "colorset", "iconset", "menu", "systemview", "gamelistview", "region", "logos", "Menu", "bar.size", "" };
	const std::string values[] = { "", "dark", "automatic", "3x2", "a=b", "Été" };

	void checkWrite()
	{
		std::vector<System> systems(below(4));
		for (System& system : systems)
		{
			system.name = below(2) == 0 ? "snes" : "nes";
			system.themeFolder = below(2) == 0 ? system.name : "default";
		}
		std::vector<std::string> subsets(below(6));
		for (std::string& subset : subsets)
			subset = choices[below(std::size(choices))];

		const auto value = []
		{ return values[below(std::size(values))]; };
		settings.clear();
		for (const auto& choice : choices)
		{
			settings[oldSettingName(choice)] = value();
			for (const std::string folder : { "snes", "nes", "default" })
				settings["subset." + folder + "." + choice] = value();
		}
		for (const std::string name : { "GamelistViewStyle", "DefaultGridSize", "snes.defaultView", "nes.defaultView", "snes.gridSize", "nes.gridSize" })
			settings[name] = value();

		std::vector<EsText> subsetViews;
		std::vector<EsText> names;
		std::vector<EsText> folders;
		for (const auto& subset : subsets)
			subsetViews.push_back(Utils::RustText::view(subset));
		for (const auto& system : systems)
		{
			names.push_back(Utils::RustText::view(system.name));
			folders.push_back(Utils::RustText::view(system.themeFolder));
		}
		const EsTexts chosen = { subsetViews.data(), subsetViews.size() };
		const EsTexts nameList = { names.data(), names.size() };
		const EsTexts folderList = { folders.data(), folders.size() };
		const auto get = [](EsText name, void* out, EsAppend append)
		{
			const std::string found = setting(Utils::RustText::text(name));
			append(out, Utils::RustText::view(found).data, found.size());
		};
		std::string file;
		es_theme_file_write(&chosen, &nameList, &folderList, get, &file, Utils::RustText::append);
		check(file == oldFile(subsets, systems), "file written: " + file);
	}

	void checkRead()
	{
		static const std::string pieces[] = { "=", "=", "=", "\r", "\r", "\r", "\n", "#", ";", "subset.", "GamelistViewStyle", "DefaultGridSize",
			".defaultView", ".gridSize", "snes", "dark", " ", "colorset", "iconset", "menu", "systemview", "gamelistview", "region" };
		std::string content;
		for (int count = below(30); count > 0; --count)
			content += pieces[below(std::size(pieces))];

		std::string found;
		const auto add = [](void* out, EsText name, EsText value)
		{ *static_cast<std::string*>(out) += Utils::RustText::text(name) + "|" + Utils::RustText::text(value) + "\n"; };
		es_theme_file_read(Utils::RustText::view(content), &found, add);
		check(found == oldRead(content), "file read: " + content);
	}
}   // namespace

int main()
{
	for (const auto& choice : choices)
	{
		std::string name;
		es_theme_setting(Utils::RustText::view(choice), &name, Utils::RustText::append);
		check(name == oldSettingName(choice), "setting of " + choice);
		std::string systemName;
		es_theme_system_setting(Utils::RustText::view("snes"), Utils::RustText::view(choice), &systemName, Utils::RustText::append);
		check(systemName == "subset.snes." + choice, "setting of a system: " + choice);
	}
	for (int i = 0; i < 200000; ++i)
	{
		checkWrite();
		checkRead();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
