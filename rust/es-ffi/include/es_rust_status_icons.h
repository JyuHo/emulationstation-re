#pragma once
#ifndef ES_RUST_STATUS_ICONS_H
#define ES_RUST_STATUS_ICONS_H

// Part of es_rust.h: the battery and network icons of the status bar (es-utils/src/status_icons.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsBatteryInfo
	{
		bool hasBattery;
		int32_t level;
		bool isCharging;
	};
	typedef EsBatteryInfo (*EsQueryBattery)(void);

	// The battery icon of the status bar: one of six pictures
	struct EsBatteryIcon;
	EsBatteryIcon* es_battery_icon_new(void);
	void es_battery_icon_free(EsBatteryIcon* icon);
	void es_battery_icon_set_battery(EsBatteryIcon* icon, EsBatteryInfo info);
	void es_battery_icon_set_path(EsBatteryIcon* icon, uint8_t which, EsText path);   // incharge, full, 75, 50, 25, empty
	struct EsBatteryIconUpdate
	{
		bool updated;   // the icon did something; false when it was not dirty
		bool visible;
		bool setsPicture;   // call setImage with the picture, even if it is empty
	};
	void es_battery_icon_update(EsBatteryIcon* icon, EsText showBattery, EsQueryBattery query, EsBatteryIconUpdate* out, void* textOut, EsAppend append);

	// The battery percentage written as text
	struct EsBatteryText;
	EsBatteryText* es_battery_text_new(void);
	void es_battery_text_free(EsBatteryText* text);
	void es_battery_text_set_battery(EsBatteryText* text, EsBatteryInfo info);
	struct EsBatteryTextUpdate
	{
		bool updated;
		bool visible;
	};
	void es_battery_text_update(EsBatteryText* text, EsText showBattery, EsQueryBattery query, EsBatteryTextUpdate* out, void* textOut, EsAppend append);

	// The network or airplane mode icon
	struct EsNetworkIcon;
	EsNetworkIcon* es_network_icon_new(void);
	void es_network_icon_free(EsNetworkIcon* icon);
	void es_network_icon_set_state(EsNetworkIcon* icon, bool connected, bool planeMode);
	void es_network_icon_set_network_path(EsNetworkIcon* icon, EsText path);
	void es_network_icon_set_planemode_path(EsNetworkIcon* icon, EsText path);
	struct EsNetworkIconUpdate
	{
		bool updated;
		bool visible;   // setImage is called when visible, with the picture
	};
	void es_network_icon_update(EsNetworkIcon* icon, bool showNetwork, EsNetworkIconUpdate* out, void* textOut, EsAppend append);
}

#endif   // ES_RUST_STATUS_ICONS_H
