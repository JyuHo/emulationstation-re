#pragma once
#ifndef ES_APP_GAMELIST_CHANGES_H
#define ES_APP_GAMELIST_CHANGES_H

#include <pugixml/src/pugixml.hpp>

#include <vector>

class FileData;
class SystemData;

// The files of a system whose metadata changed since its gamelist was read: what was scraped or edited is only in memory
// and in the recovery files until then.
std::vector<FileData*> getChangedFiles(SystemData* system);

// Writes these files again under the <gameList> node, and returns how many of its entries changed.
int updateChangedFiles(pugi::xml_node& root, SystemData* system, const std::vector<FileData*>& changedFiles);

#endif   // ES_APP_GAMELIST_CHANGES_H
