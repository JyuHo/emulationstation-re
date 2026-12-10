#include "guis/GuiMenuInternal.h"

// Shared helpers of the main menu.

namespace GuiMenuInternal
{
	bool isRetroArchEmulator(const std::string& emulator)
	{
		return emulator == "libretro" || emulator == "retroarch";
	}

	bool isStandaloneBezelEmulator(const std::string& emulator)
	{
		return emulator == "pcsx2" || emulator == "dolphin" || emulator == "duckstation";
	}

	// other networks are wifi2.ssid/wifi2.key, wifi3.*, ... in batocera.conf
	std::vector<std::string> getOtherWifiSlots()
	{
		std::vector<std::string> slots;

		for (auto& key : SystemConf::getInstance()->getKeysStartingWith("wifi"))
		{
			if (!Utils::String::endsWith(key, ".ssid"))
				continue;

			std::string number = key.substr(4, key.size() - 9);
			if (!number.empty() && std::all_of(number.cbegin(), number.cend(), ::isdigit) && !SystemConf::getInstance()->get(key).empty())
				slots.push_back(key.substr(0, key.size() - 5));
		}

		// numeric order
		std::sort(slots.begin(), slots.end(), [](const std::string& a, const std::string& b)
		    { return a.size() != b.size() ? a.size() < b.size() : a < b; });
		return slots;
	}

	std::string getOtherWifiNetworksState()
	{
		std::string state;
		for (auto& slot : getOtherWifiSlots())
			state += slot + "=" + SystemConf::getInstance()->get(slot + ".ssid") + "/" + SystemConf::getInstance()->get(slot + ".key") + "\n";

		return state;
	}

	// the primary wifi.ssid first, then wifi2, wifi3, ...
	std::vector<std::string> getWifiSlots()
	{
		std::vector<std::string> slots = getOtherWifiSlots();
		if (!SystemConf::getInstance()->get("wifi.ssid").empty())
			slots.insert(slots.begin(), "wifi");

		return slots;
	}

	std::string getFreeWifiSlot()
	{
		if (SystemConf::getInstance()->get("wifi.ssid").empty())
			return "wifi";

		for (int i = 2;; i++)
		{
			std::string slot = "wifi" + std::to_string(i);
			if (SystemConf::getInstance()->get(slot + ".ssid").empty())
				return slot;
		}
	}

	// renumber to wifi, wifi2, ... once a network is dropped
	void compactWifiSlots()
	{
		std::vector<std::pair<std::string, std::string>> networks;
		for (auto& slot : getWifiSlots())
		{
			networks.push_back({ SystemConf::getInstance()->get(slot + ".ssid"), SystemConf::getInstance()->get(slot + ".key") });
			SystemConf::getInstance()->set(slot + ".ssid", "");
			SystemConf::getInstance()->set(slot + ".key", "");
		}

		int i = 1;
		for (auto& network : networks)
		{
			std::string slot = i == 1 ? "wifi" : "wifi" + std::to_string(i);
			SystemConf::getInstance()->set(slot + ".ssid", network.first);
			SystemConf::getInstance()->set(slot + ".key", network.second);
			i++;
		}
	}

	void useWifiNetwork(Window* window, const std::string& ssid, const std::function<void()>& onComplete)
	{
		// the script provisions connman from the saved file
		SystemConf::getInstance()->saveSystemConf();

		if (!ssid.empty() && ssid == ApiSystem::getInstance()->getConnectedWifiSsid())
		{
			if (onComplete)
				onComplete();

			window->pushGui(new GuiMsgBox(window, _("ALREADY CONNECTED")));
			return;
		}

		window->pushGui(new GuiLoading<bool>(window, _("PLEASE WAIT"), [ssid](auto gui)
		    { return ApiSystem::getInstance()->connectWifi(ssid); }, [window, ssid, onComplete](bool connected)
		    {
			if (onComplete)
				onComplete();

			window->pushGui(new GuiMsgBox(window, connected ? _("CONNECTED") : Utils::String::format(_("UNABLE TO CONNECT TO '%s'").c_str(), ssid.c_str()))); }));
	}
}   // namespace GuiMenuInternal
