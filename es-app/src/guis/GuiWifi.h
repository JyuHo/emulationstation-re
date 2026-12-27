#pragma once
#ifndef ES_APP_GUIS_GUI_WIFI_H
#define ES_APP_GUIS_GUI_WIFI_H

#include "components/MenuComponent.h"

#include <functional>
#include <string>
#include <vector>

// Gives the name of a Wi-Fi network: one that was found, or one that is typed
class GuiWifi : public MenuComponent
{
  public:
	GuiWifi(Window* window, const std::string& title, const std::string& ssid, const std::function<void(std::string)>& onSave);
	~GuiWifi() override;

	bool input(InputConfig* config, Input input) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

  private:
	void load(const std::vector<std::string>& ssids);
	void center();
	void search();
	void type();
	void save(const std::string& ssid);

	std::string mTitle;
	std::string mSsid;
	std::function<void(std::string)> mOnSave;
};

#endif   // ES_APP_GUIS_GUI_WIFI_H
