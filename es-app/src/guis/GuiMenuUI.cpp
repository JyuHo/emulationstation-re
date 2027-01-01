#include "guis/GuiMenuInternal.h"

#include "es_rust_theme_page.h"
#include "es_rust_ui_theme_meta.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

// User interface settings: theme selection and gamelist display options.
//
// The theme selector saves the subset settings of the old theme before switching, resets all
// per-theme overrides, then restores the new theme's file. The rest of the page contains the
// global display, gamelist and icon switches; each one marks the reload level its finalizer
// needs, so a change only reloads the collections or the whole view when required.

void GuiMenuPages::openUISettings()
{
	auto pthis = this;
	Window* window = mWindow;

	auto s = new GuiSettings(mWindow, _("USER INTERFACE SETTINGS").c_str());

	// theme set
	auto themeSets = ThemeData::getThemeSets();
	auto system = ViewController::get()->getState().getSystem();

	s->addGroup(_("APPEARANCE"));

	if (system != nullptr && !themeSets.empty())
	{
		auto selectedSet = themeSets.find(Settings::getInstance()->getString("ThemeSet"));
		if (selectedSet == themeSets.end())
			selectedSet = themeSets.begin();

		auto theme_set = std::make_shared<OptionListComponent<std::string>>(mWindow, _("THEME SET"), false);

		std::vector<std::string> themeList;
		themeList.reserve(themeSets.size());
		for (auto it = themeSets.begin(); it != themeSets.end(); it++)
			themeList.push_back(it->first);

		std::vector<EsText> themeViews;
		themeViews.reserve(themeList.size());
		for (const auto& name : themeList)
			themeViews.push_back(Utils::RustText::view(name));
		std::vector<std::string> sortedThemes;
		sortedThemes.reserve(themeList.size());
		es_ui_theme_sort({ themeViews.data(), themeViews.size() }, &sortedThemes, [](void* out, EsText name)
		    { static_cast<std::vector<std::string>*>(out)->push_back(Utils::RustText::text(name)); });

		for (const auto& themeName : sortedThemes)
			theme_set->add(themeName, themeName, themeName == selectedSet->first);

		// for (auto it = themeSets.begin(); it != themeSets.end(); it++)
		//	theme_set->add(it->first, it->first, it == selectedSet);

		s->addWithLabel(_("THEME SET"), theme_set);
		s->addSaveFunc([s, theme_set]
		    {
			std::string oldTheme = Settings::getInstance()->getString("ThemeSet");
			if (oldTheme != theme_set->getSelected())
			{
				saveSubsetSettings();

				Settings::getInstance()->setString("ThemeSet", theme_set->getSelected());

				// theme changed without setting options, forcing options to avoid crash/blank theme
				std::vector<EsText> settingViews;
				const auto settingNames = Settings::getInstance()->getTextNames();
				settingViews.reserve(settingNames.size());
				for (const auto& name : settingNames)
					settingViews.push_back(Utils::RustText::view(name));
				es_ui_theme_change_reset({ settingViews.data(), settingViews.size() }, SystemData::sSystemVector.size(), nullptr, [](void*, EsText name)
				    { Settings::getInstance()->setString(Utils::RustText::text(name), ""); }, [](void*, size_t index)
				    { SystemData::sSystemVector[index]->setSystemViewMode("automatic", Vector2f(0, 0)); });

				loadSubsetSettings(theme_set->getSelected());

				s->setVariable("reloadCollections", true);
				s->setVariable("reloadAll", true);
				s->setVariable("reloadGuiMenu", true);

				Scripting::fireEvent("theme-changed", theme_set->getSelected(), oldTheme);
			} });

		bool showThemeConfiguration = es_theme_shows_configuration(system->getTheme()->hasSubsets(), system->getTheme()->hasView("grid"));
		if (showThemeConfiguration)
		{
			s->addSubMenu(_("THEME CONFIGURATION"), [this, s, theme_set]()
			    { GuiMenu::openThemeConfiguration(mWindow, s, theme_set); });
		}
		else   // GameList view style only, acts like Retropie for simple themes
		{
			auto gamelist_style = std::make_shared<OptionListComponent<std::string>>(mWindow, _("GAMELIST VIEW STYLE"), false);

			auto currentSystem = ViewController::get()->getState().getSystem();
			const auto themeViews = currentSystem != nullptr ? currentSystem->getTheme()->getViewsOfTheme() : std::vector<std::pair<std::string, std::string>>{};
			std::vector<EsThemeStyleView> views;
			views.reserve(themeViews.size());
			for (const auto& [name, displayName] : themeViews)
				views.push_back({ Utils::RustText::view(name), Utils::RustText::view(displayName) });
			const std::string viewPreference = Settings::getInstance()->getString("GamelistViewStyle");
			const bool preferenceExists = currentSystem != nullptr && currentSystem->getTheme()->hasView(viewPreference);
			es_theme_simple_styles({ views.data(), views.size() }, currentSystem != nullptr, Utils::RustText::view(viewPreference), preferenceExists, gamelist_style.get(),
			    [](void* out, const EsRowLabel* label, EsText value, bool isChosen)
			    { static_cast<OptionListComponent<std::string>*>(out)->add(settingsRowText(*label), Utils::RustText::text(value), isChosen); });

			s->addWithLabel(_("GAMELIST VIEW STYLE"), gamelist_style);
			s->addSaveFunc([s, gamelist_style]
			    {
				if (Settings::getInstance()->setString("GamelistViewStyle", gamelist_style->getSelected()))
				{
					s->setVariable("reloadAll", true);
					s->setVariable("reloadGuiMenu", true);
				} });
		}
	}

	s->addPart(EsSettingsPart::Interface, { .open = [this](EsRowAction)
	                                          { openScreensaverOptions(); } });

	s->onFinalize([s, pthis, window]
	    {
		if (s->getVariable("reloadCollections"))
			CollectionSystemManager::get()->updateSystemsList();

		if (s->getVariable("reloadAll"))
		{
			ViewController::get()->reloadAll(window);
			window->closeSplashScreen();
		}

		if (s->getVariable("reloadGuiMenu"))
		{
			delete pthis;
			window->pushGui(new GuiMenu(window));
		} });

	mWindow->pushGui(s);
}
