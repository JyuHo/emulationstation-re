#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
#include "Settings.h"
#include "Log.h"
#include "HttpReq.h"
#include "AudioManager.h"
#include "VolumeControl.h"
#include "InputManager.h"
#include "EmulationStation.h"
#include "SystemConf.h"
#include "Sound.h"
#include "utils/Platform.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ThreadPool.h"
#include "RetroAchievements.h"
#include "utils/ZipFile.h"
#include "Paths.h"
#include "utils/VectorEx.h"
#include "LocaleES.h"

#include <stdlib.h>
#include <sstream>
#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <algorithm>
#include <fstream>
#include <SDL3/SDL.h>
#include <pugixml/src/pugixml.hpp>
#include <rapidjson/rapidjson.h>
#include <rapidjson/pointer.h>

#include <sys/statvfs.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <arpa/inet.h>

/*
#include "ApiSystemScripts.h"
*/

std::vector<std::string> ApiSystem::getEjectableDrives()
{
	return executeEnumerationScript("batocera-storage-manager list_ejectable");
}

bool ApiSystem::ejectDrive(const std::string& mountPath)
{
	std::string cmd = "batocera-storage-manager eject \"" + mountPath + "\"";
	return executeScript(cmd);
}

bool ApiSystem::mergeDrive(const std::string& mountPath)
{
	std::string cmd = "batocera-storage-manager merge \"" + mountPath + "\"";
	return executeScript(cmd);
}

bool ApiSystem::prepareDrive(const std::string& device, const std::string& fsType)
{
	std::string cmd = "batocera-storage-manager format \"" + device + "\" \"" + fsType + "\"";
	return executeScript(cmd);
}

bool ApiSystem::ignoreDevicePermanently(const std::string& deviceId)
{
	std::string cmd = "batocera-storage-manager ignore \"" + deviceId + "\"";
	return executeScript(cmd);
}

bool ApiSystem::nfc_is_available()
{
	return Utils::FileSystem::exists("/var/run/batocera-nfc.running");
}

bool ApiSystem::nfc_write(const std::string& game)
{
	std::string cmd = "batocera-nfc --write \"" + game + "\"";
	return executeScript(cmd);
}
