#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "es_rust_theme_page.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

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

		const auto themeViews = system != nullptr ? theme->getViewsOfTheme() : std::vector<std::pair<std::string, std::string>>{};
		std::vector<EsThemeStyleView> views;
		views.reserve(themeViews.size());
		for (const auto& [name, displayName] : themeViews)
			views.push_back({ Utils::RustText::view(name), Utils::RustText::view(displayName) });

		const std::string viewPreference = Settings::getInstance()->getString("GamelistViewStyle");
		const bool preferenceExists = theme->hasView(viewPreference);
		const bool showViewStyle = es_theme_config_styles({ views.data(), views.size() }, system != nullptr, Utils::RustText::view(viewPreference), preferenceExists, gamelist_style.get(),
		    [](void* out, const EsRowLabel* label, EsText value, bool isChosen)
		    { static_cast<OptionListComponent<std::string>*>(out)->add(settingsRowText(*label), Utils::RustText::text(value), isChosen); });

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

		mGridSize = std::make_shared<OptionListComponent<std::string>>(mWindow, _("DEFAULT GRID SIZE"), false);

		es_theme_grid_size_choices(gridOverride.x(), gridOverride.y(), mGridSize.get(),
		    [](void* out, const EsRowLabel* label, EsText value, bool isChosen)
		    { static_cast<OptionListComponent<std::string>*>(out)->add(settingsRowText(*label), Utils::RustText::text(value), isChosen); });

		if (!mGridSize->hasSelection())
			mGridSize->selectFirstItem();

		themeconfig->addWithLabel(_("DEFAULT GRID SIZE"), mGridSize);
	}

	context.gamelistStyle = std::move(gamelist_style);
	context.gridSize = std::move(mGridSize);
}
