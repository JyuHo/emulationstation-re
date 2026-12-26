#include "guis/GuiMenuInternal.h"

// Game settings page: tools, BIOS, savestates and per-system access.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::openGamesSettings()
{
	Window* window = mWindow;

	auto s = new GuiSettings(mWindow, _("GAME SETTINGS").c_str());

	s->addGroup(_("TOOLS"));

	// Game List Update
	s->addEntry(_("UPDATE GAMELISTS"), false, [window]
	    { GuiMenu::updateGameLists(window); });

	addGameAchievementsEntry(s);
	addGameBiosSettings(s);
	addGameSavestateSettings(s);
	addGameDefaultSettings(s);
	addGameTranslationSettings(s);

	// Load global custom features
	addFeatures(CustomFeatures::GlobalFeatures, window, s, "global", "", "", "", _("DEFAULT GLOBAL SETTINGS"));

	if (!CustomFeatures::GlobalFeatures.hasGlobalFeature("disableautocontrollers") && SystemData::sSystemVector.any([](auto sys)
	                                                                                      { return !sys->getCompatibleCoreNames(EmulatorFeatures::autocontrollers).empty(); }))
	{
		auto autoControllers = std::make_shared<SwitchComponent>(mWindow);
		autoControllers->setState(SystemConf::getInstance()->get("global.disableautocontrollers") != "1");
		s->addWithLabel(_("AUTOCONFIGURE CONTROLLERS"), autoControllers);
		s->addSaveFunc([autoControllers]
		    { SystemConf::getInstance()->set("global.disableautocontrollers", autoControllers->getState() ? "" : "1"); });
	}

	addGameSystemSettings(s);

	mWindow->pushGui(s);
}

void GuiMenuPages::addGameAchievementsEntry(GuiSettings* s)
{
	if (SystemConf::getInstance()->getBool("global.retroachievements") && !Settings::getInstance()->getBool("RetroachievementsMenuitem") && SystemConf::getInstance()->get("global.retroachievements.username") != "")
	{
		s->addEntry(_("RETROACHIEVEMENTS").c_str(), true, [this]
		    {
			if (!checkNetwork())
				return;

			GuiRetroAchievements::show(mWindow); });
	}
}

void GuiMenuPages::addGameBiosSettings(GuiSettings* s)
{
	s->addPart(EsSettingsPart::Bios, { .open = [this](EsRowAction)
	                                     { openMissingBiosSettings(); } });
}

void GuiMenuPages::addGameSavestateSettings(GuiSettings* s)
{
	s->addPart(EsSettingsPart::Savestates);
}

void GuiMenuPages::addGameSystemSettings(GuiSettings* s)
{
	Window* window = mWindow;

	s->addGroup(_("SYSTEM SETTINGS"));

	// Custom config for systems
	s->addEntry(_("PER SYSTEM ADVANCED CONFIGURATION"), true, [s, window]
	    {
			s->save();
			GuiSettings* configuration = new GuiSettings(window, _("PER SYSTEM ADVANCED CONFIGURATION").c_str());

			// For each activated system
			std::vector<SystemData*> systems = SystemData::sSystemVector;
			for (auto system : systems)
			{
				if (system->isCollection() || !system->isGameSystem())
					continue;

				if (system->hasPlatformId(PlatformIds::PLATFORM_IGNORE))
					continue;

				if (!system->hasFeatures() && !system->hasEmulatorSelection())
					continue;

				configuration->addEntry(system->getFullName(), true, [ system, window] {
					GuiMenu::popSystemConfigurationGui(window, system);
					});
			}

			window->pushGui(configuration); });
}
