#include "resources/TextureHost.h"

#include "Log.h"

#include <nanosvg/nanosvg.h>
#include <nanosvg/nanosvgrast.h>

#include <algorithm>
#include <memory>

static const float DPI = 96;

bool TextureHost::draw(char* file, void* context, EsChooseDrawing choose) noexcept
{
	const std::unique_ptr<NSVGimage, decltype(&nsvgDelete)> image(nsvgParse(file, "px", DPI), nsvgDelete);
	if (!image)
	{
		LOG(LogError) << "Error parsing SVG image.";
		return false;
	}

	if (image->width == 0 || image->height == 0)
		return false;

	EsPixels size{};
	uint8_t* pixels = choose(context, { image->width, image->height }, &size);
	if (pixels == nullptr)
		return false;

	const std::unique_ptr<NSVGrasterizer, decltype(&nsvgDeleteRasterizer)> rasterizer(nsvgCreateRasterizer(), nsvgDeleteRasterizer);
	if (!rasterizer)
		return false;

	const float scale = std::min(static_cast<float>(size.width) / image->width, static_cast<float>(size.height) / image->height);
	nsvgRasterize(rasterizer.get(), image.get(), 0, 0, scale, pixels, size.width, size.height, size.width * 4);
	return true;
}
