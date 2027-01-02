#pragma once
#ifndef ES_APP_GAME_LIST_H
#define ES_APP_GAME_LIST_H

#include <unordered_map>
#include <vector>
#include <string>

class SystemData;
class FileData;

// Loads gamelist.xml data into a SystemData.
void parseGamelist(SystemData* system, std::unordered_map<std::string, FileData*>& fileMap);

// Writes currently loaded metadata for a SystemData to gamelist.xml.
void updateGamelist(SystemData* system);
void cleanupGamelist(SystemData* system);
void packGamelist(SystemData* system);
void resetGamelistUsageData(SystemData* system);

bool saveToGamelistRecovery(FileData* file);
bool removeFromGamelistRecovery(FileData* file);

bool saveToXml(FileData* file, const std::string& fileName, bool fullPaths = false);

bool hasDirtyFile(SystemData* system);

// Null if it has no place in the system: outside of its folder, with an unknown extension, or the BIOS of an arcade machine
FileData* findOrCreateGame(SystemData* system, const std::string& path, std::unordered_map<std::string, FileData*>& fileMap);
// Reads a list that another program sends, and gives its games
std::vector<FileData*> receiveGamelist(SystemData* system, const std::string& list, std::unordered_map<std::string, FileData*>& fileMap);

#endif // ES_APP_GAME_LIST_H
