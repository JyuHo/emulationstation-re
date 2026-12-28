#include "Renderer_GL3.h"

#include "es_rust_gl.h"
#include "utils/RustText.h"

#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>

using Utils::RustText::text;

// What was drawn, and by which driver.
namespace Renderer
{
	RenderStats GL3Renderer::getRenderStats()
	{
		EsGlCounters counters;
		es_gl_counters(mGl, &counters);
		return { counters.quads, counters.draws, counters.singleQuads, counters.indexedBatches, counters.pixelBuffers };
	}

	void GL3Renderer::resetRenderStats()
	{
		es_gl_reset_counters(mGl);
	}

	std::vector<std::pair<std::string, std::string>> GL3Renderer::getDriverInformation()
	{
		std::vector<std::pair<std::string, std::string>> information;
		es_gl_information(mGl, &information, [](void* out, EsText name, EsText value) noexcept
		    { static_cast<decltype(information)*>(out)->emplace_back(text(name), text(value)); });
		return information;
	}

	bool GL3Renderer::saveScreenShot(const std::string& path)
	{
		const int width = getWindowWidth();
		const int height = getWindowHeight();
		std::string pixels;
		es_gl_picture(mGl, width, height, &pixels, Utils::RustText::append);
		if (pixels.empty())
			return false;

		SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, pixels.data(), width * 4);
		if (surface == nullptr)
			return false;

		const bool ok = IMG_SavePNG(surface, path.c_str());
		SDL_DestroySurface(surface);
		return ok;
	}
}   // namespace Renderer
