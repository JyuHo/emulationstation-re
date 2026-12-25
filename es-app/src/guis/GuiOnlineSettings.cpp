#include "guis/GuiOnlineSettings.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiOnlineProfile.h"

GuiOnlineSettings::GuiOnlineSettings(Window* window)
    : GuiSettings(window, "ES-ONLINE")
{
	addEntry(_("PROFILE"), true, [window]
	    { window->pushGui(new GuiOnlineProfile(window, [] {})); });
	addSwitch(_("SHOW ES-ONLINE IN MAIN MENU"), "OnlineMenuitem", true);
}
