#include "guis/GuiOnline.h"

#include "InputConfig.h"
#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiOnlineServices.h"

// The shortcut from the home of ES-ONLINE to the settings
void GuiOnline::openSettings()
{
	mWindow->pushGui(new GuiOnlineServices(mWindow));
}

bool GuiOnline::press(InputConfig* config, Input input)
{
	if (!GuiOnlineServices::isAllowed() || !config->isMappedTo("y", input))
		return false;
	openSettings();
	return true;
}

// The settings can change the player too
void GuiOnline::topWindow(bool isTop)
{
	OnlinePage::topWindow(isTop);
	if (isTop)
		readProfile();
}

std::vector<HelpPrompt> GuiOnline::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = OnlinePage::getHelpPrompts();
	if (GuiOnlineServices::isAllowed())
		prompts.emplace_back("y", _("SETTINGS"), [this]
		    { openSettings(); });
	return prompts;
}
