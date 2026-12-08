#pragma once
#ifndef ES_CORE_IMAGE_IO_STB
#define ES_CORE_IMAGE_IO_STB

#include "ImageIO.h"

#include <cstddef>

// PNG fast path: stb_image decoding and stb_image_resize2 box resizing.
namespace ImageIOStb
{
	// Decodes a PNG and writes the bottom row first, like the renderer expects.
	// Returns nullptr for anything stb cannot handle, so SDL_image can take over.
	unsigned char* loadPng(const unsigned char* data, size_t size, size_t& width, size_t& height,
	    MaxSizeInfo* maxSize, Vector2i* baseSize, Vector2i* packedSize);

	// Resizes RGBA pixels and writes the bottom row first. Returns false when stb fails.
	bool resizeRgba(const unsigned char* src, size_t srcPitch, size_t srcWidth, size_t srcHeight,
	    unsigned char* dst, size_t dstWidth, size_t dstHeight);
}   // namespace ImageIOStb

#endif
