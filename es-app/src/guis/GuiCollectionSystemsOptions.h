#pragma once
#ifndef ES_APP_GUIS_GUI_COLLECTION_SYSTEM_OPTIONS_H
#define ES_APP_GUIS_GUI_COLLECTION_SYSTEM_OPTIONS_H

#include "GuiSettings.h"

#include <memory>
#include <string>
#include <vector>

template <typename T>
class OptionListComponent;

// The page of the collections: the systems and the collections to show, those to create, and how they are sorted. Rust
// gives what is in the lists: rust/es-utils/src/collections_page.rs
class GuiCollectionSystemsOptions : public GuiSettings
{
  public:
	explicit GuiCollectionSystemsOptions(Window* window);

  private:
	using Names = OptionListComponent<std::string>;

	void addSystemsDisplayed();
	void addAutomaticCollections();
	void addCustomCollections();
	void addGroupedSystems();
	void addCollectionCreation();
	void addStartSystem();

	void saveCollections();
	void reload();

	void openCreation(const std::string& title, bool isDynamic);
	void create(const std::string& name, bool isDynamic, bool isTyped);

	std::shared_ptr<Names> mAutomatic, mCustom;
	std::vector<std::string> mAutomaticNames, mCustomNames;   // all the ones of these lists
};

#endif   // ES_APP_GUIS_GUI_COLLECTION_SYSTEM_OPTIONS_H
