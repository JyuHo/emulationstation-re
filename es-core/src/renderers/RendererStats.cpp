#include "renderers/RendererInternal.h"

#include "es_rust_gl.h"
#include "utils/RustText.h"

#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>

#include <atomic>

using Utils::RustText::text;

// What was drawn, by which driver, and the frames that do not have to be drawn.
namespace Renderer
{
	using namespace Internal;

	// A frame is first gone through without the graphics card (es-utils/src/frame_probe.rs). This is what
	// its fingerprint cannot tell. The textures tell it by themselves.
	static std::atomic<bool> frameInvalidated{ true };

	void invalidateFrame()
	{
		frameInvalidated = true;
	}

	bool beginFrameProbe()
	{
		return es_gl_probe_begin(drawing(), frameInvalidated.exchange(false), currentFrame);
	}

	bool endFrameProbe()
	{
		return es_gl_probe_end(drawing(), frameInvalidated.exchange(false));
	}

	void markFramePresented()
	{
		es_gl_probe_shown(drawing(), currentFrame);
	}

	bool isFrameProbeActive()
	{
		return es_gl_is_probing(drawing());
	}

	RenderStats getRenderStats()
	{
		EsGlCounters counters;
		es_gl_counters(drawing(), &counters);
		return { counters.quads, counters.draws, counters.singleQuads, counters.indexedBatches, counters.pixelBuffers };
	}

	void resetRenderStats()
	{
		es_gl_reset_counters(drawing());
	}

	std::vector<std::pair<std::string, std::string>> getDriverInformation()
	{
		std::vector<std::pair<std::string, std::string>> information;
		es_gl_information(drawing(), &information, [](void* out, EsText name, EsText value) noexcept
		    { static_cast<decltype(information)*>(out)->emplace_back(text(name), text(value)); });
		return information;
	}

	bool saveScreenShot(const std::string& path)
	{
		const int width = screen.window_width;
		const int height = screen.window_height;
		std::string pixels;
		es_gl_picture(drawing(), width, height, &pixels, Utils::RustText::append);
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
