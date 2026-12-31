#include "guis/GuiMenuInternal.h"

#include "es_rust_network_pages.h"
#include "es_rust_ui_final_guards.h"
#include "utils/RustText.h"

// Shared helpers of the main menu.

namespace GuiMenuInternal
{
	bool isRetroArchEmulator(const std::string& emulator)
	{
		return es_emulator_is_retroarch(Utils::RustText::view(emulator));
	}

	bool isStandaloneBezelEmulator(const std::string& emulator)
	{
		return es_emulator_is_standalone_bezel(Utils::RustText::view(emulator));
	}

	void useWifiNetwork(Window* window, const std::string& ssid, const std::function<void()>& onComplete)
	{
		// the script provisions connman from the saved file
		SystemConf::getInstance()->saveSystemConf();

		if (!ssid.empty() && es_wifi_already_connected(Utils::RustText::view(ssid), Utils::RustText::view(ApiSystem::getInstance()->getConnectedWifiSsid())))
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
