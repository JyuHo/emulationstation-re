// Applies and stores the theme configuration on close. Rust says which values are kept
// (rust/es-utils/src/theme_page.rs).
//
// The callback compares every selected subset with the stored value, converts values equal to
// the theme default back to an empty string, and remembers whether anything changed. A change
// triggers the lightest reload that can show it: a full reload for theme-wide options, a theme
// and filter reload for one system, or a gamelist reload when only file extensions changed. The
// reset action clears every subset, per-system override and the saved theme file in one pass.
#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "utils/RustTexts.h"

namespace
{
	using Page = GuiMenuPages::ThemeConfigurationContext;

	std::string chosenOption(const Page& page, const GuiMenuPages::ThemeConfigOption& option)
	{
		if (option.component == nullptr)
			return "";
		const std::string chosen = option.component->getSelected();
		const std::string common = Settings::getInstance()->getString(option.defaultSettingName);
		const std::string theme = page.system->getTheme()->getDefaultSubSetValue(option.subset);
		using Utils::RustText::view;
		return Utils::RustText::text(es_theme_kept_choice(view(chosen), !page.systemTheme.empty(), view(common), view(theme)));
	}

	bool saveOptions(const Page& page)
	{
		bool isChanged = false;
		for (const auto& [setting, option] : page.options)
			isChanged |= Settings::getInstance()->setString(setting, chosenOption(page, option));
		return isChanged;
	}

	// The size and the style of the list, for the theme or for the system
	bool saveList(const Page& page)
	{
		std::string size;
		if (page.gridSize != nullptr)
		{
			const std::string chosen = page.gridSize->getSelected();
			es_theme_grid_setting(Utils::RustText::view(chosen), &size, Utils::RustText::append);
		}
		const std::string style = page.gamelistStyle == nullptr ? "" : page.gamelistStyle->getSelected();
		if (!page.systemTheme.empty())
			return page.system->setSystemViewMode(style.empty() ? page.system->getSystemViewMode() : style, Vector2f::parseString(size));

		const bool isChanged = Settings::getInstance()->setString("DefaultGridSize", size);
		return Settings::getInstance()->setString("GamelistViewStyle", style) || isChanged;
	}

	void resetTheme()
	{
		for (auto system : SystemData::sSystemVector)
			system->setSystemViewMode("automatic", Vector2f(0, 0));

		std::vector<std::string> settings;
		for (const auto& setting : Settings::getInstance()->getStringMap())
			settings.push_back(setting.first);
		std::vector<std::string> systems;
		for (auto system : SystemData::sSystemVector)
			systems.push_back(system->getName());
		const auto settingViews = Utils::RustText::views(settings);
		const auto systemViews = Utils::RustText::views(systems);
		es_theme_reset({ settingViews.data(), settingViews.size() }, { systemViews.data(), systemViews.size() }, [](EsText name)
		    { Settings::getInstance()->setString(Utils::RustText::text(name), ""); });

		Settings::getInstance()->saveFile();
		const std::string path = Paths::getConfigPath() + "/themesettings/" + Settings::getInstance()->getString("ThemeSet") + ".cfg";
		if (Utils::FileSystem::exists(path))
			Utils::FileSystem::removeFile(path);
	}

	void reload(const Page& page)
	{
		if (page.gui->getVariable("forceReloadGames"))
		{
			ViewController::reloadAllGames(page.window, false);
		}
		else if (page.systemTheme.empty())
		{
			CollectionSystemManager::get()->updateSystemsList();
			ViewController::get()->reloadAll(page.window);
			page.window->closeSplashScreen();
		}
		else
		{
			page.system->loadTheme();
			page.system->resetFilters();

			ViewController::get()->reloadSystemListViewTheme(page.system);
			ViewController::get()->reloadGameListView(page.system);
		}
	}
}   // namespace

void GuiMenuPages::applyThemeConfiguration(ThemeConfigurationContext& context)
{
	context.gui->addSaveFunc([page = context]
	    {
		const bool hasOption = saveOptions(page);
		const bool isChanged = saveList(page) || hasOption;
		if (page.gui->getVariable("resetTheme"))
			resetTheme();
		if (isChanged || page.gui->getVariable("reloadAll"))
			reload(page); });
}
