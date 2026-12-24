#pragma once

#include <string>

#define LAST_PLAYED_MAX 50

// Puts the systems of the menu in the order of the settings, first without the automatic collections, then with them all
void sortSystems(bool hasAllSystems);

// Name of the bundle system that groups custom collections.
extern std::string myCollectionsName;

std::string getFilteredCollectionPath(const std::string& collectionName);
std::string getCustomCollectionConfigPath(const std::string& collectionName);
std::string getCollectionsFolder();
