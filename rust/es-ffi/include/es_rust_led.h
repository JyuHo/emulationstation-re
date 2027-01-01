#pragma once
#ifndef ES_RUST_LED_H
#define ES_RUST_LED_H

// Part of es_rust.h: the brightness of the lights of the handheld consoles (es-utils/src/led_brightness.rs).

#include "es_rust_text.h"

extern "C"
{
	bool es_led_is_main(EsText light, bool hasRing);       // it tells the brightness of all of them. hasRing: there is "rgb:l1"
	int32_t es_led_percent(int32_t value, int32_t most);   // -1 if it is not known
	int32_t es_led_value(int32_t percent, int32_t most);
	void es_led_color(EsText text, int32_t (*color)[3]);   // of the settings, or white
	void es_led_dim(int32_t (*color)[3], int32_t percent);
	int32_t es_led_channel(EsText light);   // 0 for a red light, 1 for a green one, 2 for a blue one, else -1

	// The models, the drivers and the branches of the lights of ApiSystem
	bool es_led_is_monochrome(EsText name);
	bool es_led_uses_script_colours(EsText name);                                 // the five models whose colours come from the script
	bool es_led_rgb_pair(EsText path);                                            // /rgb:l or /rgb:r in the path of a light
	bool es_led_special(bool ledSetExists, void* out, EsAppend append);           // writes "rg55g1" when the joypad file exists
	uint8_t es_led_fallback(bool foundAddressable, void* out, EsAppend append);   // ApiSystem::LED_TYPE; writes "notfound" if none
	void es_led_clamp_colour(int32_t (*color)[3]);                                // 0..255
	int32_t es_led_monochrome_power(int32_t red, int32_t green, int32_t blue);    // 1 when a component is on
	void es_led_mono_node_paths(EsText suffix, void* out, EsAppend add);          // the nodes of the Ayn Odin monochrome LEDs

	enum EsLedScan : uint8_t
	{
		ES_LED_SCAN_OTHER,
		ES_LED_SCAN_ADDRESSABLE,
		ES_LED_SCAN_RG_VITA_PRO,
		ES_LED_SCAN_CUBEXX,
		ES_LED_SCAN_LEGION_GO_S,
		ES_LED_SCAN_LEGION_GO,
		ES_LED_SCAN_UNIFIED,
		ES_LED_SCAN_MONOCHROME
	};
	typedef bool (*EsLedExists)(void* context, EsText path);
	// Classifies a /sys/class/leds entry; `exists` is only called for a color light, with entry/multi_intensity
	EsLedScan es_led_scan(uint8_t light, EsText entry, void* context, EsLedExists exists, void* name, EsAppend append);

	enum EsLedColourTarget : uint8_t
	{
		ES_LED_COLOUR_NONE,
		ES_LED_COLOUR_SCRIPT,
		ES_LED_COLOUR_MONOCHROME,
		ES_LED_COLOUR_RGB_PAIRS,
		ES_LED_COLOUR_FILE,
		ES_LED_COLOUR_ADDRESSABLE
	};
	EsLedColourTarget es_led_colour_target(uint8_t driver, EsText name);

	enum EsLedReadPlan : uint8_t
	{
		ES_LED_READ_NONE,
		ES_LED_READ_WHITE,
		ES_LED_READ_SETTINGS,
		ES_LED_READ_FILE
	};
	EsLedReadPlan es_led_read_plan(uint8_t driver, EsText name);

	int32_t es_led_setting_percent(EsText setting);   // 100 when it is empty
	int32_t es_led_clamp_percent(int32_t percent);    // 0..100

	enum EsLedBrightnessTarget : uint8_t
	{
		ES_LED_BRIGHTNESS_NONE,
		ES_LED_BRIGHTNESS_RG55G1,
		ES_LED_BRIGHTNESS_CONFIG_COLOURS,
		ES_LED_BRIGHTNESS_RGB_PAIRS,
		ES_LED_BRIGHTNESS_ADDRESSABLE_CHANNELS,
		ES_LED_BRIGHTNESS_FILE
	};
	EsLedBrightnessTarget es_led_brightness_target(EsText name, EsText brightnessPath);

	struct EsLedMainBrightness
	{
		EsText directory;
		EsText brightness;
		EsText maximum;
	};
	// Finds the main light; exists is called on its brightness path then on its max_brightness path
	bool es_led_resolve_brightness(EsTexts directories, bool hasRing, void* context, EsLedExists exists, void* out, void (*set)(void* out, const EsLedMainBrightness* main));
	// Writes the brightness path of a light of the rgb:l/rgb:r pair; false for another light
	bool es_led_rgb_brightness_path(EsText light, void* out, EsAppend append);
	// Gives the brightness files of the addressable lights to the red, green and blue outputs
	void es_led_addressable_files(EsTexts entries, void* red, void* green, void* blue, EsAppend add);
}

#endif   // ES_RUST_LED_H
