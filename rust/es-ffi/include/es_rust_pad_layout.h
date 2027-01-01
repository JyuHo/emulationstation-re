#pragma once
#ifndef ES_RUST_PAD_LAYOUT_H
#define ES_RUST_PAD_LAYOUT_H

// The conversion and the layout of the controls of a pad (es-utils/src/pad.rs), beyond the
// declarations of es_rust.h.

#include "es_rust.h"

extern "C"
{
	struct EsPadNumbering
	{
		EsCodes sdlButtons;
		EsCodes udevButtons;
		EsCodes sdlAxes;
		EsCodes udevAxes;
		EsCodes sdlHats;
	};
	struct EsPadConversion
	{
		bool kept;
		int32_t id;
	};
	EsPadConversion es_pad_convert_binding(uint8_t kind, int32_t id, const EsPadNumbering* layout, bool toUdev);
	bool es_pad_same_numbering(const EsPadNumbering* layout);
	bool es_pad_digital_hats(EsText value);
	bool es_pad_device_path_ok(EsText path);
	bool es_pad_uses_udev(EsText emulator);
}

#endif   // ES_RUST_PAD_LAYOUT_H
