#include "GuiControllersSettings.h"
#include "GuiControllersSettingsInternal.h"

#include "ApiSystem.h"
#include "components/OptionListComponent.h"
#include "LocaleES.h"
#include "SystemConf.h"

void GuiControllersSettings::openControllersSpecificSettings_wiigun()
{
	GuiSettings* s = new GuiSettings(mWindow, controllers_settings_label.c_str());

	std::string baseMode = SystemConf::getInstance()->get("controllers.wiimote.mode");
	auto wiimode_choices = std::make_shared<OptionListComponent<std::string>>(mWindow, _("MODE"), false);
	wiimode_choices->add(_("AUTO"), "auto", baseMode.empty() || baseMode == "auto");
	wiimode_choices->add(_("GUN"), "gun", baseMode == "gun");
	wiimode_choices->add(_("JOYSTICK"), "joystick", baseMode == "joystick");
	s->addWithLabel(_("MODE"), wiimode_choices);
	s->addSaveFunc([wiimode_choices]
	    {
		if (wiimode_choices->getSelected() != SystemConf::getInstance()->get("controllers.wiimote.mode"))
		{
			SystemConf::getInstance()->set("controllers.wiimote.mode", wiimode_choices->getSelected());
			SystemConf::getInstance()->saveSystemConf();
			ApiSystem::getInstance()->replugControllers_wiimotes();
		} });

	mWindow->pushGui(s);
}
