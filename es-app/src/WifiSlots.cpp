#include "WifiSlots.h"

#include "LocaleES.h"
#include "SystemConf.h"
#include "es_rust_network_pages.h"
#include "utils/RustTexts.h"

#include <utility>

using Utils::RustText::views;

namespace WifiSlots
{
	static std::string ssidOf(const std::string& slot)
	{
		return SystemConf::getInstance()->get(slot + ".ssid");
	}

	static void set(const std::string& slot, const std::string& ssid, const std::string& key)
	{
		SystemConf::getInstance()->set(slot + ".ssid", ssid);
		SystemConf::getInstance()->set(slot + ".key", key);
	}

	std::vector<std::string> all()
	{
		std::vector<std::string> filled;
		for (const auto& setting : SystemConf::getInstance()->getKeysStartingWith("wifi"))
			if (!SystemConf::getInstance()->get(setting).empty())
				filled.push_back(setting);

		const std::vector<EsText> texts = views(filled);
		std::vector<std::string> slots;
		es_wifi_slots({ texts.data(), texts.size() }, &slots, Utils::RustText::addItem);
		return slots;
	}

	std::string firstFree()
	{
		const auto used = all();
		const std::vector<EsText> texts = views(used);
		std::string slot;
		es_free_wifi_slot({ texts.data(), texts.size() }, &slot, Utils::RustText::append);
		return slot;
	}

	std::string keyOf(const std::string& ssid)
	{
		for (const auto& slot : all())
			if (ssidOf(slot) == ssid)
				return SystemConf::getInstance()->get(slot + ".key");

		return "";
	}

	std::string state()
	{
		std::string state;
		for (const auto& slot : all())
			state += slot + "=" + ssidOf(slot) + "/" + SystemConf::getInstance()->get(slot + ".key") + "\n";

		return state;
	}

	void compact()
	{
		std::vector<std::pair<std::string, std::string>> networks;
		for (const auto& slot : all())
		{
			networks.push_back({ ssidOf(slot), SystemConf::getInstance()->get(slot + ".key") });
			set(slot, "", "");
		}

		for (size_t place = 0; place < networks.size(); ++place)
		{
			std::string slot;
			es_wifi_slot(place, &slot, Utils::RustText::append);
			set(slot, networks[place].first, networks[place].second);
		}
	}

	std::string labelOf(const std::string& ssid, const std::string& connectedSsid)
	{
		return !ssid.empty() && ssid == connectedSsid ? ssid + " (" + _("CONNECTED") + ")" : ssid;
	}
}   // namespace WifiSlots
