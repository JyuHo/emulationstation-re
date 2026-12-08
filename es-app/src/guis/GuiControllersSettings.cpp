#include "GuiControllersSettings.h"
#include "GuiControllersSettingsInternal.h"

std::string GuiControllersSettings::getControllersSettingsLabel()
{
	return controllers_settings_label;
}

void GuiControllersSettings::openControllersSettings(Window* wnd, int autoSel)
{
	wnd->pushGui(new GuiControllersSettings(wnd, autoSel));
}

GuiControllersSettings::GuiControllersSettings(Window* wnd, int autoSel) : GuiSettings(wnd, controllers_settings_label.c_str())
{
	// The constructor only schedules the three independent sections; each one
	// adds its own group to the settings page.
	setupMenuEntries();
	setupDisplayOptions(autoSel);
	setupPlayerSave(setupPlayerAssignments());
}

void GuiControllersSettings::clearLoadedInput()
{
	for (int i = 0; i < (int)mLoadedInput.size(); i++)
		delete mLoadedInput[i];

	mLoadedInput.clear();
}

GuiControllersSettings::~GuiControllersSettings()
{
	clearLoadedInput();
}
