#pragma once
#ifndef ES_RUST_OVERLAY_H
#define ES_RUST_OVERLAY_H

// The pixels of the decorations on Windows, X11 and Wayland (es-utils/src/overlay_pixels.rs,
// es-launch/src/bezel.rs).

#include <cstddef>
#include <cstdint>

extern "C"
{
	// The transparent game area of a decoration, from the Batocera .info file next to the picture
	struct EsBezelCutout
	{
		int32_t width;
		int32_t height;
		int32_t left;
		int32_t top;
		int32_t right;
		int32_t bottom;
	};

	// From RGBA, the bottom row first, to BGRA multiplied by its alpha, the top row first
	void es_overlay_pixels(const uint8_t* picture, size_t fromWidth, size_t fromHeight, uint8_t* window, size_t width, size_t height);
	// The same stretching for X11, with the pixels in the native 32-bit ARGB order
	void es_overlay_pixels_native(const uint8_t* picture, size_t fromWidth, size_t fromHeight, uint8_t* window, size_t width, size_t height);
	// The cutout of a decoration from the text of its .info file, with the defaults of the Wayland overlay
	EsBezelCutout es_bezel_cutout(const uint8_t* text, size_t length);
	// Fills a Wayland overlay from a top-row-first RGBA picture, scaled around the cutout and premultiplied
	void es_bezel_overlay_pixels(const uint8_t* picture, int32_t pictureWidth, int32_t pictureHeight, uint8_t* pixels, int32_t width, int32_t height,
	    const EsBezelCutout* cutout);
}

#endif   // ES_RUST_OVERLAY_H
