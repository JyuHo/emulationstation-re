#pragma once
#ifndef ES_APP_GUIS_GUI_CONTROLLERS_SETTINGS_H
#define ES_APP_GUIS_GUI_CONTROLLERS_SETTINGS_H

#include "GuiSettings.h"

#include <string>

// The page of the controllers: their buttons, Bluetooth, what ES shows about them, and the one of each player
class GuiControllersSettings : public GuiSettings
{
  public:
	static std::string getControllersSettingsLabel();
	static void openControllersSettings(Window* window, const std::string& chosen = "");

	// "chosen": the key of the row where the cursor is, when the page is made again
	GuiControllersSettings(Window* window, const std::string& chosen = "");

  private:
	void addMapping();
	void addGyro();
	void addGuns();
	void addBluetooth();
	void addPlayers();
};

#endif   // ES_APP_GUIS_GUI_CONTROLLERS_SETTINGS_H
