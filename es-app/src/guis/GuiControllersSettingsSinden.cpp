#include "GuiControllersSettings.h"
#include "GuiControllersSettingsInternal.h"

#include "ApiSystem.h"
#include "components/OptionListComponent.h"
#include "LocaleES.h"
#include "SystemConf.h"

// Sinden light guns expose border size, mode and color. Each option is stored
// in the system configuration and takes effect on the next game launch.
void GuiControllersSettings::openControllersSpecificSettings_sindengun()
{
	GuiSettings* s = new GuiSettings(mWindow, controllers_settings_label.c_str());

	// Border size around the light gun image.
	std::string selectedBordersSize = SystemConf::getInstance()->get("controllers.guns.borderssize");
	auto borderssize_set = std::make_shared<OptionListComponent<std::string>>(mWindow, _("BORDER SIZE"), false);
	borderssize_set->add(_("AUTO"), "", "" == selectedBordersSize);
	borderssize_set->add(_("THIN"), "THIN", "THIN" == selectedBordersSize);
	borderssize_set->add(_("MEDIUM"), "MEDIUM", "MEDIUM" == selectedBordersSize);
	borderssize_set->add(_("BIG"), "BIG", "BIG" == selectedBordersSize);
	s->addOptionList(_("BORDER SIZE"), { { _("AUTO"), "auto" }, { _("THIN"), "thin" }, { _("MEDIUM"), "medium" }, { _("BIG"), "big" } }, "controllers.guns.borderssize", false);

	// Whether the border is drawn around the whole screen or only in game.
	std::string selectedBordersMode = SystemConf::getInstance()->get("controllers.guns.bordersmode");
	auto bordersmode_set = std::make_shared<OptionListComponent<std::string>>(mWindow, _("BORDER MODE"), false);
	bordersmode_set->add(_("AUTO"), "", "" == selectedBordersMode);
	bordersmode_set->add(_("NORMAL"), "NORMAL", "NORMAL" == selectedBordersMode);
	bordersmode_set->add(_("IN GAME ONLY"), "INGAMEONLY", "INGAMEONLY" == selectedBordersMode);
	bordersmode_set->add(_("HIDDEN"), "HIDDEN", "HIDDEN" == selectedBordersMode);
	s->addOptionList(_("BORDER MODE"), { { _("AUTO"), "auto" }, { _("NORMAL"), "normal" }, { _("IN GAME ONLY"), "gameonly" }, { _("HIDDEN"), "hidden" } }, "controllers.guns.bordersmode", false);

	// Border color, or the automatic color chosen by the system.
	std::string selectedBordersColor = SystemConf::getInstance()->get("controllers.guns.borderscolor");
	auto borderscolor_set = std::make_shared<OptionListComponent<std::string>>(mWindow, _("BORDER COLOR"), false);
	borderscolor_set->add(_("AUTO"), "", "" == selectedBordersColor);
	borderscolor_set->add(_("WHITE"), "WHITE", "white" == selectedBordersColor);
	borderscolor_set->add(_("RED"), "RED", "red" == selectedBordersColor);
	borderscolor_set->add(_("GREEN"), "GREEN", "green" == selectedBordersColor);
	borderscolor_set->add(_("BLUE"), "BLUE", "blue" == selectedBordersColor);
	s->addOptionList(_("BORDER COLOR"), { { _("AUTO"), "auto" }, { _("WHITE"), "white" }, { _("RED"), "red" }, { _("GREEN"), "green" }, { _("BLUE"), "blue" } }, "controllers.guns.borderscolor", false);

	mWindow->pushGui(s);
}
