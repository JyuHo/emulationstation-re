#include "guis/GuiMenuInternal.h"
#include "guis/GuiMenuPages.h"

// Core of the main menu: construction, rows and input handling.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

GuiMenu::GuiMenu(Window* window, bool animate)
    : GuiComponent(window), GuiMenuPages(window), mMenu(window, _("MAIN MENU").c_str())
{
	// MAIN MENU
	bool isFullUI = !UIModeController::getInstance()->isUIModeKid() && !UIModeController::getInstance()->isUIModeKiosk();

	// KODI >
	// GAMES SETTINGS >
	// CONTROLLER & BLUETOOTH >
	// USER INTERFACE SETTINGS >
	// SOUND SETTINGS >
	// NETWORK >
	// SCRAPER >
	// SYSTEM SETTINGS >
	// QUIT >

	// KODI
#ifdef _ENABLE_KODI_
	if (SystemConf::getInstance()->getBool("kodi.enabled", true) && ApiSystem::getInstance()->isScriptingSupported(ApiSystem::KODI))
		addEntry(_("KODI MEDIA CENTER").c_str(), false, [this]
		    {
			    Window* window = mWindow;
			    delete this;
			    if (!ApiSystem::getInstance()->launchKodi(window))
				    LOG(LogWarning) << "Shutdown terminated with non-zero result!"; }, "iconKodi");
#endif

	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::RETROACHIVEMENTS) &&
	    SystemConf::getInstance()->getBool("global.retroachievements") &&
	    Settings::getInstance()->getBool("RetroachievementsMenuitem") &&
	    SystemConf::getInstance()->get("global.retroachievements.username") != "")
		addEntry(_("RETROACHIEVEMENTS").c_str(), true, [this]
		    {
				if (!checkNetwork())
					return;
				GuiRetroAchievements::show(mWindow); }, "iconRetroachievements");

	if (Settings::getInstance()->getBool("ChallengesMenuitem"))
	{
		// the themes made before it have no icon for it
		const bool hasIcon = !ThemeData::getMenuTheme()->getMenuIcon("iconChallenges").empty();
		addEntry(_("CHALLENGES").c_str(), true, [this]
		    { GuiChallenges::show(mWindow); }, hasIcon ? "iconChallenges" : "iconRetroachievements");
	}

	if (Settings::getInstance()->getBool("VersusMenuitem"))
		addEntry(_("VERSUS").c_str(), true, [this]
		    { mWindow->pushGui(new GuiVersus(mWindow)); }, "iconNetplay");

	if (isFullUI)
	{
		if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::GAMESETTINGS))
			addEntry(_("GAME SETTINGS").c_str(), true, [this]
			    { openGamesSettings(); }, "iconGames");

		addEntry(_("USER INTERFACE SETTINGS").c_str(), true, [this]
		    { openUISettings(); }, "iconUI");

		if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::GAMESETTINGS))
			addEntry(GuiControllersSettings::getControllersSettingsLabel(), true, [window]
			    { GuiControllersSettings::openControllersSettings(window); }, "iconControllers");
		else
			addEntry(_("CONFIGURE INPUT"), true, [this]
			    { openConfigInput(); }, "iconControllers");

		addEntry(_("SOUND SETTINGS").c_str(), true, [this]
		    { openSoundSettings(); }, "iconSound");
		addEntry(_("NETWORK SETTINGS").c_str(), true, [this]
		    { openNetworkSettings(); }, "iconNetwork");
		addEntry(_("GAME COLLECTION SETTINGS").c_str(), true, [this]
		    { openCollectionSystemSettings(); }, "iconAdvanced");

		if (!ApiSystem::getInstance()->isScriptingSupported(ApiSystem::GAMESETTINGS))
		{
			for (auto system : SystemData::sSystemVector)
			{
				if (system->isCollection() || system->getEmulators().size() == 0 || (system->getEmulators().size() == 1 && system->getEmulators().begin()->cores.size() <= 1))
					continue;

				addEntry(_("EMULATOR SETTINGS"), true, [this]
				    { openEmulatorSettings(); }, "iconGames");
				break;
			}
		}

		addEntry(_("SCRAPER").c_str(), true, [this]
		    { openScraperSettings(); }, "iconScraper");

		if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::THEMESDOWNLOADER))
			addEntry(_("UPDATES & DOWNLOADS"), true, [this]
			    { openUpdatesSettings(); }, "iconUpdates");

		// Works offline too: the last downloaded catalog is kept, so installed items can be removed
		addEntry(_("EMULATOR CATALOG"), true, [this]
		    { mWindow->pushGui(new GuiEmulatorCatalog(mWindow)); }, "iconGames");

		if (SystemConf::getInstance()->getBool(Romm::CONF_ENABLED, false))
			addEntry(_("ROMM").c_str(), true, [this]
			    { GuiRommSettings::open(mWindow); }, "iconCloud");

		addEntry(_("SYSTEM SETTINGS").c_str(), true, [this]
		    { openSystemSettings(); }, "iconSystem");
	}
	else
	{
		addEntry(_("INFORMATION").c_str(), true, [this]
		    { openSystemInformations(); }, "iconSystem");

		if (!Settings::getInstance()->getBool("ForceKiosk") && !Settings::getInstance()->getBool("ForceKid"))
			addEntry(_("UNLOCK USER INTERFACE MODE").c_str(), true, [this]
			    { exitKidMode(); }, "iconAdvanced");
	}

	addEntry(_("QUIT").c_str(), true, [this]
	    { openQuitMenu(); }, "iconQuit");

	addChild(&mMenu);
	addVersionInfo();
	setSize(mMenu.getSize());

	if (animate)
	{
		if (Renderer::ScreenSettings::fullScreenMenus())
			animateTo(Vector2f((Renderer::getScreenWidth() - getSize().x()) / 2, (Renderer::getScreenHeight() - getSize().y()) / 2));
		else
			animateTo(Vector2f((Renderer::getScreenWidth() - mSize.x()) / 2, Renderer::getScreenHeight() * 0.15f));
	}
	else
	{
		if (Renderer::ScreenSettings::fullScreenMenus())
			setPosition((Renderer::getScreenWidth() - mSize.x()) / 2, (Renderer::getScreenHeight() - mSize.y()) / 2);
		else
			setPosition((Renderer::getScreenWidth() - mSize.x()) / 2, Renderer::getScreenHeight() * 0.15f);
	}
}

