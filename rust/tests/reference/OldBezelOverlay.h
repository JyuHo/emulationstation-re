// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

// The C++ code of X11BezelOverlay.cpp and WaylandBezelOverlay.cpp before the port of their pure
// rules to Rust.

#pragma once
#ifndef ES_REFERENCE_OLD_BEZEL_OVERLAY_H
#define ES_REFERENCE_OLD_BEZEL_OVERLAY_H

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace old_bezel_overlay
{
	// The transparent game area of the PNG, from the Batocera .info file when present.
	struct Cutout
	{
		int width = 1920;
		int height = 1080;
		int left = 240;
		int top = 0;
		int right = 240;
		int bottom = 0;
	};

	struct Image
	{
		std::vector<unsigned char> pixels;
		int width = 0;
		int height = 0;
	};

	inline int readInt(const std::string& text, const char* key, int fallback)
	{
		const std::string needle = std::string("\"") + key + "\"";
		const std::size_t keyPos = text.find(needle);
		if (keyPos == std::string::npos)
			return fallback;

		const std::size_t colon = text.find(':', keyPos + needle.size());
		if (colon == std::string::npos)
			return fallback;

		return static_cast<int>(std::strtol(text.c_str() + colon + 1, nullptr, 10));
	}

	inline Cutout readCutoutText(const std::string& text)
	{
		Cutout cutout;
		cutout.width = readInt(text, "width", cutout.width);
		cutout.height = readInt(text, "height", cutout.height);
		cutout.left = readInt(text, "left", cutout.left);
		cutout.top = readInt(text, "top", cutout.top);
		cutout.right = readInt(text, "right", cutout.right);
		cutout.bottom = readInt(text, "bottom", cutout.bottom);
		return cutout;
	}

	inline Cutout readCutout(const char* imagePath)
	{
		std::filesystem::path infoPath(imagePath);
		infoPath.replace_extension(".info");

		std::ifstream info(infoPath);
		if (!info)
			return Cutout{};

		const std::string text((std::istreambuf_iterator<char>(info)), std::istreambuf_iterator<char>());
		return readCutoutText(text);
	}

	inline std::uint32_t pixelAt(const Image& image, const Cutout& cutout, int x, int y, int width, int height)
	{
		const int gameWidth = cutout.width - cutout.left - cutout.right;
		const int gameHeight = cutout.height - cutout.top - cutout.bottom;
		if (gameWidth <= 0 || gameHeight <= 0)
			return 0;

		const bool fillHeight = static_cast<long long>(width) * gameHeight > static_cast<long long>(height) * gameWidth;
		const double scale = fillHeight ? static_cast<double>(height) / gameHeight
		                                : static_cast<double>(width) / gameWidth;
		const double offsetX = (width - gameWidth * scale) / 2.0 - cutout.left * scale;
		const double offsetY = (height - gameHeight * scale) / 2.0 - cutout.top * scale;

		const double imageX = (x - offsetX) / scale;
		const double imageY = (y - offsetY) / scale;
		if (imageX < 0 || imageY < 0 || imageX >= image.width || imageY >= image.height)
			return 0;

		const int sourceX = static_cast<int>(imageX);
		const int sourceY = static_cast<int>(imageY);
		const unsigned char* p = image.pixels.data() + (static_cast<std::size_t>(sourceY) * image.width + sourceX) * 4;

		const unsigned alpha = p[3];
		const unsigned red = p[0] * alpha / 255;
		const unsigned green = p[1] * alpha / 255;
		const unsigned blue = p[2] * alpha / 255;

#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
		return (red << 24u) | (green << 16u) | (blue << 8u) | alpha;
#else
		return (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
#endif
	}

	inline std::uint32_t x11PixelAt(const unsigned char* rgba, int x, int y, int outputWidth, int outputHeight,
	    int sourceWidth, int sourceHeight, int pitch)
	{
		const int sourceY = sourceHeight - 1 - y * sourceHeight / outputHeight;
		const int sourceX = x * sourceWidth / outputWidth;
		const unsigned char* p = rgba + static_cast<std::size_t>(sourceY) * pitch + static_cast<std::size_t>(sourceX) * 4;

		const unsigned alpha = p[3];
		const unsigned red = p[0] * alpha / 255;
		const unsigned green = p[1] * alpha / 255;
		const unsigned blue = p[2] * alpha / 255;

#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
		return (red << 24u) | (green << 16u) | (blue << 8u) | alpha;
#else
		return (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
#endif
	}
}   // namespace old_bezel_overlay

#endif   // ES_REFERENCE_OLD_BEZEL_OVERLAY_H
