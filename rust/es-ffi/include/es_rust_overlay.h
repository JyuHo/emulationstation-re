#pragma once
#ifndef ES_RUST_OVERLAY_H
#define ES_RUST_OVERLAY_H

// The pixels of the decorations on Windows (es-utils/src/overlay_pixels.rs).

#include <cstddef>
#include <cstdint>

extern "C"
{
	// From RGBA, the bottom row first, to BGRA multiplied by its alpha, the top row first
	void es_overlay_pixels(const uint8_t* picture, size_t fromWidth, size_t fromHeight, uint8_t* window, size_t width, size_t height);
}

#endif   // ES_RUST_OVERLAY_H
