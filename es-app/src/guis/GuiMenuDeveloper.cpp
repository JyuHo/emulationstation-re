#include "guis/GuiMenuInternal.h"

// Frontend developer options: video and display tuning.
//
// These rows are intentionally kept out of the user-facing settings pages. Changes that need a
// restart raise the "reboot" variable, changes that affect only the running session are applied
// immediately, and the page finalizer shows the reboot notification once. The helpers below
// follow the group order of the page: video, display, then the tools and input groups that live
// in their own translation units.

void GuiMenuPages::openDeveloperSettings()
{
	Window* window = mWindow;

	auto s = new GuiSettings(mWindow, _("FRONTEND DEVELOPER OPTIONS").c_str());

	addDeveloperVideoOptions(s);
	addDeveloperTools(s);
	addDeveloperDisplayOptions(s);
	addDeveloperInputOptions(s);
	addDeveloperOptimizationOptions(s);

	s->onFinalize([s, window]
	    {
		if (s->getVariable("reboot"))
			window->displayNotificationMessage(_U("\uF011  ") + _("REBOOT REQUIRED TO APPLY THE NEW CONFIGURATION"));

		if (s->getVariable("reloadGames"))
			ViewController::reloadAllGames(window, false);
		else if (s->getVariable("reloadAll"))
		{
			ViewController::get()->reloadAll(window);
			window->closeSplashScreen();
		} });

	mWindow->pushGui(s);
}

void GuiMenuPages::addDeveloperVideoOptions(GuiSettings* s)
{
	s->addGroup(_("VIDEO OPTIONS"));

	// maximum vram
	auto max_vram = std::make_shared<SliderComponent>(mWindow, 40.f, 1000.f, 10.f, "Mb");
	max_vram->setValue((float)(Settings::getInstance()->getInt("MaxVRAM")));
	s->addWithLabel(_("VRAM LIMIT"), max_vram);
	s->addSaveFunc([max_vram]
	    { Settings::getInstance()->setInt("MaxVRAM", (int)round(max_vram->getValue())); });

	s->addSwitch(_("SHOW FRAMERATE"), _("Also turns on the emulator's native FPS counter, if available."), "DrawFramerate", true, nullptr);
	s->addSwitch(_("VSYNC"), "VSync", true, []
	    { Renderer::setSwapInterval(); });
	s->addSwitch(_("RENDER ON DEMAND"), _("Skip frames that are identical to the frame already on screen."), "RenderOnDemand", true, nullptr);
	s->addSwitch(_("BLUR MENU BACKGROUND"), _("Apply a frosted-glass blur behind modal dialogs."), "MenuBackdropBlur", true, nullptr);
	s->addSwitch(_("SUBPIXEL TEXT"), _("Use fractional glyph positions for smoother text motion (experimental)."), "TextSubpixel", true, nullptr);
	s->addSwitch(_("VIDEO PREVIEWS"), _("Play game videos in the gamelist and system views."), "VideoPreviews", true, nullptr);
	s->addSwitch(_("ECO MODE"), _("Stop video previews and cap the interface at 30 fps."), "EcoMode", false, []
	    {
		const bool eco = Settings::getInstance()->getBool("EcoMode");
		Settings::setFpsLimit(eco ? 30 : 0);
		Settings::getInstance()->setBool("VideoPreviews", !eco); });

	// Antialiasing (solves flickering issues with AMD on Windows in some cases)
	auto antiAliasing = std::make_shared<OptionListComponent<int>>(mWindow, _("ANTI-ALIASING (MSAA)"), false);
	antiAliasing->add(_("DISABLED"), 0, Settings::getInstance()->getInt("AntiAliasing") == 0);
	antiAliasing->add("2X", 2, Settings::getInstance()->getInt("AntiAliasing") == 2);
	antiAliasing->add("4X", 4, Settings::getInstance()->getInt("AntiAliasing") == 4);
	if (!antiAliasing->hasSelection())
		antiAliasing->selectFirstItem();
	s->addWithLabel(_("ANTI-ALIASING (MSAA)"), antiAliasing);
	s->addSaveFunc([s, antiAliasing]
	    {
			if (Settings::getInstance()->setInt("AntiAliasing", antiAliasing->getSelected()))
				s->setVariable("reboot", true); });

	auto fpsLimit = std::make_shared<OptionListComponent<int>>(mWindow, _("FPS LIMIT"), false);
	fpsLimit->add(_("NO"), 0, Settings::FpsLimit() == 0);
	fpsLimit->add("25", 25, Settings::FpsLimit() == 25);
	fpsLimit->add("30", 30, Settings::FpsLimit() == 30);
	fpsLimit->add("50", 50, Settings::FpsLimit() == 50);
	fpsLimit->add("60", 60, Settings::FpsLimit() == 60);
	fpsLimit->add("75", 75, Settings::FpsLimit() == 75);
	fpsLimit->add("90", 90, Settings::FpsLimit() == 90);
	fpsLimit->add("100", 100, Settings::FpsLimit() == 100);
	fpsLimit->add("120", 120, Settings::FpsLimit() == 120);
	fpsLimit->add("144", 144, Settings::FpsLimit() == 144);
	s->addWithLabel(_("FPS LIMIT"), fpsLimit);
	s->addSaveFunc([fpsLimit]
	    { Settings::setFpsLimit(fpsLimit->getSelected()); });
}

