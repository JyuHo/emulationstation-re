#pragma once
#ifndef ES_RUST_API_SYSTEM_H
#define ES_RUST_API_SYSTEM_H

// The pads and the LED modes of the system API (es-utils/src/api_system.rs).

#include "es_rust_text.h"

struct EsXml;

extern "C"
{
	struct EsPadInfo
	{
		EsText device;
		int32_t id;
		EsText name;
		int32_t battery;
		EsText status;
		EsText path;
	};
	// Gives the <pad> children of the root element of an XML document, in order
	void es_api_pads(const struct EsXml* document, uint32_t root, void* out, void (*add)(void* out, const EsPadInfo* pad));

	// The command of an LED effect mode; false for the static colors
	bool es_api_led_mode_command(EsText mode, void* out, EsAppend append);
	bool es_api_led_mode_effect(EsText mode);
}

#endif   // ES_RUST_API_SYSTEM_H
