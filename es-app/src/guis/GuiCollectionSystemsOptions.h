#pragma once
#ifndef ES_APP_GUIS_GUI_COLLECTION_SYSTEM_OPTIONS_H
#define ES_APP_GUIS_GUI_COLLECTION_SYSTEM_OPTIONS_H

#include "components/MenuComponent.h"
#include "GuiSettings.h"

template<typename T>
class OptionListComponent;
class SwitchComponent;
class SystemData;

class GuiCollectionSystemsOptions : public GuiSettings
{
public:
	GuiCollectionSystemsOptions(Window* window);
	~GuiCollectionSystemsOptions() override;	

private:
  // The page is built in the same order by initializeMenu; each step below has its own file.
  void initializeMenu();
  void addSystemsDisplayed();
  void addSystemsToMenu();
  void addGroupedSystems();
  void addCollectionCreation();
  void addCollectionOptions();
  void addSaveHandlers();

  void updateSettings(const std::string& newCustomSettings);
  void createCollection(const std::string& inName);
  void createFilterCollection(const std::string& inName, bool editFilters);

  std::shared_ptr<OptionListComponent<std::string>> autoOptionList;
  std::vector<std::string> mAutomaticNames;   // all the ones of this list
  std::shared_ptr<OptionListComponent<std::string>> customOptionList;
};

#endif // ES_APP_GUIS_GUI_COLLECTION_SYSTEM_OPTIONS_H
