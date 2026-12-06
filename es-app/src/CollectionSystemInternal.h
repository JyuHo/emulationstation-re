#pragma once

#include <string>

#define LAST_PLAYED_MAX 50

class SystemData;
bool systemByAlphaSort(SystemData* sys1, SystemData* sys2);
bool systemByManufacurerSort(SystemData* sys1, SystemData* sys2);
bool systemBySubgroupSort(SystemData* sys1, SystemData* sys2);
bool systemByReleaseDate(SystemData* sys1, SystemData* sys2);
bool systemByHardwareSort(SystemData* sys1, SystemData* sys2);
bool systemByHardwareYearSort(SystemData* sys1, SystemData* sys2);

// Name of the bundle system that groups custom collections.
extern std::string myCollectionsName;

std::string getFilteredCollectionPath(const std::string& collectionName);
std::string getCustomCollectionConfigPath(const std::string& collectionName);
std::string getCollectionsFolder();
