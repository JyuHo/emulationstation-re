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

	// An icon that ES has (the cloud, "iconOnline"), or nothing when the theme has no icon for the other rows
	static std::string icon(const std::string& name = "iconCloud");

  private:
	void addServices();
};

#endif   // ES_APP_GUIS_GUI_ONLINE_SERVICES_H
