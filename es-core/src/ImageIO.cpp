#include "ImageIO.h"

#include "Log.h"
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <cstdint>
#include <string.h>
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include <sstream>
#include <fstream>
#include <map>
#include <unordered_map>
#include <mutex>
#include "renderers/Renderer.h"
#include "Paths.h"
#include "math/Vector4f.h"
#include "ImageIOStb.h"
#include "es_rust.h"
#include "es_rust_core_socle.h"

const MaxSizeInfo MaxSizeInfo::Empty;

// Decodes with SDL_image. Returns RGBA bytes (R, G, B, A in memory), bottom row first as the
// renderer expects, in a buffer to free with delete[]; subImageIndex picks a frame of an animation.
unsigned char* ImageIO::loadFromMemoryRGBA32(const unsigned char * data, const size_t size, size_t & width, size_t & height, MaxSizeInfo* maxSize, Vector2i* baseSize, Vector2i* packedSize, int subImageIndex)
{
	LOG(LogDebug) << "ImageIO::loadFromMemoryRGBA32";

	if (baseSize != nullptr)
		*baseSize = Vector2i(0, 0);

	if (packedSize != nullptr)
		*packedSize = Vector2i(0, 0);

	width = 0;
	height = 0;

	if (data == nullptr || size == 0)
		return nullptr;

	if (es_core_image_try_png_fast_path(subImageIndex))
	{
		if (unsigned char* result = ImageIOStb::loadPng(data, size, width, height, maxSize, baseSize, packedSize))
			return result;
	}

	SDL_IOStream* io = SDL_IOFromConstMem(data, size);
	if (io == nullptr)
		return nullptr;

	IMG_Animation* animation = nullptr;
	SDL_Surface* decoded = nullptr;
	SDL_Surface* frame = nullptr; // decoded, or a frame of animation

	if (subImageIndex >= 0)
	{
		animation = IMG_LoadAnimation_IO(io, false);
		const EsCoreAnimationStep step = es_core_image_animation_step(subImageIndex, animation != nullptr, animation != nullptr ? animation->count : 0);
		if (step == EsCoreAnimationStep::UseFrame)
			frame = animation->frames[subImageIndex];
		else if (step == EsCoreAnimationStep::RetrySingle)
			SDL_SeekIO(io, 0, SDL_IO_SEEK_SET);
	}

	if (frame == nullptr && animation == nullptr)
		frame = decoded = IMG_Load_IO(io, false);

	SDL_CloseIO(io);

	SDL_Surface* rgba = frame != nullptr ? SDL_ConvertSurface(frame, SDL_PIXELFORMAT_RGBA32) : nullptr;

	if (decoded != nullptr)
		SDL_DestroySurface(decoded);
	if (animation != nullptr)
		IMG_FreeAnimation(animation);

	if (rgba == nullptr)
	{
		LOG(LogError) << "Error - Failed to load image from memory: " << SDL_GetError();
		return nullptr;
	}

	width = rgba->w;
	height = rgba->h;

	if (baseSize != nullptr)
		*baseSize = Vector2i(width, height);

	const Vector2i decodedSize = getDecodedSize(Vector2i(width, height), maxSize, Vector2i(Renderer::getScreenWidth(), Renderer::getScreenHeight()));
	const size_t outWidth = decodedSize.x();
	const size_t outHeight = decodedSize.y();

	if (outWidth != width || outHeight != height)
	{
		LOG(LogDebug) << "ImageIO : rescaling image from " << width << "x" << height << " to " << outWidth << "x" << outHeight;

		if (packedSize != nullptr)
			*packedSize = decodedSize;
	}

	unsigned char* result = new unsigned char[outWidth * outHeight * 4];
	const unsigned char* pixels = (const unsigned char*)rgba->pixels;

	if (outWidth != width || outHeight != height)
	{
		if (!ImageIOStb::resizeRgba(pixels, rgba->pitch, width, height, result, outWidth, outHeight))
		{
			es_core_image_downscale_box(pixels, rgba->pitch, width, height, result, outWidth, outHeight);
			flipPixelsVert(result, outWidth, outHeight);
		}
	}
	else
	{
		for (size_t y = 0; y < height; y++)
			memcpy(result + (height - 1 - y) * width * 4, pixels + y * rgba->pitch, width * 4);
	}

	SDL_DestroySurface(rgba);

	width = outWidth;
	height = outHeight;
	return result;
}

void ImageIO::flipPixelsVert(unsigned char* imagePx, const size_t& width, const size_t& height)
{
	es_picture_flip(imagePx, width, height);
}

bool ImageIO::getMultiBitmapInformation(const std::string& path, int& totalFrames, int& frameTime)
{
	totalFrames = 1;
	frameTime = 0;

	IMG_Animation* animation = IMG_LoadAnimation(path.c_str());
	if (animation == nullptr)
		return false;

	int32_t delay = 0;
	if (animation->count > 1 && animation->delays != nullptr)
		delay = animation->delays[0];

	EsCoreMultiBitmapPlan plan = {};
	es_core_image_multi_bitmap_plan(animation->count, delay, &plan);
	totalFrames = plan.totalFrames;
	frameTime = plan.frameTime;
	const bool result = plan.hasAnimation;

	IMG_FreeAnimation(animation);
	return result;
}
