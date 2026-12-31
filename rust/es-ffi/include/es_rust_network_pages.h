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
	struct EsWifiHost
	{
		void* context;
		void (*get)(void* context, EsText key, void* out, EsAppend append);
		void (*set)(void* context, EsText key, EsText value);
		void (*keys)(void* context, EsText prefix, void* out, void (*add)(void* out, EsText key));
	};
	void es_wifi_all(const EsWifiHost* host, void* out, EsAppend add);
	void es_wifi_first_free(const EsWifiHost* host, void* out, EsAppend append);
	bool es_wifi_key_of(const EsWifiHost* host, EsText ssid, void* out, EsAppend append);
	void es_wifi_state(const EsWifiHost* host, void* out, EsAppend append);
	void es_wifi_compact(const EsWifiHost* host);
	void es_wifi_label(EsText ssid, EsText connected, EsText connectedLabel, void* out, EsAppend append);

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
	size_t es_wifi_selected_index(int32_t cursor, size_t slotCount);
	// What the pages of the Wi-Fi and Bluetooth show
	EsRowLabel es_wifi_empty_label();
	bool es_wifi_already_connected(EsText ssid, EsText connected);
	void es_bluetooth_device_name(EsText name, bool connected, EsText connectedSuffix, void* out, EsAppend append);
	void es_bluetooth_icon(EsText icon, void* out, EsAppend append);
	EsRowLabel es_bluetooth_empty_label();
	EsRowLabel es_bluetooth_removed_label(bool isDone);
	void es_device_question(EsText textTemplate, EsText name, void* out, EsAppend append);

}

#endif   // ES_RUST_NETWORK_PAGES_H