void GuiMenuPages::addDeveloperDisplayOptions(GuiSettings* s)
{
	s->addGroup(_("DISPLAY SETTINGS"));

	auto menuFontScale = std::make_shared<OptionListComponent<std::string>>(mWindow, _("MENU FONT SCALE"), false);
	menuFontScale->addRange({ { _("AUTO"), "" }, { "100%", "1.0" }, { "110%", "1.1" }, { "125%", "1.25" }, { "133%", "1.31" }, { "150%", "1.5" }, { "175%", "1.75" }, { "200%", "2" }, { "75%", "0.75" }, { "50%", "0.5" } },
	    Settings::getInstance()->getString("MenuFontScale"));
	s->addWithLabel(_("MENU FONT SCALE"), menuFontScale);
	s->addSaveFunc([s, menuFontScale]
	    { if (Settings::getInstance()->setString("MenuFontScale", menuFontScale->getSelected())) s->setVariable("reboot", true); });

	auto fontScale = std::make_shared<OptionListComponent<std::string>>(mWindow, _("FONT SCALE"), false);
	fontScale->addRange({ { _("AUTO"), "" }, { "100%", "1.0" }, { "110%", "1.1" }, { "125%", "1.25" }, { "133%", "1.31" }, { "150%", "1.5" }, { "175%", "1.75" }, { "200%", "2" }, { "75%", "0.75" }, { "50%", "0.5" } },
	    Settings::getInstance()->getString("FontScale"));
	s->addWithLabel(_("THEME FONT SCALE"), fontScale);
	s->addSaveFunc([s, fontScale]
	    { if (Settings::getInstance()->setString("FontScale", fontScale->getSelected())) s->setVariable("reboot", true); });

	auto fullScreenMenus = std::make_shared<OptionListComponent<std::string>>(mWindow, _("FULL SCREEN MENUS"), false);
	fullScreenMenus->addRange({ { _("AUTO"), "" }, { "YES", "true" }, { "NO", "false" } }, Settings::getInstance()->getString("FullScreenMenu"));
	s->addWithLabel(_("FULL SCREEN MENUS"), fullScreenMenus);
	s->addSaveFunc([s, fullScreenMenus]
	    { if (Settings::getInstance()->setString("FullScreenMenu", fullScreenMenus->getSelected())) s->setVariable("reboot", true); });

	auto isSmallScreen = std::make_shared<OptionListComponent<std::string>>(mWindow, _("FORCE SMALL SCREEN THEMING"), false);
	isSmallScreen->addRange({ { _("AUTO"), "" }, { "YES", "true" }, { "NO", "false" } }, Settings::getInstance()->getString("ForceSmallScreen"));
	s->addWithLabel(_("FORCE SMALL SCREEN THEMING"), isSmallScreen);
	s->addSaveFunc([s, isSmallScreen]
	    { if (Settings::getInstance()->setString("ForceSmallScreen", isSmallScreen->getSelected())) s->setVariable("reboot", true); });

	s->addGroup(_("DATA MANAGEMENT"));

	// ExcludeMultiDiskContent
	auto excludeMultiDiskContent = std::make_shared<SwitchComponent>(mWindow);
	excludeMultiDiskContent->setState(Settings::getInstance()->getBool("RemoveMultiDiskContent"));
	s->addWithLabel(_("IGNORE MULTI-FILE DISK CONTENT (CUE/GDI/CCD/M3U)"), excludeMultiDiskContent);
	s->addSaveFunc([excludeMultiDiskContent]
	    { Settings::getInstance()->setBool("RemoveMultiDiskContent", excludeMultiDiskContent->getState()); });

	// enable filters (ForceDisableFilters)
	auto enable_filter = std::make_shared<SwitchComponent>(mWindow);
	enable_filter->setState(!Settings::getInstance()->getBool("ForceDisableFilters"));
	s->addWithDescription(_("ENABLE GAME FILTERING"), _("Whether to show or hide game filtering related settings in the view options."), enable_filter);
	s->addSaveFunc([enable_filter]
	    { Settings::getInstance()->setBool("ForceDisableFilters", !enable_filter->getState()); });

	// gamelist saving
	auto save_gamelists = std::make_shared<SwitchComponent>(mWindow);
	save_gamelists->setState(Settings::getInstance()->getBool("SaveGamelistsOnExit"));
	s->addWithLabel(_("SAVE METADATA ON EXIT"), save_gamelists);
	s->addSaveFunc([save_gamelists]
	    { Settings::getInstance()->setBool("SaveGamelistsOnExit", save_gamelists->getState()); });

	// gamelist
	auto parse_gamelists = std::make_shared<SwitchComponent>(mWindow);
	parse_gamelists->setState(Settings::getInstance()->getBool("ParseGamelistOnly"));
	s->addWithDescription(_("PARSE GAMELISTS ONLY"), _("Debug tool: Don't check if the ROMs actually exist. Can cause problems!"), parse_gamelists);
	s->addSaveFunc([parse_gamelists]
	    { Settings::getInstance()->setBool("ParseGamelistOnly", parse_gamelists->getState()); });

	// Local Art
	auto local_art = std::make_shared<SwitchComponent>(mWindow);
	local_art->setState(Settings::getInstance()->getBool("LocalArt"));
	s->addWithDescription(_("SEARCH FOR LOCAL ART"), _("If no image is specified in the gamelist, try to find media with the same filename to use."), local_art);
	s->addSaveFunc([local_art]
	    { Settings::getInstance()->setBool("LocalArt", local_art->getState()); });
}
