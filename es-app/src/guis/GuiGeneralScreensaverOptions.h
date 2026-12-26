#pragma once
#ifndef ES_APP_GUIS_GUI_GENERAL_SCREENSAVER_OPTIONS_H
#define ES_APP_GUIS_GUI_GENERAL_SCREENSAVER_OPTIONS_H

#include "guis/GuiSettings.h"

class GuiGeneralScreensaverOptions : public GuiSettings
{
  public:
	// "chosen": the key of the row where the cursor is, or else the first one
	GuiGeneralScreensaverOptions(Window* window, const std::string& chosen = "");
};

#endif   // ES_APP_GUIS_GUI_GENERAL_SCREENSAVER_OPTIONS_H
