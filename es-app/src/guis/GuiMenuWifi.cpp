#include "guis/GuiMenuInternal.h"

using namespace GuiMenuInternal;

// Wi-Fi network list and per-network editor.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

// Provides a complete list of ISO 3166-1 alpha-2 country codes.
void GuiMenuPages::openWifiSettings(Window* win, const std::string& title, const std::string& data, const std::function<void(std::string)>& onsave)
{
	win->pushGui(new GuiWifi(win, title, data, onsave));
}

void GuiMenuPages::openWifiNetworks(int cursorIndex)
{
	auto s = new GuiSettings(mWindow, _("WI-FI NETWORKS"));

	auto reopen = [this, s]
	{
		int index = s->getMenu().getCursorIndex();
		delete s;
		openWifiNetworks(index);
	};

	const std::string connectedSsid = ApiSystem::getInstance()->getConnectedWifiSsid();
	const auto slots = getWifiSlots();
	const int selectedIndex = std::max(0, std::min(cursorIndex, static_cast<int>(slots.size())));

	int index = 0;
	for (const auto& slot : slots)
	{
		const std::string ssid = SystemConf::getInstance()->get(slot + ".ssid");
		const std::string label = !connectedSsid.empty() && ssid == connectedSsid
		    ? ssid + " (" + _("CONNECTED") + ")"
		    : ssid;

		s->getMenu().addEntry(label, true, [this, slot, reopen]
		    { openWifiNetwork(slot, reopen); }, "", index++ == selectedIndex);
	}

	s->getMenu().addEntry(_("ADD A WI-FI NETWORK"), true, [this, reopen]
	    { openWifiNetwork(getFreeWifiSlot(), reopen); }, "", index == selectedIndex);

	mWindow->pushGui(s);
}

void GuiMenuPages::openWifiNetwork(const std::string& slot, const std::function<void()>& onClose)
{
	Window* window = mWindow;
	std::string ssid = SystemConf::getInstance()->get(slot + ".ssid");

	auto s = new GuiSettings(mWindow, ssid.empty() ? _("ADD A WI-FI NETWORK") : ssid, std::string("-----"));

	s->addInputTextConfigRow(_("WI-FI SSID"), slot + ".ssid", false, false, &openWifiSettings);
	s->addInputTextConfigRow(_("WI-FI KEY"), slot + ".key", true);

	if (!ssid.empty())
	{
		s->getMenu().addButton(_("USE"), "use", [window, slot]
		    { useWifiNetwork(window, SystemConf::getInstance()->get(slot + ".ssid")); });

		s->getMenu().addButton(_("FORGET"), "forget", [window, slot, ssid, s]
		    { window->pushGui(new GuiMsgBox(window, Utils::String::format(_("ARE YOU SURE YOU WANT TO FORGET '%s' ?").c_str(), ssid.c_str()), _("YES"), [slot, s]
			      {
					SystemConf::getInstance()->set(slot + ".ssid", "");
					SystemConf::getInstance()->set(slot + ".key", "");
					s->close(); }, _("NO"), nullptr)); });
	}

	s->getMenu().addButton(_("BACK"), _("go back"), [s]
	    { s->close(); });

	// a network without an SSID is dropped
	s->addSaveFunc([slot]
	    {
		if (SystemConf::getInstance()->get(slot + ".ssid").empty())
		{
			SystemConf::getInstance()->set(slot + ".key", "");
			compactWifiSlots();
		} });

	// a new network is tried straight away, like the primary one
	bool isNew = ssid.empty();
	s->onFinalize([window, slot, isNew, onClose]
	    {
		const std::string newSsid = SystemConf::getInstance()->get(slot + ".ssid");
		if (isNew && !newSsid.empty())
			useWifiNetwork(window, newSsid, onClose);
		else
			onClose(); });

	mWindow->pushGui(s);
}
