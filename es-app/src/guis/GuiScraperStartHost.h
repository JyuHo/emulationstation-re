#pragma once
#ifndef ES_APP_GUIS_GUI_SCRAPER_START_HOST_H
#define ES_APP_GUIS_GUI_SCRAPER_START_HOST_H

#include <string>

class Scraper;
class SystemData;

// The system whose games the scrape page starts with.
std::string scraperCurrentSystem();

// Whether a system is offered on the scrape page.
bool scraperSystemScrapable(Scraper* scraper, SystemData* system);

#endif   // ES_APP_GUIS_GUI_SCRAPER_START_HOST_H
