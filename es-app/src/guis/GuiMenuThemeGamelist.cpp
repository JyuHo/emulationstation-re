#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "utils/RustTexts.h"

// Per-system gamelist display and icon options.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

// Adds an AUTO/YES/NO row whose value is stored per system, with the inherited global value
// shown in the description. Every icon toggle of the gamelist options page uses this shape.
static void addSystemYesNoOption(Window* window, GuiSettings* themeconfig, SystemData* system, const std::string& label, const std::string& setting, const std::string& defaultText)
{
	auto current = Settings::getInstance()->getString(system->getName() + "." + setting);
	auto option = std::make_shared<OptionListComponent<std::string>>(window, label, false);
	option->add(_("AUTO"), "", current.empty() || current == "auto");
	option->add(_("YES"), "1", current == "1");
	option->add(_("NO"), "0", current == "0");
	themeconfig->addWithDescription(label, _("DEFAULT VALUE") + " : " + defaultText, option);
	themeconfig->addSaveFunc([themeconfig, option, system, setting]
	    {
		if (Settings::getInstance()->setString(system->getName() + "." + setting, option->getSelected()))
			themeconfig->setVariable("reloadAll", true); });
}

void GuiMenuPages::addThemeGamelistSystemOptions(ThemeConfigurationContext& context)
{
	Window* mWindow = context.window;
	GuiSettings* themeconfig = context.gui;
	SystemData* system = context.system;
	const std::string& systemTheme = context.systemTheme;

	if (!systemTheme.empty())
	{
		themeconfig->addGroup(_("GAMELIST OPTIONS"));

		// Show favorites first in gamelists
		addSystemYesNoOption(mWindow, themeconfig, system, _("SHOW FAVORITES ON TOP"), "FavoritesFirst",
		    Settings::getInstance()->getBool("FavoritesFirst") ? _("YES") : _("NO"));

		// Show hidden files
		addSystemYesNoOption(mWindow, themeconfig, system, _("SHOW HIDDEN FILES"), "ShowHiddenFiles",
		    Settings::ShowHiddenFiles() ? _("YES") : _("NO"));

		// Directory depth to index
		auto globalDepth = Settings::IndexDirectoryDepth();
		auto defDepth = globalDepth <= 0 ? _("UNLIMITED") : std::to_string(globalDepth);
		auto curDepth = Settings::getInstance()->getString(system->getName() + ".IndexDirectoryDepth");
		auto dirDepth = std::make_shared<OptionListComponent<std::string>>(mWindow, _("DIRECTORY DEPTH TO INDEX"), false);
		dirDepth->add(_("AUTO"), "", curDepth == "" || curDepth == "auto");
		dirDepth->add(_("UNLIMITED"), "0", curDepth == "0");
		for (int i = 1; i <= 10; i++)
			dirDepth->add(std::to_string(i), std::to_string(i), curDepth == std::to_string(i));
		if (!dirDepth->hasSelection())   // keep a hand-edited value (e.g. "15") selectable
			dirDepth->add(curDepth, curDepth, true);
		themeconfig->addWithDescription(_("DIRECTORY DEPTH TO INDEX"), _("DEFAULT VALUE") + " : " + defDepth, dirDepth);
		themeconfig->addSaveFunc([themeconfig, dirDepth, system]
		    {
			if (Settings::getInstance()->setString(system->getName() + ".IndexDirectoryDepth", dirDepth->getSelected()))
			{
				themeconfig->setVariable("reloadAll", true);
				themeconfig->setVariable("forceReloadGames", true);
			} });

		// Folder View Mode
		auto folderView = Settings::getInstance()->getString("FolderViewMode");
		auto defFol = folderView.empty() ? "" : Utils::String::toUpper(_(folderView.c_str()));
		auto curFol = Settings::getInstance()->getString(system->getName() + ".FolderViewMode");

		auto foldersBehavior = std::make_shared<OptionListComponent<std::string>>(mWindow, _("SHOW FOLDERS"), false);
		foldersBehavior->add(_("AUTO"), "", curFol == "" || curFol == "auto");   //  + " (" + defFol + ")"
		foldersBehavior->add(_("always"), "always", curFol == "always");
		foldersBehavior->add(_("never"), "never", curFol == "never");
		foldersBehavior->add(_("having multiple games"), "having multiple games", curFol == "having multiple games");

		themeconfig->addWithDescription(_("SHOW FOLDERS"), _("DEFAULT VALUE") + " : " + defFol, foldersBehavior);
		themeconfig->addSaveFunc([themeconfig, foldersBehavior, system]
		    {
			if (Settings::getInstance()->setString(system->getName() + ".FolderViewMode", foldersBehavior->getSelected()))
				themeconfig->setVariable("reloadAll", true); });

		// Show parent folder in gamelists
		addSystemYesNoOption(mWindow, themeconfig, system, _("SHOW '..' PARENT FOLDER"), "ShowParentFolder",
		    Settings::getInstance()->getBool("ShowParentFolder") ? _("YES") : _("NO"));
		themeconfig->addGroup(_("ICONS"));

		// Tags
		auto defShowTag = Settings::getInstance()->getString("ShowTags");
		if (defShowTag == "1")
			defShowTag = _("AFTER NAME");
		else if (defShowTag == "2")
			defShowTag = _("NO");
		else
			defShowTag = _("BEFORE NAME");

		auto curShowTag = Settings::getInstance()->getString(system->getName() + ".ShowTags");
		auto showTags = std::make_shared<OptionListComponent<std::string>>(mWindow, _("SHOW TAGS ICONS"), false);
		showTags->addRange({ { _("AUTO"), "auto" }, { _("BEFORE NAME"), "0" }, { _("AFTER NAME"), "1" }, { _("NO"), "2" } }, curShowTag);

		themeconfig->addWithDescription(_("SHOW TAGS ICONS"), _("DEFAULT VALUE") + " : " + defShowTag, showTags);
		themeconfig->addSaveFunc([themeconfig, showTags, system]
		    {
				if (Settings::getInstance()->setString(system->getName() + ".ShowTags", showTags->getSelected()))
					themeconfig->setVariable("reloadAll", true); });

		// Show flags
		auto defSF = Settings::getInstance()->getString("ShowFlags");
		if (defSF == "1")
			defSF = _("BEFORE NAME");
		else if (defSF == "2")
			defSF = _("AFTER NAME");
		else
			defSF = _("NO");

		auto curSF = Settings::getInstance()->getString(system->getName() + ".ShowFlags");
		auto showRegionFlags = std::make_shared<OptionListComponent<std::string>>(mWindow, _("SHOW REGION FLAG"), false);

		showRegionFlags->addRange({ { _("AUTO"), "auto" },
		                              { _("NO"), "0" },
		                              { _("BEFORE NAME"), "1" },
		                              { _("AFTER NAME"), "2" } },
		    curSF);

		themeconfig->addWithDescription(_("SHOW REGION FLAG"), _("DEFAULT VALUE") + " : " + defSF, showRegionFlags);
		themeconfig->addSaveFunc([themeconfig, showRegionFlags, system]
		    {
			if (Settings::getInstance()->setString(system->getName() + ".ShowFlags", showRegionFlags->getSelected()))
				themeconfig->setVariable("reloadAll", true); });

		// Show SaveStates
		addSystemYesNoOption(mWindow, themeconfig, system, _("SHOW SAVESTATE ICON"), "ShowSaveStates",
		    Settings::getInstance()->getBool("ShowSaveStates") ? _("YES") : _("NO"));
		// Show Manual
		addSystemYesNoOption(mWindow, themeconfig, system, _("SHOW MANUAL ICON"), "ShowManualIcon",
		    Settings::getInstance()->getBool("ShowManualIcon") ? _("YES") : _("NO"));
		// Show Cheevos
		addSystemYesNoOption(mWindow, themeconfig, system, _("SHOW RETROACHIEVEMENTS ICON"), "ShowCheevosIcon",
		    Settings::getInstance()->getBool("ShowCheevosIcon") ? _("YES") : _("NO"));
		// Show gun icons
		addSystemYesNoOption(mWindow, themeconfig, system, _("SHOW GUN ICON"), "ShowGunIconOnGames",
		    Settings::getInstance()->getBool("ShowGunIconOnGames") ? _("YES") : _("NO"));
		// Show wheel icons
		addSystemYesNoOption(mWindow, themeconfig, system, _("SHOW WHEEL ICON"), "ShowWheelIconOnGames",
		    Settings::getInstance()->getBool("ShowWheelIconOnGames") ? _("YES") : _("NO"));
		// Show trackball icons
		addSystemYesNoOption(mWindow, themeconfig, system, _("SHOW TRACKBALL ICON"), "ShowTrackballIconOnGames",
		    Settings::getInstance()->getBool("ShowTrackballIconOnGames") ? _("YES") : _("NO"));
		// Show spinner icons
		addSystemYesNoOption(mWindow, themeconfig, system, _("SHOW SPINNER ICON"), "ShowSpinnerIconOnGames",
		    Settings::getInstance()->getBool("ShowSpinnerIconOnGames") ? _("YES") : _("NO"));
		// Show filenames
		auto defFn = Settings::getInstance()->getBool("ShowFilenames") ? _("YES") : _("NO");
		auto curFn = Settings::getInstance()->getString(system->getName() + ".ShowFilenames");

		auto showFilenames = std::make_shared<OptionListComponent<std::string>>(mWindow, _("SHOW FILENAMES INSTEAD"), false);
		showFilenames->add(_("AUTO"), "", curFn == "");
		showFilenames->add(_("YES"), "1", curFn == "1");
		showFilenames->add(_("NO"), "0", curFn == "0");
		themeconfig->addWithDescription(_("SHOW FILENAMES INSTEAD"), _("DEFAULT VALUE") + " : " + defFn, showFilenames);
		themeconfig->addSaveFunc([themeconfig, showFilenames, system]
		    {
			if (Settings::getInstance()->setString(system->getName() + ".ShowFilenames", showFilenames->getSelected()))
			{
				SystemData::resetSettings();
				FileData::resetSettings();

		//		themeconfig->setVariable("reloadCollections", true);
				themeconfig->setVariable("reloadAll", true);
			} });

		// File extensions
		if (!system->isCollection() && system->isGameSystem())
		{
			auto hiddenExts = Utils::String::split(Settings::getInstance()->getString(system->getName() + ".HiddenExt"), ';');

			auto hiddenCtrl = std::make_shared<OptionListComponent<std::string>>(mWindow, _("FILE EXTENSIONS"), true);

			for (const auto& ext : system->getExtensions())
			{
				std::string extid = Utils::String::toLower(Utils::String::replace(ext, ".", ""));
				hiddenCtrl->add(ext, extid, std::find(hiddenExts.cbegin(), hiddenExts.cend(), extid) == hiddenExts.cend());
			}

			themeconfig->addWithLabel(_("FILE EXTENSIONS"), hiddenCtrl);
			themeconfig->addSaveFunc([themeconfig, system, hiddenCtrl]
			    {
				std::vector<std::string> extensions;
				for (const auto& ext : system->getExtensions())
					extensions.push_back(Utils::String::toLower(Utils::String::replace(ext, ".", "")));

				const auto kept = hiddenCtrl->getSelectedObjects();
				const auto extensionViews = Utils::RustText::views(extensions);
				const auto keptViews = Utils::RustText::views(kept);
				std::string hiddenExtensions;
				es_choices_left_out({ extensionViews.data(), extensionViews.size() }, { keptViews.data(), keptViews.size() }, &hiddenExtensions, Utils::RustText::append);

				if (Settings::getInstance()->setString(system->getName() + ".HiddenExt", hiddenExtensions))
				{
					Settings::getInstance()->saveFile();

					themeconfig->setVariable("reloadAll", true);
					themeconfig->setVariable("forceReloadGames", true);
				} });
		}
	}
}
