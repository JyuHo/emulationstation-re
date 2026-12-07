#include "ImageIOStb.h"

#include "math/Misc.h"
#include "renderers/Renderer.h"

#include <cmath>
#include <cstdint>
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

namespace
{
	// Picks the raster size for a decoded image, never enlarging past the source
	// and never exceeding the screen. Shared by the PNG fast path and the
	// resizeRgba() helper so both agree on the resulting dimensions.
	Vector2i getRasterOutputSize(const Vector2i& sourceSize, const MaxSizeInfo* maxSize, const Vector2i& screenSize)
	{
		if (maxSize == nullptr)
			return sourceSize;

		const int maxX = (int)Math::round(maxSize->x());
		const int maxY = (int)Math::round(maxSize->y());

		if (maxX <= 0 || maxY <= 0 || (sourceSize.x() <= maxX && sourceSize.y() <= maxY))
			return sourceSize;

		Vector2i output = ImageIO::adjustPictureSize(sourceSize, Vector2i(maxX, maxY), maxSize->externalZoom());

		if (screenSize.x() > 0 && screenSize.y() > 0 && (output.x() > screenSize.x() || output.y() > screenSize.y()))
			output = ImageIO::adjustPictureSize(output, screenSize, false);

		// only ever shrinks, like the SDL_image path
		if (output.x() > sourceSize.x() || output.y() > sourceSize.y())
			return sourceSize;

		return output;
	}

	std::uint32_t readPngUint32(const unsigned char* p)
	{
		return static_cast<std::uint32_t>((static_cast<std::uint32_t>(p[0]) << 24u) |
		    (static_cast<std::uint32_t>(p[1]) << 16u) | (static_cast<std::uint32_t>(p[2]) << 8u) |
		    static_cast<std::uint32_t>(p[3]));
	}

	// The gamma tag comes before the palette and image data.
	std::uint32_t pngGamma(const unsigned char* data, size_t size)
	{
		for (size_t pos = 8; size - pos >= 12;)
		{
			const auto length = readPngUint32(data + pos);
			const auto type = data + pos + 4;
			if (length > size - pos - 12 || !memcmp(type, "IDAT", 4) || !memcmp(type, "PLTE", 4))
				break;
			if (!memcmp(type, "gAMA", 4) && length == 4)
				return readPngUint32(type + 4);
			pos += length + 12;
		}
		return 0;
	}

	void copyGammaCorrected(unsigned char* dest, const unsigned char* src, size_t pixels, const unsigned char* table)
	{
		for (size_t i = 0; i < pixels; ++i, dest += 4, src += 4)
		{
			dest[0] = table[src[0]];
			dest[1] = table[src[1]];
			dest[2] = table[src[2]];
			dest[3] = src[3];
		}
	}
}   // namespace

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
		const bool isPng = size >= 8 && data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G' &&
		    data[4] == 0x0D && data[5] == 0x0A && data[6] == 0x1A && data[7] == 0x0A;

		if (!isPng || size > static_cast<size_t>(std::numeric_limits<int>::max()))
			return nullptr;

		const auto gamma = pngGamma(data, size);
		const double displayGamma = 2.2 * gamma / 100000.0;
		// Use the same rounding and cutoff as libpng.
		const double exponent = gamma ? std::round(100000.0 / displayGamma) / 100000.0 : 1.0;
		const bool correctGamma = gamma && (displayGamma < 0.95 || exponent < 0.95);
		unsigned char gammaTable[256];
		if (correctGamma)
		{
			// Let SDL_image handle colors this table cannot match.
			if (size < 33 || data[24] != 8 || gamma < 1000 || gamma > 1000000)
				return nullptr;

			for (int i = 0; i < 256; ++i)
				gammaTable[i] = static_cast<unsigned char>(std::lround(255 * std::pow(i / 255.0, exponent)));
		}

		int sourceWidth = 0;
		int sourceHeight = 0;

		std::unique_ptr<unsigned char, decltype(&stbi_image_free)> pixels(nullptr, &stbi_image_free);
		pixels.reset(stbi_load_from_memory(data, static_cast<int>(size), &sourceWidth, &sourceHeight, nullptr, STBI_rgb_alpha));

		if (!pixels)
			return nullptr;

		if (sourceWidth <= 0 || sourceHeight <= 0 || sourceWidth > std::numeric_limits<int>::max() / 4)
			return nullptr;

		const Vector2i target = getRasterOutputSize(Vector2i(sourceWidth, sourceHeight), maxSize,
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

		if (resized)
		{
			if (correctGamma)
				copyGammaCorrected(pixels.get(), pixels.get(), size_t(sourceWidth) * sourceHeight, gammaTable);

			if (!resizeRgba(pixels.get(), static_cast<size_t>(sourceWidth) * 4, sourceWidth, sourceHeight,
			        output.get(), target.x(), target.y()))
				return nullptr;
		}
		else
		{
			for (int y = 0; y < sourceHeight; ++y)
			{
				auto dest = output.get() + rowBytes * (sourceHeight - 1 - y);
				auto src = pixels.get() + rowBytes * y;
				if (correctGamma)
					copyGammaCorrected(dest, src, sourceWidth, gammaTable);
				else
					memcpy(dest, src, rowBytes);
			}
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
