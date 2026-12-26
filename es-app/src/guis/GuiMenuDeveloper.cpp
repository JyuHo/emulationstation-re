#include "guis/GuiMenuInternal.h"

// Frontend developer options, kept out of the settings pages for everyone. Rust describes their rows
// (rust/es-utils/src/settings_page/developer.rs), except the tools. A change that needs a restart raises the "reboot"
// variable, and the page shows the notification once, when it closes.

void GuiMenuPages::openDeveloperSettings()
{
	Window* window = mWindow;

	auto s = new GuiSettings(mWindow, _("FRONTEND DEVELOPER OPTIONS").c_str());

	s->addPart(EsSettingsPart::DeveloperVideo);
	addDeveloperTools(s);
	s->addPart(EsSettingsPart::DeveloperDisplay);
	s->addPart(EsSettingsPart::DeveloperInput);
	s->addPart(EsSettingsPart::DeveloperSpeed);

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
