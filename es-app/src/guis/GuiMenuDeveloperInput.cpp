#include "guis/GuiMenuInternal.h"

// Developer input and performance options.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::addDeveloperInputOptions(GuiSettings* s)
{
	s->addGroup(_("USER INTERFACE"));

	// carousel transition option
	auto move_carousel = std::make_shared<SwitchComponent>(mWindow);
	move_carousel->setState(Settings::getInstance()->getBool("MoveCarousel"));
	s->addWithLabel(_("CAROUSEL TRANSITIONS"), move_carousel);
	s->addSaveFunc([move_carousel]
	    { Settings::getInstance()->setBool("MoveCarousel", move_carousel->getState()); });

	// quick system select (left/right in game list view)
	auto quick_sys_select = std::make_shared<SwitchComponent>(mWindow);
	quick_sys_select->setState(Settings::getInstance()->getBool("QuickSystemSelect"));
	s->addWithLabel(_("QUICK SYSTEM SELECT"), quick_sys_select);
	s->addSaveFunc([quick_sys_select]
	    { Settings::getInstance()->setBool("QuickSystemSelect", quick_sys_select->getState()); });

	// quick jump next letter (R2/L2 in game list view)
	auto quick_jump_letter = std::make_shared<SwitchComponent>(mWindow);
	quick_jump_letter->setState(Settings::getInstance()->getBool("QuickJumpLetter"));
	s->addWithLabel(_("QUICK JUMP LETTER"), quick_jump_letter);
	s->addSaveFunc([quick_jump_letter]
	    { Settings::getInstance()->setBool("QuickJumpLetter", quick_jump_letter->getState()); });

	// Enable OSK (On-Screen-Keyboard)
	auto osk_enable = std::make_shared<SwitchComponent>(mWindow);
	osk_enable->setState(Settings::getInstance()->getBool("UseOSK"));
	s->addWithLabel(_("ON-SCREEN KEYBOARD"), osk_enable);
	s->addSaveFunc([osk_enable]
	    { Settings::getInstance()->setBool("UseOSK", osk_enable->getState()); });

#if defined(__x86_64__)
	// Hide EmulationStation Window when running a game ( windows only )
	auto hideWindowScreen = std::make_shared<SwitchComponent>(mWindow);
	hideWindowScreen->setState(Settings::getInstance()->getBool("HideWindow"));
	s->addWithLabel(_("HIDE EMULATIONSTATION WHEN RUNNING A GAME"), hideWindowScreen);
	s->addSaveFunc([hideWindowScreen]
	    { Settings::getInstance()->setBool("HideWindow", hideWindowScreen->getState()); });
#endif

	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::GAMESETTINGS))
	{
		auto retroarchRgui = std::make_shared<OptionListComponent<std::string>>(mWindow, _("RETROARCH MENU DRIVER"), false);
		retroarchRgui->addRange({ { _("AUTO"), "" }, { "rgui", "rgui" }, { "xmb", "xmb" }, { "ozone", "ozone" }, { "glui", "glui" } }, SystemConf::getInstance()->get("global.retroarch.menu_driver"));
		s->addWithLabel(_("RETROARCH MENU DRIVER"), retroarchRgui);
		s->addSaveFunc([retroarchRgui]
		    { SystemConf::getInstance()->set("global.retroarch.menu_driver", retroarchRgui->getSelected()); });
	}

	auto invertJoy = std::make_shared<SwitchComponent>(mWindow);
	invertJoy->setState(Settings::getInstance()->getBool("InvertButtons"));
	s->addWithDescription(_("SWITCH CONFIRM & CANCEL BUTTONS IN EMULATIONSTATION"), _("Switches the South and East buttons' functionality"), invertJoy);
	s->addSaveFunc([s, invertJoy]
	    {
		if (Settings::getInstance()->setBool("InvertButtons", invertJoy->getState()))
		{
			InputConfig::AssignActionButtons();
			s->setVariable("reloadAll", true);
		} });

	auto invertLongPress = std::make_shared<SwitchComponent>(mWindow);
	invertLongPress->setState(Settings::getInstance()->getBool("GameOptionsAtNorth"));
	s->addWithDescription(_("ACCESS GAME OPTIONS WITH NORTH BUTTON"), _("Switches to short-press North for Savestates & long-press South button for Game Options"), invertLongPress);
	s->addSaveFunc([s, invertLongPress]
	    {
		if (Settings::getInstance()->setBool("GameOptionsAtNorth", invertLongPress->getState()))
			s->setVariable("reloadAll", true); });

	auto firstJoystickOnly = std::make_shared<SwitchComponent>(mWindow);
	firstJoystickOnly->setState(Settings::getInstance()->getBool("FirstJoystickOnly"));
	s->addWithLabel(_("CONTROL EMULATIONSTATION WITH FIRST JOYSTICK ONLY"), firstJoystickOnly);
	s->addSaveFunc([firstJoystickOnly]
	    { Settings::getInstance()->setBool("FirstJoystickOnly", firstJoystickOnly->getState()); });

	// Keep default behavior, but make it configurable
	s->addSwitch(_("RIGHT ANALOG STICK CHANGES VOLUME"),
	    _("Move the right stick up/down to raise or lower the audio volume."),
	    "RightStickVolume", true, nullptr);

	{
		auto gun_mt = std::make_shared<SliderComponent>(mWindow, 0.f, 10.f, 0.1f, "%");
		gun_mt->setValue(Settings::getInstance()->getFloat("GunMoveTolerence"));
		s->addWithLabel(_("GUN MOVE TOLERENCE"), gun_mt);
		s->addSaveFunc([gun_mt]
		    { Settings::getInstance()->setFloat("GunMoveTolerence", gun_mt->getValue()); });
	}
}

