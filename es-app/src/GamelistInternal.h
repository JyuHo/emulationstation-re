#pragma once
#ifndef ES_APP_GAMELIST_INTERNAL_H
#define ES_APP_GAMELIST_INTERNAL_H

#include <string>
#include <vector>

class FileData;
class SystemData;

// Directory where the per-game recovery XML files of one system are written.
std::string getGamelistRecoveryPath(SystemData* system);
void clearTemporaryGamelistRecovery(SystemData* system);

// The games and the folders of a system that changed since they were read or saved
std::vector<FileData*> changedFiles(SystemData* system);

#endif   // ES_APP_GAMELIST_INTERNAL_H
