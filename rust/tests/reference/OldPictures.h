#pragma once
// The C++ code that es-utils/src/pictures.rs replaced: ImageIOSize.cpp, and parts of ImageIO.cpp, ImageIOStb.cpp and
// TextureDataImage.cpp.

#include "ImageIO.h"
#include "math/Misc.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace OldPictures
{
	inline Vector2f getPictureMinSize(Vector2f imageSize, Vector2f maxSize)
	{
		if (imageSize.x() == 0 || imageSize.y() == 0)
			return imageSize;

		float cxDIB = maxSize.x();
		float cyDIB = maxSize.y();

		float xCoef = maxSize.x() / imageSize.x();
		float yCoef = maxSize.y() / imageSize.y();

		if (imageSize.x() * yCoef < maxSize.x())
			cyDIB = imageSize.y() * xCoef;
		else
			cxDIB = imageSize.x() * yCoef;

		return Vector2f(cxDIB, cyDIB);
	}

	inline Vector2f adjustPictureSizeF(float cxDIB, float cyDIB, float iMaxX, float iMaxY, bool externSize)
	{
		if (externSize)
			return getPictureMinSize(Vector2f(cxDIB, cyDIB), Vector2f(iMaxX, iMaxY));

		if (cxDIB == 0 || cyDIB == 0)
			return Vector2f(cxDIB, cyDIB);

		float xCoef = iMaxX / cxDIB;
		float yCoef = iMaxY / cyDIB;

		cyDIB = cyDIB * std::max(xCoef, yCoef);
		cxDIB = cxDIB * std::max(xCoef, yCoef);

		if (cxDIB > iMaxX)
		{
			cyDIB = cyDIB * iMaxX / cxDIB;
			cxDIB = iMaxX;
		}

		if (cyDIB > iMaxY)
		{
			cxDIB = cxDIB * iMaxY / cyDIB;
			cyDIB = iMaxY;
		}

		return Vector2f(cxDIB, cyDIB);
	}

	inline Vector2i adjustPictureSize(Vector2i imageSize, Vector2i maxSize, bool externSize)
	{
		if (externSize)
		{
			Vector2f szf = getPictureMinSize(Vector2f(imageSize.x(), imageSize.y()), Vector2f(maxSize.x(), maxSize.y()));
			return Vector2i(szf.x(), szf.y());
		}

		int cxDIB = imageSize.x();
		int cyDIB = imageSize.y();

		if (cxDIB == 0 || cyDIB == 0)
			return imageSize;

		int iMaxX = maxSize.x();
		int iMaxY = maxSize.y();

		double xCoef = (double)iMaxX / (double)cxDIB;
		double yCoef = (double)iMaxY / (double)cyDIB;

		cyDIB = (int)((double)cyDIB * std::max(xCoef, yCoef));
		cxDIB = (int)((double)cxDIB * std::max(xCoef, yCoef));

		if (cxDIB > iMaxX)
		{
			cyDIB = (int)((double)cyDIB * (double)iMaxX / (double)cxDIB);
			cxDIB = iMaxX;
		}

		if (cyDIB > iMaxY)
		{
			cxDIB = (int)((double)cxDIB * (double)iMaxY / (double)cyDIB);
			cyDIB = iMaxY;
		}

		return Vector2i(cxDIB, cyDIB);
	}

	inline Vector2i getRasterOutputSize(const Vector2i& sourceSize, const MaxSizeInfo* maxSize, const Vector2i& screenSize)
	{
		if (maxSize == nullptr)
			return sourceSize;

		const int maxX = (int)Math::round(maxSize->x());
		const int maxY = (int)Math::round(maxSize->y());

		if (maxX <= 0 || maxY <= 0 || (sourceSize.x() <= maxX && sourceSize.y() <= maxY))
			return sourceSize;

		Vector2i output = adjustPictureSize(sourceSize, Vector2i(maxX, maxY), maxSize->externalZoom());

		if (screenSize.x() > 0 && screenSize.y() > 0 && (output.x() > screenSize.x() || output.y() > screenSize.y()))
			output = adjustPictureSize(output, screenSize, false);

		// only ever shrinks, like the SDL_image path
		if (output.x() > sourceSize.x() || output.y() > sourceSize.y())
			return sourceSize;

		return output;
	}

	inline std::uint32_t readPngUint32(const unsigned char* p)
	{
		return static_cast<std::uint32_t>((static_cast<std::uint32_t>(p[0]) << 24u) |
		    (static_cast<std::uint32_t>(p[1]) << 16u) | (static_cast<std::uint32_t>(p[2]) << 8u) |
		    static_cast<std::uint32_t>(p[3]));
	}

	// The gamma tag comes before the palette and image data.
	inline std::uint32_t pngGamma(const unsigned char* data, size_t size)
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

	// 1: with the table, 0: as they are, -1: a table is not enough
	inline int colors(const unsigned char* data, size_t size, unsigned char* gammaTable)
	{
		const auto gamma = pngGamma(data, size);
		const double displayGamma = 2.2 * gamma / 100000.0;
		// Use the same rounding and cutoff as libpng.
		const double exponent = gamma ? std::round(100000.0 / displayGamma) / 100000.0 : 1.0;
		const bool correctGamma = gamma && (displayGamma < 0.95 || exponent < 0.95);
		if (correctGamma)
		{
			// Let SDL_image handle colors this table cannot match.
			if (size < 33 || data[24] != 8 || gamma < 1000 || gamma > 1000000)
				return -1;

			for (int i = 0; i < 256; ++i)
				gammaTable[i] = static_cast<unsigned char>(std::lround(255 * std::pow(i / 255.0, exponent)));
		}
		return correctGamma ? 1 : 0;
	}

	inline Vector2f svgSourceSize(float svgWidth, float svgHeight, Vector2f scalableMinimumSize, const MaxSizeInfo& maxSize)
	{
		float sourceWidth = svgWidth;
		float sourceHeight = svgHeight;

		if (!scalableMinimumSize.empty())
			sourceHeight = scalableMinimumSize.y();
		else if (!maxSize.empty() && sourceWidth < maxSize.x() && sourceHeight < maxSize.y())
			sourceHeight = adjustPictureSizeF(sourceWidth, sourceHeight, maxSize.x(), maxSize.y(), maxSize.externalZoom()).y();
		else
			return Vector2f(sourceWidth, sourceHeight);

		sourceWidth = (sourceHeight * svgWidth) / svgHeight;   // FCA : Always compute width using source aspect ratio
		return Vector2f(sourceWidth, sourceHeight);
	}

	// The pixels an SVG is rasterized to: the source size, fit in maxSize and never larger than the screen
	inline Vector2i svgRasterSize(float svgWidth, float svgHeight, Vector2f source, const MaxSizeInfo& maxSize, const Vector2i& screen)
	{
		size_t width = (size_t)Math::round(source.x());
		size_t height = (size_t)Math::round(source.y());

		if (width == 0)
			width = (size_t)Math::round(((float)height / svgHeight) * svgWidth);
		else if (height == 0)
			height = (size_t)Math::round(((float)width / svgWidth) * svgHeight);

		if (!maxSize.empty() && (width > maxSize.x() || height > maxSize.y()))
		{
			auto displaySize = Vector2i((int)Math::round(maxSize.x()), (int)Math::round(maxSize.y()));
			Vector2i sz = adjustPictureSize(Vector2i(width, height), displaySize, maxSize.externalZoom());
			if (sz.x() == displaySize.x())
			{
				width = sz.x();
				height = Math::round((width * svgHeight) / svgWidth);
			}
			else
			{
				height = sz.y();
				width = Math::round((height * svgWidth) / svgHeight);
			}
		}

		const size_t screenWidth = (size_t)screen.x();
		const size_t screenHeight = (size_t)screen.y();
		if (screenWidth > 0 && screenHeight > 0 && (width > screenWidth || height > screenHeight))
		{
			const double ratio = std::min((double)screenWidth / (double)width, (double)screenHeight / (double)height);
			width = std::max<size_t>(1, (size_t)Math::round((float)(width * ratio)));
			height = std::max<size_t>(1, (size_t)Math::round((float)(height * ratio)));
		}

		return Vector2i((int)width, (int)height);
	}

	inline void flipPixelsVert(unsigned char* imagePx, const size_t& width, const size_t& height)
	{
		unsigned int temp;
		unsigned int* arr = (unsigned int*)imagePx;
		for(size_t y = 0; y < height / 2; y++)
		{
			for(size_t x = 0; x < width; x++)
			{
				temp = arr[x + (y * width)];
				arr[x + (y * width)] = arr[x + (height * width) - ((y + 1) * width)];
				arr[x + (height * width) - ((y + 1) * width)] = temp;
			}
		}
	}
}   // namespace OldPictures