void GuiMenuPages::addDeveloperOptimizationOptions(GuiSettings* s)
{
	s->addGroup(_("OPTIMIZATIONS"));

	// preload UI
	auto preloadUI = std::make_shared<SwitchComponent>(mWindow);
	preloadUI->setState(Settings::getInstance()->getBool("PreloadUI"));
	s->addWithDescription(_("PRELOAD UI ELEMENTS ON BOOT"), _("Reduces lag when entering gamelists from the system menu, increases boot time"), preloadUI);
	s->addSaveFunc([preloadUI]
	    { Settings::getInstance()->setBool("PreloadUI", preloadUI->getState()); });

	// preload Medias
	auto preloadMedias = std::make_shared<SwitchComponent>(mWindow);
	preloadMedias->setState(Settings::getInstance()->getBool("PreloadMedias"));
	s->addWithDescription(_("PRELOAD METADATA MEDIA ON BOOT"), _("Reduces lag when scrolling through a fully scraped gamelist, increases boot time"), preloadMedias);
	s->addSaveFunc([preloadMedias]
	    { Settings::getInstance()->setBool("PreloadMedias", preloadMedias->getState()); });

	// directory depth to index
	int curDepth = Settings::IndexDirectoryDepth();
	auto dirDepth = std::make_shared<OptionListComponent<int>>(mWindow, _("DIRECTORY DEPTH TO INDEX"), false);
	dirDepth->add(_("UNLIMITED"), 0, curDepth <= 0);
	for (int i = 1; i <= 10; i++)
		dirDepth->add(std::to_string(i), i, curDepth == i);
	if (curDepth > 10)
		dirDepth->add(std::to_string(curDepth), curDepth, true);
	s->addWithDescription(_("DIRECTORY DEPTH TO INDEX"), _("Maximum depth scanned inside each ROM folder, to ignore subfolders with many files."), dirDepth);
	s->addSaveFunc([s, dirDepth]
	    {
		if (Settings::setIndexDirectoryDepth(dirDepth->getSelected()))
			s->setVariable("reloadGames", true); });

	// threaded loading
	auto threadedLoading = std::make_shared<SwitchComponent>(mWindow);
	threadedLoading->setState(Settings::getInstance()->getBool("ThreadedLoading"));
	s->addWithLabel(_("THREADED LOADING"), threadedLoading);
	s->addSaveFunc([threadedLoading]
	    { Settings::getInstance()->setBool("ThreadedLoading", threadedLoading->getState()); });

	// threaded loading
	auto asyncImages = std::make_shared<SwitchComponent>(mWindow);
	asyncImages->setState(Settings::getInstance()->getBool("AsyncImages"));
	s->addWithLabel(_("ASYNC IMAGE LOADING"), asyncImages);
	s->addSaveFunc([asyncImages]
	    { Settings::getInstance()->setBool("AsyncImages", asyncImages->getState()); });

	// optimizeVram
	auto optimizeVram = std::make_shared<SwitchComponent>(mWindow);
	optimizeVram->setState(Settings::getInstance()->getBool("OptimizeVRAM"));
	s->addWithLabel(_("OPTIMIZE IMAGES VRAM USE"), optimizeVram);
	s->addSaveFunc([optimizeVram]
	    { Settings::getInstance()->setBool("OptimizeVRAM", optimizeVram->getState()); });

	// optimizeVideo
	auto optimizeVideo = std::make_shared<SwitchComponent>(mWindow);
	optimizeVideo->setState(Settings::getInstance()->getBool("OptimizeVideo"));
	s->addWithLabel(_("OPTIMIZE VIDEO VRAM USAGE"), optimizeVideo);
	s->addSaveFunc([optimizeVideo]
	    { Settings::getInstance()->setBool("OptimizeVideo", optimizeVideo->getState()); });

	s->addSwitch(_("USE FILESYSTEM CACHE"), "UseFileCache", true, []
	    { Utils::FileSystem::FileSystemCache::reset(); });
}
