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
}

#endif   // ES_RUST_LED_H
