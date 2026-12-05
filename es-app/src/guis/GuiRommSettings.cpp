#include "guis/GuiRommSettings.h"
#include "romm/RommConfig.h"

#include "components/SwitchComponent.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "Window.h"

using namespace Romm;

GuiRommSettings::GuiRommSettings(Window* window) : GuiSettings(window, _("ROMM").c_str())
{
	RommConfig config = RommConfig::load();
	mWasEnabled = config.enabled;
	mNeedsMenuReload = false;

	// Each section adds its own group, in the order the settings are presented.
	setupIntegration();
	setupServer();
	setupAccount();
	setupLibrary();
	setupSettings();
	setupFinalize();
}

void GuiRommSettings::open(Window* window)
{
	window->pushGui(new GuiRommSettings(window));
}

RommConfig GuiRommSettings::currentConfig()
{
	RommConfig config = RommConfig::load();

	// Values being edited are not saved before the screen closes.
	config.url = SystemConf::getInstance()->get(CONF_URL);
	if (mEnabled != nullptr)
		config.enabled = mEnabled->getState();
	if (mInsecure != nullptr)
		config.allowSelfSigned = mInsecure->getState();

	return config;
}

void GuiRommSettings::reopen()
{
	Window* window = mWindow;
	close();
	window->pushGui(new GuiRommSettings(window));
}
