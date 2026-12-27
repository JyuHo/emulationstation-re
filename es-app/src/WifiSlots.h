#pragma once
#ifndef ES_APP_WIFI_SLOTS_H
#define ES_APP_WIFI_SLOTS_H

#include <string>
#include <vector>

// The Wi-Fi networks of the settings: wifi.ssid and wifi.key for the first one, then wifi2.*, wifi3.*...
namespace WifiSlots
{
	std::vector<std::string> all();   // the ones that have a network, in order
	std::string firstFree();
	std::string keyOf(const std::string& ssid);                                       // the password that was saved
	std::string state();                                                              // changes when a network does
	void compact();                                                                   // numbers them again once one is dropped
	std::string labelOf(const std::string& ssid, const std::string& connectedSsid);   // for the menus
}   // namespace WifiSlots

#endif   // ES_APP_WIFI_SLOTS_H
