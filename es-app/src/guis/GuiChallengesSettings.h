#pragma once
#ifndef ES_APP_GUIS_GUI_CHALLENGES_SETTINGS_H
#define ES_APP_GUIS_GUI_CHALLENGES_SETTINGS_H

#include "guis/GuiSettings.h"

// The server of the challenges, and who the player is there
class GuiChallengesSettings : public GuiSettings
{
  public:
	explicit GuiChallengesSettings(Window* window);
};

#endif   // ES_APP_GUIS_GUI_CHALLENGES_SETTINGS_H
