#pragma once
#ifndef ES_APP_GUIS_GUI_ONLINE_SETTINGS_H
#define ES_APP_GUIS_GUI_ONLINE_SETTINGS_H

#include "guis/GuiSettings.h"

// Who the player is in ES-ONLINE, and where to find it
class GuiOnlineSettings : public GuiSettings
{
  public:
	explicit GuiOnlineSettings(Window* window);
};

#endif   // ES_APP_GUIS_GUI_ONLINE_SETTINGS_H
