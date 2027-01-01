#pragma once
#ifndef ES_RUST_LAUNCHER_SETTINGS_H
#define ES_RUST_LAUNCHER_SETTINGS_H

// The settings of es-launcher, resolved game > system > global (es-launch/src/launch.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsLauncherSetting
	{
		EsText key;
		EsText value;
	};

	struct EsLauncherSettings
	{
		const EsLauncherSetting* items;
		size_t count;
	};

	struct EsLauncherSettingsLayers
	{
		EsLauncherSettings global;
		EsLauncherSettings system;
		EsLauncherSettings game;
	};

	// The value of key in the game, else in the system, else in the global settings; empty values and "auto"
	// are not set. False when there is none
	bool es_launcher_settings_get(const EsLauncherSettingsLayers* layers, EsText key, void* out, EsAppend append);
	bool es_launcher_settings_bool(const EsLauncherSettingsLayers* layers, EsText key, bool fallback);
	int32_t es_launcher_settings_int(const EsLauncherSettingsLayers* layers, EsText key, int32_t fallback);
	// Every key starting with prefix, without it, resolved like get(), in sorted order
	void es_launcher_settings_prefix(const EsLauncherSettingsLayers* layers, EsText prefix, void* out,
	    void (*add)(void* out, EsText key, EsText value));
}

#endif   // ES_RUST_LAUNCHER_SETTINGS_H
