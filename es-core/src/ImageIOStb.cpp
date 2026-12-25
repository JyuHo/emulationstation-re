#include "ImageIOStb.h"

#include "es_rust.h"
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
		const size_t maxStride = static_cast<size_t>(std::numeric_limits<int>::max());
		const size_t destinationStride = dstWidth * 4;

		if (srcWidth == 0 || srcHeight == 0 || dstWidth == 0 || dstHeight == 0 ||
		    srcWidth > maxStride / 4 || dstWidth > maxStride / 4 || srcPitch > maxStride ||
		    destinationStride > maxStride || dstHeight > std::numeric_limits<size_t>::max() / destinationStride)
			return false;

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
		if (!es_is_png(file) || size > static_cast<size_t>(std::numeric_limits<int>::max()))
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

		if (sourceWidth <= 0 || sourceHeight <= 0 || sourceWidth > std::numeric_limits<int>::max() / 4)
			return nullptr;

		const Vector2i target = ImageIO::getDecodedSize(Vector2i(sourceWidth, sourceHeight), maxSize,
		    Vector2i(Renderer::getScreenWidth(), Renderer::getScreenHeight()));

		if (target.x() <= 0 || target.y() <= 0 || target.x() > std::numeric_limits<int>::max() / 4)
			return nullptr;

		const size_t rowBytes = static_cast<size_t>(target.x()) * 4;
		if (static_cast<size_t>(target.y()) > std::numeric_limits<size_t>::max() / rowBytes)
			return nullptr;

		const bool resized = target.x() != sourceWidth || target.y() != sourceHeight;
		std::unique_ptr<unsigned char[]> output(new (std::nothrow) unsigned char[rowBytes * target.y()]);
		if (!output)
			return nullptr;

		if (colors > 0)
			es_pixels_change(pixels.get(), size_t(sourceWidth) * sourceHeight, gammaTable);

		if (resized)
		{
			if (!resizeRgba(pixels.get(), static_cast<size_t>(sourceWidth) * 4, sourceWidth, sourceHeight,
			        output.get(), target.x(), target.y()))
				return nullptr;
		}
		else
		{
			for (int y = 0; y < sourceHeight; ++y)
				memcpy(output.get() + rowBytes * (sourceHeight - 1 - y), pixels.get() + rowBytes * y, rowBytes);
		}

		width = target.x();
		height = target.y();

		if (baseSize != nullptr)
			*baseSize = Vector2i(sourceWidth, sourceHeight);
		if (packedSize != nullptr)
			*packedSize = resized ? target : Vector2i(0, 0);

		return output.release();
	}
}   // namespace ImageIOStb
