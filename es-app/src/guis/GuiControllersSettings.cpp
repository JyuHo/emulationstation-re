#include "guis/GuiControllersSettings.h"

#include "LocaleES.h"
#include "Window.h"

std::string GuiControllersSettings::getControllersSettingsLabel()
{
	return _("CONTROLLER & BLUETOOTH SETTINGS");
}

void GuiControllersSettings::openControllersSettings(Window* window, const std::string& chosen)
{
	window->pushGui(new GuiControllersSettings(window, chosen));
}

GuiControllersSettings::GuiControllersSettings(Window* window, const std::string& chosen)
    : GuiSettings(window, getControllersSettingsLabel())
{
	addGroup(_("SETTINGS"));
	addMapping();
	addGyro();
	addGuns();
	addBluetooth();
	addPart(EsSettingsPart::ControllersDisplay, { .reopen = [this, window](const std::string& key)
	                                                { replaceWith([window, key]
		                                                  { openControllersSettings(window, key); }); },
	                                                .chosen = chosen });
	addPlayers();
}
