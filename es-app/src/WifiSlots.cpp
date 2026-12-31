#include "WifiSlots.h"

#include "LocaleES.h"
#include "SystemConf.h"
#include "es_rust_network_pages.h"
#include "utils/RustTexts.h"

using Utils::RustText::addItem;
using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace WifiSlots
{
	namespace
	{
		void get(void*, EsText key, void* out, EsAppend append) noexcept
		{
			const std::string value = SystemConf::getInstance()->get(text(key));
			append(out, view(value).data, value.size());
		}

		void set(void*, EsText key, EsText value) noexcept
		{
			SystemConf::getInstance()->set(text(key), text(value));
		}

		void keys(void*, EsText prefix, void* out, void (*add)(void* out, EsText key)) noexcept
		{
			for (const std::string& key : SystemConf::getInstance()->getKeysStartingWith(text(prefix)))
				add(out, view(key));
		}

		const EsWifiHost& host()
		{
			static const EsWifiHost instance = { nullptr, get, set, keys };
			return instance;
		}
	}   // namespace

	std::vector<std::string> all()
	{
		std::vector<std::string> slots;
		es_wifi_all(&host(), &slots, addItem);
		return slots;
	}

	std::string firstFree()
	{
		std::string slot;
		es_wifi_first_free(&host(), &slot, append);
		return slot;
	}

	std::string keyOf(const std::string& ssid)
	{
		std::string key;
		if (es_wifi_key_of(&host(), view(ssid), &key, append))
			return key;
		return "";
	}

	std::string state()
	{
		std::string state;
		es_wifi_state(&host(), &state, append);
		return state;
	}

	void compact()
	{
		es_wifi_compact(&host());
	}

	std::string labelOf(const std::string& ssid, const std::string& connectedSsid)
	{
		const std::string connected = _("CONNECTED");
		std::string label;
		es_wifi_label(view(ssid), view(connectedSsid), view(connected), &label, append);
		return label;
	}
}   // namespace WifiSlots
