#pragma once
#ifndef ES_APP_GUIS_COLLECTIONS_PAGE_HELPERS_H
#define ES_APP_GUIS_COLLECTIONS_PAGE_HELPERS_H

#include "CollectionSystemManager.h"
#include "components/OptionListComponent.h"
#include "es_rust_text.h"

#include <string>
#include <unordered_set>
#include <vector>

// What the lists of the page of the collections ask to Rust
namespace CollectionsPage
{
	bool isUngrouped(EsText name);
	bool isUngrouped(const std::string& name);
	void setUngrouped(EsText name, bool value);
	std::vector<std::string> sortedGroups(const std::unordered_set<std::string>& names);
	void addCustomCollections(OptionListComponent<std::string>& list, const std::map<std::string, CollectionSystemData>& collections, std::vector<std::string>& names,
	    const std::string& editableLabel, const std::string& dynamicLabel);
}   // namespace CollectionsPage

#endif   // ES_APP_GUIS_COLLECTIONS_PAGE_HELPERS_H
