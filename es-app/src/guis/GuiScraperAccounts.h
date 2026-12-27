#pragma once
#ifndef ES_APP_GUIS_GUI_SCRAPER_ACCOUNTS_H
#define ES_APP_GUIS_GUI_SCRAPER_ACCOUNTS_H

#include "guis/GuiServiceList.h"

// The accounts of the sites that give the pictures and the texts of the games
class GuiScraperAccounts : public GuiServiceList
{
  public:
	explicit GuiScraperAccounts(Window* window);

	// How many of the sites have an account, for the menu of the services
	static std::string state();
};

#endif   // ES_APP_GUIS_GUI_SCRAPER_ACCOUNTS_H
