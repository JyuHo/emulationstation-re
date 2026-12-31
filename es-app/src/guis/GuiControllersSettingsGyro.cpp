// The gyroscope calibration of the pads that have motion sensors, in the page of the controllers.
#include "guis/GuiControllersSettings.h"

#include "ControllerMotion.h"
#include "LocaleES.h"
#include "Window.h"
#include "es_rust_ui_more.h"
#include "guis/GuiGyroCalibration.h"
#include "guis/GuiMsgBox.h"

void GuiControllersSettings::addGyro()
{
	addEntry(_("GYROSCOPE CALIBRATION"), false, [window = mWindow]
	    {
		if (!es_controllers_has_gyro(ControllerMotion::getInstance()->getPads().size()))
			window->pushGui(new GuiMsgBox(window, _("NO CONTROLLER WITH A GYROSCOPE DETECTED."), _("OK")));
		else
			window->pushGui(new GuiGyroCalibration(window)); });
}
