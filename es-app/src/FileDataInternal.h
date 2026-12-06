#pragma once

#include "FileData.h"

#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <ctime>

extern std::map<std::string, std::function<BindableProperty(FileData*)>> sFileProperties;
extern std::mutex sRestartLock;
extern FileData* sRestartGame;
extern std::string sRestartFile;
extern time_t sRestartTime;
extern int sRestartSlot;
