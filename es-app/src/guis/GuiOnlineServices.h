#pragma once
#ifndef ES_APP_GUIS_GUI_ONLINE_SERVICES_H
#define ES_APP_GUIS_GUI_ONLINE_SERVICES_H

#include "guis/GuiServiceList.h"

#include <string>

// Every account and every server that ES uses, in one place
class GuiOnlineServices : public GuiServiceList
{
  public:
	explicit GuiOnlineServices(Window* window);

	// A player who cannot change the settings (kid, kiosk) does not see them
	static bool isAllowed();

	// The cloud of ES, or nothing when the theme has no icon for the other rows
	static std::string icon();

  private:
	void addServices();
};

#endif   // ES_APP_GUIS_GUI_ONLINE_SERVICES_H
