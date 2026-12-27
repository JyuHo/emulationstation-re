#pragma once
#ifndef ES_APP_LED_COLOR_H
#define ES_APP_LED_COLOR_H

#include "es_rust.h"
#include "utils/RustText.h"

#include <string>

// The color of the lights of a handheld console. The rules are in Rust: rust/es-utils/src/led.rs.
struct LedColor
{
	int32_t values[3] = { 255, 0, 165 };   // red, green and blue

	// Keeps its color if the text is not one, like "255 0 165"
	bool read(const std::string& text)
	{
		return es_led_read(Utils::RustText::view(text), &values);
	}

	// channels: the order of the colors for the light (multi_index), red green blue if it is empty
	std::string toText(const std::string& channels = "") const
	{
		std::string result;
		es_led_write(&values, Utils::RustText::view(channels), &result, Utils::RustText::append);
		return result;
	}
};

#endif   // ES_APP_LED_COLOR_H
