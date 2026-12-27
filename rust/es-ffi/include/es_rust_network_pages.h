#pragma once
#ifndef ES_RUST_NETWORK_PAGES_H
#define ES_RUST_NETWORK_PAGES_H

// Part of es_rust.h: the pages of the Wi-Fi and Bluetooth (es-utils/src/network_pages.rs).

#include "es_rust_settings_page.h"

extern "C"
{
	// The networks are in the settings "wifi", "wifi2", "wifi3"...
	void es_wifi_slot(size_t place, void* out, EsAppend append);
	void es_wifi_slots(EsTexts settings, void* out, EsAppend add);   // of the settings that have a network
	void es_free_wifi_slot(EsTexts used, void* out, EsAppend append);

	enum class EsDeviceAction : uint8_t
	{
		Connect,
		Disconnect,
		Forget,
	};
	struct EsDeviceChoice
	{
		EsDeviceAction action;
		EsRowLabel button;
		EsRowLabel question;   // with %s for the name of the device
	};
	struct EsDeviceChoices
	{
		EsDeviceChoice choices[2];
	};
	EsDeviceChoices es_device_choices(bool isConnected);
}

#endif   // ES_RUST_NETWORK_PAGES_H
