#include "resources/TextureHost.h"

#include "ImageIO.h"
#include "Log.h"

#include <exception>

void TextureHost::decode(EsText file, int32_t index, EsPictureLimit limit, EsReadPicture* out) noexcept
{
	MaxSizeInfo maxSize(limit.width, limit.height, limit.covers);
	size_t width = 0;
	size_t height = 0;
	Vector2i own;
	try
	{
		out->pixels = ImageIO::loadFromMemoryRGBA32(file.data, file.length, width, height, &maxSize, &own, nullptr, index);
	}
	catch (const std::exception& e)
	{
		LOG(LogError) << "Error - Failed to load image from memory: " << e.what();
	}

	out->size = { static_cast<int32_t>(width), static_cast<int32_t>(height) };
	out->own = { own.x(), own.y() };
}

void TextureHost::free(uint8_t* pixels) noexcept
{
	delete[] pixels;
}
