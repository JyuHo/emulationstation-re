#pragma once
#ifndef ES_APP_GUIS_GUI_SERVICE_LIST_H
#define ES_APP_GUIS_GUI_SERVICE_LIST_H

#include "guis/GuiSettings.h"

#include <functional>
#include <string>
#include <vector>

// A menu of accounts: each row says how one of them is set now, and opens the page that changes it
class GuiServiceList : public GuiSettings
{
  public:
	GuiServiceList(Window* window, const std::string& title);

	// A page was closed: what it changed is shown
	void topWindow(bool isTop) override;

  protected:
	struct Service
	{
		std::string name;
		std::string icon;
		std::function<std::string()> state;
		std::function<void()> open;
	};

	void addService(const Service& service);

  private:
	void addServiceRow(const Service& service, bool isChosen);

	std::vector<Service> mServices;
};

#endif   // ES_APP_GUIS_GUI_SERVICE_LIST_H
