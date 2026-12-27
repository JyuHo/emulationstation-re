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
#include "WifiSlots.h"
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

#include <sys/statvfs.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <arpa/inet.h>

/*
#include "ApiSystemScripts.h"
*/

// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool ApiSystem::enableWifi(std::string ssid, std::string key, std::string /*country*/)
{
	// The regulatory domain is the distribution's business (wireless-regdb, cfg80211)
	if (!SystemServices::Wifi::setEnabled(true))
		return false;

	return ssid.empty() || SystemServices::Wifi::connect(ssid, key);
}

bool ApiSystem::configureWifi()
{
	// NetworkManager keeps its own profiles: make sure the primary network is the one in use
	const std::string ssid = SystemConf::getInstance()->get("wifi.ssid");
	if (ssid.empty() || ssid == SystemServices::Wifi::connectedSsid())
		return true;

	return SystemServices::Wifi::connect(ssid, SystemConf::getInstance()->get("wifi.key"));
}

bool ApiSystem::connectWifi(const std::string& ssid)
{
	return SystemServices::Wifi::connect(ssid, WifiSlots::keyOf(ssid));
}

bool ApiSystem::disableWifi()
{
	return SystemServices::Wifi::setEnabled(false);
}

std::string ApiSystem::getIpAddress()
{
	LOG(LogDebug) << "ApiSystem::getIpAddress";

	std::string result = Utils::Platform::queryIPAddress();   // platform.h
	if (result.empty())
		return "NOT CONNECTED";

	return result;
}

bool ApiSystem::enableBluetooth()
{
	return SystemServices::Bluetooth::setPowered(true);
}

bool ApiSystem::disableBluetooth()
{
	return SystemServices::Bluetooth::setPowered(false);
}

bool ApiSystem::connectBluetoothDevice(const std::string& deviceName)
{
	return SystemServices::Bluetooth::connect(deviceName);
}

bool ApiSystem::disconnectBluetoothDevice(const std::string& deviceName)
{
	return SystemServices::Bluetooth::disconnect(deviceName);
}

bool ApiSystem::removeBluetoothDevice(const std::string& deviceName)
{
	return SystemServices::Bluetooth::remove(deviceName);
}

bool ApiSystem::scanNewBluetooth(const std::function<void(const std::string)>& func)
{
	return SystemServices::Bluetooth::pairInputDevices([func](const std::string& info)
	    { if (func) func(info); });
}

bool ApiSystem::forgetBluetoothControllers()
{
	bool ok = true;
	for (const auto& device : SystemServices::Bluetooth::pairedDevices())
		ok &= SystemServices::Bluetooth::remove(device.address);
	return ok;
}

std::vector<std::string> ApiSystem::getWifiNetworks(bool scan)
{
	return SystemServices::Wifi::networks(scan);
}

std::string ApiSystem::getConnectedWifiSsid()
{
	return SystemServices::Wifi::connectedSsid();
}
