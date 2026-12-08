#include "Renderer_GL3.h"

#include "RendererGL3Internal.h"

#include <SDL3_image/SDL_image.h>

#include <cstring>
#include <string>
#include <vector>

namespace Renderer
{
	std::vector<std::pair<std::string, std::string>> GL3Renderer::getDriverInformation()
	{
		std::vector<std::pair<std::string, std::string>> info;

		// The detected context, not getDriverName(), which is a fixed identifier used to
		// persist the Renderer setting and cannot track the version actually created.
		info.push_back(std::pair<std::string, std::string>("GRAPHICS API",
		    std::string(GL_API_LABEL) + std::to_string(glCapabilities.majorVersion) + "." + std::to_string(glCapabilities.minorVersion)));

		const std::string vendor = glGetString(GL_VENDOR) ? (const char*)glGetString(GL_VENDOR) : "";
		if (!vendor.empty())
			info.push_back(std::pair<std::string, std::string>("VENDOR", vendor));

		const std::string renderer = glGetString(GL_RENDERER) ? (const char*)glGetString(GL_RENDERER) : "";
		if (!renderer.empty())
			info.push_back(std::pair<std::string, std::string>("RENDERER", renderer));

		const std::string version = glGetString(GL_VERSION) ? (const char*)glGetString(GL_VERSION) : "";
		if (!version.empty())
			info.push_back(std::pair<std::string, std::string>("VERSION", version));

		const std::string shaders = glGetString(GL_SHADING_LANGUAGE_VERSION) ? (const char*)glGetString(GL_SHADING_LANGUAGE_VERSION) : "";
		if (!shaders.empty())
			info.push_back(std::pair<std::string, std::string>("SHADERS", shaders));

		return info;
	}

	size_t GL3Renderer::getTotalMemUsage()
	{
		size_t total = 0;

		for (auto tex : _textures)
		{
			if (tex.first != 0 && tex.second)
				total += tex.second->memorySize;
		}

		return total;
	}

	RenderStats GL3Renderer::getRenderStats()
	{
		RenderStats stats;
		stats.quads = performanceCounters.submittedQuads;
		stats.draws = performanceCounters.drawCalls;
		stats.singleQuadDraws = performanceCounters.singleQuadFlushes;
		stats.indexedDraws = performanceCounters.indexedFlushes;
		stats.pboUploads = performanceCounters.pboUploads;
		return stats;
	}

	void GL3Renderer::resetRenderStats()
	{
		performanceCounters = GLES30PerformanceCounters();
	}

	bool GL3Renderer::saveScreenShot(const std::string& path)
	{
		flushQuadBatch();

		const int width = Renderer::getWindowWidth();
		const int height = Renderer::getWindowHeight();
		if (width <= 0 || height <= 0)
			return false;

		std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
		GL3_CALL(glPixelStorei(GL_PACK_ALIGNMENT, 1));
		GL3_CALL(glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data()));

		// OpenGL reads bottom-up; flip into the top-down SDL surface.
		std::vector<unsigned char> flipped(pixels.size());
		const size_t stride = static_cast<size_t>(width) * 4;
		for (int y = 0; y < height; y++)
			memcpy(flipped.data() + static_cast<size_t>(y) * stride,
			    pixels.data() + static_cast<size_t>(height - 1 - y) * stride, stride);

		SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32,
		    flipped.data(), static_cast<int>(stride));
		if (surface == nullptr)
			return false;

		const bool ok = IMG_SavePNG(surface, path.c_str());
		SDL_DestroySurface(surface);
		return ok;
	}
}   // namespace Renderer