void GuiMenu::addEntry(const std::string& name, bool add_arrow, const std::function<void()>& func, const std::string& iconName)
{
	auto theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;
	unsigned int color = theme->Text.color;

	ComponentListRow row;

	MenuComponent::addMenuIcon(mWindow, row, iconName);

	auto text = std::make_shared<TextComponent>(mWindow, name, font, color);
	row.addElement(text, true);

	if (EsLocale::isRTL())
		text->setHorizontalAlignment(Alignment::ALIGN_RIGHT);

	if (add_arrow)
	{
		std::shared_ptr<ImageComponent> bracket = makeArrow(mWindow);

		if (EsLocale::isRTL())
			bracket->setFlipX(true);

		row.addElement(bracket, false);
	}

	row.makeAcceptInputHandler(func);
	mMenu.addRow(row);
}

bool GuiMenu::input(InputConfig* config, Input input)
{
	if (GuiComponent::input(config, input))
		return true;

	if ((config->isMappedTo(BUTTON_BACK, input) || config->isMappedTo("start", input)) && input.value != 0)
	{
		delete this;
		return true;
	}

	return false;
}

std::vector<HelpPrompt> GuiMenu::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt("up/down", _("CHOOSE")));
	prompts.push_back(HelpPrompt(BUTTON_OK, _("SELECT")));
	prompts.push_back(HelpPrompt("start", _("CLOSE"), [&]
	    { delete this; }));
	return prompts;
}

bool GuiMenu::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	if (pResult)
		pResult->push_back(this);   // Always return this as it's a fake fullscreen, so we always have click events
	GuiComponent::hitTest(x, y, parentTransform, pResult);
	return true;
}

bool GuiMenu::onMouseClick(int button, bool pressed, int x, int y)
{
	if (pressed && button == 1 && !mMenu.isMouseOver())
	{
		delete this;
		return true;
	}

	return (button == 1);
}
