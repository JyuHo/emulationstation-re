#include "GuiControllersSettings.h"
#include "GuiControllersSettingsInternal.h"

#include "ApiSystem.h"
#include "components/OptionListComponent.h"
#include "LocaleES.h"
#include "SystemConf.h"

// The Steam Deck mouse can be used as a regular mouse or converted to a gun.
// The hand option selects which controller drives it.
void GuiControllersSettings::openControllersSpecificSettings_steamdeckgun()
{
	GuiSettings* s = new GuiSettings(mWindow, controllers_settings_label.c_str());

	// Mouse-only mode keeps the trackpad behavior; gun mode enables the pointer.
	std::string baseMode = SystemConf::getInstance()->get("controllers.steamdeckmouse.gun");
	auto mode_choices = std::make_shared<OptionListComponent<std::string>>(mWindow, _("MODE"), false);
	mode_choices->add(_("AUTO"), "auto", baseMode.empty() || baseMode == "auto");
	mode_choices->add(_("MOUSE ONLY"), "0", baseMode == "0");
	mode_choices->add(_("GUN"), "1", baseMode == "1");
	s->addWithLabel(_("MODE"), mode_choices);
	s->addSaveFunc([mode_choices]
	    {
		if (mode_choices->getSelected() != SystemConf::getInstance()->get("controllers.steamdeckmouse.gun"))
		{
			SystemConf::getInstance()->set("controllers.steamdeckmouse.gun", mode_choices->getSelected());
			SystemConf::getInstance()->saveSystemConf();
			ApiSystem::getInstance()->replugControllers_steamdeckguns();
		} });

	// Which controller hand owns the mouse-to-gun conversion.
	std::string baseHand = SystemConf::getInstance()->get("controllers.steamdeckmouse.hand");
	auto hand_choices = std::make_shared<OptionListComponent<std::string>>(mWindow, _("HAND"), false);
	hand_choices->add(_("AUTO"), "auto", baseHand.empty() || baseHand == "auto");
	hand_choices->add(_("LEFT"), "left", baseHand == "left");
	hand_choices->add(_("RIGHT"), "right", baseHand == "right");
	s->addWithLabel(_("HAND"), hand_choices);
	s->addSaveFunc([hand_choices]
	    {
		if (hand_choices->getSelected() != SystemConf::getInstance()->get("controllers.steamdeckmouse.hand"))
		{
			SystemConf::getInstance()->set("controllers.steamdeckmouse.hand", hand_choices->getSelected());
			SystemConf::getInstance()->saveSystemConf();
			ApiSystem::getInstance()->replugControllers_steamdeckguns();
		} });

	mWindow->pushGui(s);
}
