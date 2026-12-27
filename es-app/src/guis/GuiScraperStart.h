#pragma once
#ifndef ES_APP_GUIS_GUI_SCRAPER_START_H
#define ES_APP_GUIS_GUI_SCRAPER_START_H

#include "GuiSettings.h"
#include "scrapers/Scraper.h"

class IGuiLoadingHandler;
class FileData;
template<typename T>
class OptionListComponent;
class SwitchComponent;
class SystemData;

enum class EsScraperList : uint8_t;

//The starting point for a multi-game scrape.
//Allows the user to set various parameters (to set filters, to set which systems to scrape, to enable manual mode).
//Generates a list of "searches" that will be carried out by GuiScraperLog.
class GuiScraperStart : public GuiSettings
{
public:
	GuiScraperStart(Window* window);

	bool input(InputConfig* config, Input input) override;

	std::vector<HelpPrompt> getHelpPrompts() override;

private:	
	void pressedStart();
	void start();
	
	void loadActivePage();

	void loadScrapPage();
	void loadSettingsPage();

	std::shared_ptr<OptionListComponent<size_t>> addFilter(EsScraperList list, const std::string& label, int kept);
	std::shared_ptr<OptionListComponent<std::string>> addSourceRow(EsScraperList list, uint32_t medias, const std::string& label, const std::string& setting);
	void addIncludedScrapers();

	std::queue<ScraperSearchParams> getSearches(const std::vector<SystemData*>& systems, IGuiLoadingHandler* handler);

	std::shared_ptr<OptionListComponent<size_t>> mDateFilters;
	std::shared_ptr<OptionListComponent<size_t>> mFilters;
	std::shared_ptr<OptionListComponent<SystemData*>> mSystems;
};

#endif // ES_APP_GUIS_GUI_SCRAPER_START_H
