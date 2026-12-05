// Unit tests for ImageIO's PNG fast path and SDL_image fallback.
// Built with -DES_TESTS=ON, run with ctest.

#include "ImageIO.h"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static const unsigned char kPng[] = {
	0x89,
	0x50,
	0x4E,
	0x47,
	0x0D,
	0x0A,
	0x1A,
	0x0A,
	0x00,
	0x00,
	0x00,
	0x0D,
	0x49,
	0x48,
	0x44,
	0x52,
	0x00,
	0x00,
	0x00,
	0x02,
	0x00,
	0x00,
	0x00,
	0x02,
	0x08,
	0x06,
	0x00,
	0x00,
	0x00,
	0x72,
	0xB6,
	0x0D,
	0x24,
	0x00,
	0x00,
	0x00,
	0x12,
	0x49,
	0x44,
	0x41,
	0x54,
	0x78,
	0x9C,
	0x63,
	0xF8,
	0xCF,
	0xC0,
	0xF0,
	0x1F,
	0x0C,
	0x81,
	0x34,
	0x18,
	0x00,
	0x00,
	0x49,
	0xC8,
	0x09,
	0xF7,
	0xF9,
	0xAB,
	0xB6,
	0x0D,
	0x00,
	0x00,
	0x00,
	0x00,
	0x49,
	0x45,
	0x4E,
	0x44,
	0xAE,
	0x42,
	0x60,
	0x82,
};

static const unsigned char kGammaPng[] = {
	0x89,
	0x50,
	0x4E,
	0x47,
	0x0D,
	0x0A,
	0x1A,
	0x0A,
	0x00,
	0x00,
	0x00,
	0x0D,
	0x49,
	0x48,
	0x44,
	0x52,
	0x00,
	0x00,
	0x00,
	0x01,
	0x00,
	0x00,
	0x00,
	0x01,
	0x08,
	0x06,
	0x00,
	0x00,
	0x00,
	0x1F,
	0x15,
	0xC4,
	0x89,
	0x00,
	0x00,
	0x00,
	0x04,
	0x67,
	0x41,
	0x4D,
	0x41,
	0x00,
	0x01,
	0x86,
	0xA0,
	0x31,
	0xE8,
	0x96,
	0x5F,
	0x00,
	0x00,
	0x00,
	0x0D,
	0x49,
	0x44,
	0x41,
	0x54,
	0x78,
	0x9C,
	0x63,
	0x68,
	0x68,
	0x68,
	0xF8,
	0x0F,
	0x00,
	0x05,
	0x84,
	0x02,
	0x80,
	0x8C,
	0xCD,
	0x66,
	0x26,
	0x00,
	0x00,
	0x00,
	0x00,
	0x49,
	0x45,
	0x4E,
	0x44,
	0xAE,
	0x42,
	0x60,
	0x82,
};

static const unsigned char kBmp[] = {
	0x42,
	0x4D,
	0x46,
	0x00,
	0x00,
	0x00,
	0x00,
	0x00,
	0x00,
	0x00,
	0x36,
	0x00,
	0x00,
	0x00,
	0x28,
	0x00,
	0x00,
	0x00,
	0x02,
	0x00,
	0x00,
	0x00,
	0x02,
	0x00,
	0x00,
	0x00,
	0x01,
	0x00,
	0x18,
	0x00,
	0x00,
	0x00,
	0x00,
	0x00,
	0x10,
	0x00,
	0x00,
	0x00,
	0x13,
	0x0B,
	0x00,
	0x00,
	0x13,
	0x0B,
	0x00,
	0x00,
	0x00,
	0x00,
	0x00,
	0x00,
	0x00,
	0x00,
	0x00,
	0x00,
	0xFF,
	0x00,
	0x00,
	0xFF,
	0xFF,
	0xFF,
	0x00,
	0x00,
	0x00,
	0x00,
	0xFF,
	0x00,
	0xFF,
	0x00,
	0x00,
	0x00,
};

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, const char* file, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", file, line, expression);
			++failures;
		}
	}

#define CHECK(x) check((x), #x, __FILE__, __LINE__)

	void checkPixel(const unsigned char* pixel, int r, int g, int b, int a)
	{
		CHECK(std::abs(pixel[0] - r) <= 2);
		CHECK(std::abs(pixel[1] - g) <= 2);
		CHECK(std::abs(pixel[2] - b) <= 2);
		CHECK(std::abs(pixel[3] - a) <= 2);
	}

	void testPng()
	{
		size_t width = 0;
		size_t height = 0;
		unsigned char* pixels = ImageIO::loadFromMemoryRGBA32(kPng, sizeof(kPng), width, height);
		CHECK(pixels != nullptr);
		if (pixels == nullptr)
			return;

		CHECK(width == 2);
		CHECK(height == 2);
		// bottom row first: blue, white; then red, green
		checkPixel(pixels + 0, 0, 0, 255, 255);
		checkPixel(pixels + 4, 255, 255, 255, 255);
		checkPixel(pixels + 8, 255, 0, 0, 255);
		checkPixel(pixels + 12, 0, 255, 0, 255);

		delete[] pixels;
	}

	void testPngResize()
	{
		size_t width = 0;
		size_t height = 0;
		MaxSizeInfo maxSize(1, 1);
		Vector2i baseSize;
		Vector2i packedSize;
		unsigned char* pixels = ImageIO::loadFromMemoryRGBA32(
		    kPng, sizeof(kPng), width, height, &maxSize, &baseSize, &packedSize);
		CHECK(pixels != nullptr);
		if (pixels == nullptr)
			return;

		CHECK(width == 1);
		CHECK(height == 1);
		CHECK(baseSize.x() == 2 && baseSize.y() == 2);
		CHECK(packedSize.x() == 1 && packedSize.y() == 1);
		checkPixel(pixels, 127, 127, 127, 255);

		delete[] pixels;
	}

	void testPngGamma()
	{
		size_t width = 0;
		size_t height = 0;
		unsigned char* pixels = ImageIO::loadFromMemoryRGBA32(kGammaPng, sizeof(kGammaPng), width, height);
		CHECK(pixels != nullptr);
		if (pixels == nullptr)
			return;

		CHECK(width == 1);
		CHECK(height == 1);
		CHECK(std::abs(pixels[0] - 186) <= 2);
		CHECK(std::abs(pixels[1] - 186) <= 2);
		CHECK(std::abs(pixels[2] - 186) <= 2);

		delete[] pixels;
	}

	void testBmpFallback()
	{
		size_t width = 0;
		size_t height = 0;
		unsigned char* pixels = ImageIO::loadFromMemoryRGBA32(kBmp, sizeof(kBmp), width, height);
		CHECK(pixels != nullptr);
		if (pixels == nullptr)
			return;

		CHECK(width == 2);
		CHECK(height == 2);
		checkPixel(pixels + 0, 0, 0, 255, 255);
		checkPixel(pixels + 4, 255, 255, 255, 255);
		checkPixel(pixels + 8, 255, 0, 0, 255);
		checkPixel(pixels + 12, 0, 255, 0, 255);

		delete[] pixels;
	}
}   // namespace

int main()
{
	// SDL_image is only needed for the non-PNG fallback; SDL 3 registers the formats itself.
	SDL_Init(0);

	testPng();
	testPngResize();
	testPngGamma();
	testBmpFallback();

	SDL_Quit();

	if (failures)
		std::fprintf(stderr, "%d check(s) failed\n", failures);
	else
		std::printf("image io tests passed\n");
	return failures ? 1 : 0;
}
