#include "ImageIOStb.h"

#include "es_rust.h"
#include "es_rust_core_socle.h"
#include "renderers/Renderer.h"

#include <cstring>
#include <limits>
#include <memory>
#include <new>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

#define STB_IMAGE_RESIZE_STATIC
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize2.h"

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace ImageIOStb
{
	bool resizeRgba(const unsigned char* src, size_t srcPitch, size_t srcWidth, size_t srcHeight,
	    unsigned char* dst, size_t dstWidth, size_t dstHeight)
	{
		if (!es_core_image_can_resize_stb(srcWidth, srcHeight, srcPitch, dstWidth, dstHeight))
			return false;

		const size_t destinationStride = dstWidth * 4;

		// ES stores the bottom row first.
		return stbir_resize(src, (int)srcWidth, (int)srcHeight, (int)srcPitch,
		           dst + destinationStride * (dstHeight - 1), (int)dstWidth, (int)dstHeight,
		           -static_cast<int>(destinationStride), STBIR_4CHANNEL, STBIR_TYPE_UINT8,
		           STBIR_EDGE_CLAMP, STBIR_FILTER_BOX) != nullptr;
	}

	unsigned char* loadPng(const unsigned char* data, size_t size, size_t& width, size_t& height,
	    MaxSizeInfo* maxSize, Vector2i* baseSize, Vector2i* packedSize)
	{
		// The fast path only accepts real PNG data; anything else returns null so
		// the SDL_image loader can handle it. Colors are gamma-corrected with the
		// same table libpng builds, and output rows stay bottom-up for the
		// renderer. packedSize reports the resized size or zero when untouched.
		const EsText file = { data, size };
		if (!es_is_png(file) || !es_core_image_png_size_ok(size))
			return nullptr;

		unsigned char gammaTable[256];
		const int colors = es_png_colors(file, gammaTable);
		// Let SDL_image handle colors this table cannot match.
		if (colors < 0)
			return nullptr;

		int sourceWidth = 0;
		int sourceHeight = 0;

		std::unique_ptr<unsigned char, decltype(&stbi_image_free)> pixels(nullptr, &stbi_image_free);
		pixels.reset(stbi_load_from_memory(data, static_cast<int>(size), &sourceWidth, &sourceHeight, nullptr, STBI_rgb_alpha));

		if (!pixels)
			return nullptr;

		if (!es_core_image_png_source_ok(sourceWidth, sourceHeight))
			return nullptr;

		EsCorePngPlan plan = {};
		const bool hasLimit = maxSize != nullptr;
		if (!es_core_image_png_plan(sourceWidth, sourceHeight, hasLimit, hasLimit ? maxSize->x() : 0.0f, hasLimit ? maxSize->y() : 0.0f,
		        hasLimit && maxSize->externalZoom(), Renderer::getScreenWidth(), Renderer::getScreenHeight(), &plan))
			return nullptr;

		const size_t rowBytes = static_cast<size_t>(plan.width) * 4;
		const bool resized = plan.resized;
		std::unique_ptr<unsigned char[]> output(new (std::nothrow) unsigned char[rowBytes * plan.height]);
		if (!output)
			return nullptr;

		if (colors > 0)
			es_pixels_change(pixels.get(), size_t(sourceWidth) * sourceHeight, gammaTable);

		if (resized)
		{
			if (!resizeRgba(pixels.get(), static_cast<size_t>(sourceWidth) * 4, sourceWidth, sourceHeight,
			        output.get(), plan.width, plan.height))
				return nullptr;
		}
		else
		{
			for (int y = 0; y < sourceHeight; ++y)
				memcpy(output.get() + rowBytes * (sourceHeight - 1 - y), pixels.get() + rowBytes * y, rowBytes);
		}

		width = plan.width;
		height = plan.height;

		if (baseSize != nullptr)
			*baseSize = Vector2i(sourceWidth, sourceHeight);
		if (packedSize != nullptr)
			*packedSize = resized ? Vector2i(plan.width, plan.height) : Vector2i(0, 0);

		return output.release();
	}
}   // namespace ImageIOStb
