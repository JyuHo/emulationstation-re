#include "guis/GuiMenuInternal.h"

// Theme configuration page: entry point and gamelist style selection.
//
// The theme must already be applied before its options can be edited. The page is built from a
// context so the subset rows, the per-system gamelist rows and the save callback can share the
// selected theme and view without long parameter lists. Global and per-system pages differ
// only by the systemTheme string: empty means the theme itself is being configured, while a
// non-empty value configures one system's view on top of that theme.

void GuiMenu::openThemeConfiguration(Window* mWindow, GuiComponent* s, const std::shared_ptr<OptionListComponent<std::string>>& theme_set, const std::string& systemTheme)
{
	if (theme_set != nullptr && Settings::getInstance()->getString("ThemeSet") != theme_set->getSelected())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("YOU MUST APPLY THE THEME BEFORE EDITING ITS CONFIGURATION"), _("OK")));
		return;
	}

	ThemeConfigurationContext context;
	context.window = mWindow;
	context.system = ViewController::get()->getState().getSystem();
	context.theme = context.system->getTheme();
	context.systemTheme = systemTheme;
	context.gui = new GuiSettings(mWindow, (systemTheme.empty() ? _("THEME CONFIGURATION") : _("VIEW CUSTOMIZATION")).c_str());
	context.themeSubSets = context.theme->getSubSets();

	if (!systemTheme.empty())
	{
		auto glv = ViewController::get()->getGameListView(context.system);
		context.viewName = glv->getName();
		std::string baseType = context.theme->getCustomViewBaseType(context.viewName);

		context.showGridFeatures = (context.viewName == "grid" || baseType == "grid");
	}

	createThemeGamelistOptions(context);
	addThemeSubsetOptions(context);
	addThemeGamelistSystemOptions(context);

	if (systemTheme.empty())
	{
		context.gui->addGroup(_("TOOLS"));

		context.gui->addEntry(_("RESET CUSTOMIZATIONS"), false, [gui = context.gui]
		    {
			gui->setVariable("resetTheme", true);
			gui->setVariable("reloadAll", true);
			gui->close(); });
	}

	applyThemeConfiguration(context);

	mWindow->pushGui(context.gui);
}

void GuiMenuPages::createThemeGamelistOptions(ThemeConfigurationContext& context)
{
	Window* mWindow = context.window;
	GuiSettings* themeconfig = context.gui;
	SystemData* system = context.system;
	ThemeData* theme = context.theme.get();
	const std::string& systemTheme = context.systemTheme;
	bool showGridFeatures = context.showGridFeatures;

	// gamelist_style
	std::shared_ptr<OptionListComponent<std::string>> gamelist_style = nullptr;

	if (systemTheme.empty() || (showGridFeatures && system != nullptr && theme->hasView("grid")))
		themeconfig->addGroup(_("GAMELIST STYLE"));

	if (systemTheme.empty())
	{
		gamelist_style = std::make_shared<OptionListComponent<std::string>>(mWindow, _("GAMELIST VIEW STYLE"), false);

		std::vector<std::pair<std::string, std::string>> styles;
		styles.push_back(std::pair<std::string, std::string>("automatic", _("automatic")));

		bool showViewStyle = true;

		if (system != nullptr)
		{
			auto mViews = theme->getViewsOfTheme();

			showViewStyle = mViews.size() > 1;

			for (auto it = mViews.cbegin(); it != mViews.cend(); ++it)
			{
				if (it->first == "basic" || it->first == "detailed" || it->first == "grid" || it->first == "video" || it->first == "gamecarousel")
					styles.push_back(std::pair<std::string, std::string>(it->first, _(it->first.c_str())));
				else
					styles.push_back(*it);
			}
		}
		else
		{
			styles.push_back(std::pair<std::string, std::string>("basic", _("basic")));
			styles.push_back(std::pair<std::string, std::string>("detailed", _("detailed")));
		}

		auto viewPreference = systemTheme.empty() ? Settings::getInstance()->getString("GamelistViewStyle") : system->getSystemViewMode();
		if (!theme->hasView(viewPreference))
			viewPreference = "automatic";

		for (auto it = styles.cbegin(); it != styles.cend(); it++)
			gamelist_style->add(it->second, it->first, viewPreference == it->first);

		if (!gamelist_style->hasSelection())
			gamelist_style->selectFirstItem();

		if (showViewStyle)
			themeconfig->addWithLabel(_("GAMELIST VIEW STYLE"), gamelist_style);
	}

	// Default grid size
	std::shared_ptr<OptionListComponent<std::string>> mGridSize = nullptr;
	if (showGridFeatures && system != nullptr && theme->hasView("grid"))
	{
		Vector2f gridOverride =
		    systemTheme.empty() ? Vector2f::parseString(Settings::getInstance()->getString("DefaultGridSize")) : system->getGridSizeOverride();

		auto ovv = std::to_string((int)gridOverride.x()) + "x" + std::to_string((int)gridOverride.y());

		mGridSize = std::make_shared<OptionListComponent<std::string>>(mWindow, _("DEFAULT GRID SIZE"), false);

		bool found = false;
		for (auto it = GuiGamelistOptions::gridSizes.cbegin(); it != GuiGamelistOptions::gridSizes.cend(); it++)
		{
			bool sel = (gridOverride == Vector2f(0, 0) && *it == "automatic") || ovv == *it;
			if (sel)
				found = true;

			mGridSize->add(_(it->c_str()), *it, sel);
		}

		if (!found)
			mGridSize->selectFirstItem();

		themeconfig->addWithLabel(_("DEFAULT GRID SIZE"), mGridSize);
	}

	context.gamelistStyle = std::move(gamelist_style);
	context.gridSize = std::move(mGridSize);
}
