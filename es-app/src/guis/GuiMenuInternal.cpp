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
