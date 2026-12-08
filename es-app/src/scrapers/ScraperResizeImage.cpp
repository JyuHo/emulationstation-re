#include "scrapers/Scraper.h"

#include "Log.h"

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>

// you can pass 0 for width or height to keep aspect ratio
bool resizeImage(const std::string& path, int maxWidth, int maxHeight)
{
	// nothing to do
	if (maxWidth == 0 && maxHeight == 0)
		return true;

	// the resized image is saved in the format of the file (whatever its extension): JPEG, BMP or PNG
	SDL_IOStream* io = SDL_IOFromFile(path.c_str(), "rb");
	if (io == nullptr)
	{
		LOG(LogError) << "Error - could not open image \"" << path << "\": " << SDL_GetError();
		return false;
	}

	bool isJpeg = IMG_isJPG(io);
	bool isBmp = IMG_isBMP(io);
	SDL_Surface* image = IMG_Load_IO(io, true);
	if (image == nullptr)
	{
		LOG(LogError) << "Error - could not load image \"" << path << "\": " << SDL_GetError();
		return false;
	}

	float width = (float)image->w;
	float height = (float)image->h;

	if (width == 0 || height == 0)
	{
		SDL_DestroySurface(image);
		return true;
	}

	if (maxWidth == 0)
		maxWidth = (int)((maxHeight / height) * width);
	else if (maxHeight == 0)
		maxHeight = (int)((maxWidth / width) * height);

	if (width <= maxWidth && height <= maxHeight)
	{
		SDL_DestroySurface(image);
		return true;
	}

	SDL_Surface* imageRescaled = SDL_ScaleSurface(image, maxWidth, maxHeight, SDL_SCALEMODE_LINEAR);
	SDL_DestroySurface(image);

	if (imageRescaled == nullptr)
	{
		LOG(LogError) << "Could not resize image! " << SDL_GetError();
		return false;
	}

	bool saved = false;
	if (isJpeg)
		saved = IMG_SaveJPG(imageRescaled, path.c_str(), 90);
	else if (isBmp)
		saved = SDL_SaveBMP(imageRescaled, path.c_str());
	else
		saved = IMG_SavePNG(imageRescaled, path.c_str());

	SDL_DestroySurface(imageRescaled);

	if (!saved)
		LOG(LogError) << "Failed to save resized image! " << SDL_GetError();

	return saved;
}
