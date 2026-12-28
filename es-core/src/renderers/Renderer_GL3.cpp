#include "Renderer_GL3.h"

#include "Log.h"
#include "Settings.h"

#include <SDL3/SDL.h>

#include <stdexcept>
#include <string>

// The window and its context. What is drawn in it is in RendererGL3Rust.cpp.
namespace Renderer
{
	// The one of the renderer, until destroyContext()
	static SDL_GLContext sdlContext = nullptr;

	unsigned int GL3Renderer::getWindowFlags()
	{
		return SDL_WINDOW_OPENGL;

	}   // getWindowFlags

	//////////////////////////////////////////////////////////////////////////

#if defined(USE_GLES)
	namespace
	{
		struct ESContextVersion
		{
			int major;
			int minor;
		};

		// Highest first.
		const ESContextVersion ES_CONTEXT_LADDER[] = { { 3, 2 }, { 3, 1 }, { 3, 0 } };
		const int ES_CONTEXT_LADDER_COUNT = sizeof(ES_CONTEXT_LADDER) / sizeof(ES_CONTEXT_LADDER[0]);
	}   // namespace
#endif

	void GL3Renderer::setupWindow()
	{
#if defined(USE_GLES)
		// createContext() walks back down the ladder if the driver refuses this.
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, ES_CONTEXT_LADDER[0].major);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, ES_CONTEXT_LADDER[0].minor);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif

		SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
		// GL_DEPTH_TEST is never enabled, so no depth attachment is requested.
		SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
		SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);

	}   // setupWindow

	//////////////////////////////////////////////////////////////////////////
	std::string GL3Renderer::getDriverName()
	{
#if defined(USE_GLES)
		return "OPENGL ES 3.0";
#else
		return "OPENGL 3.3";
#endif
	}

	// The context owns every GL object the renderer creates. createContext() may
	// downgrade the ES context; destroyContext() releases the caches before the
	// context itself so no GL call happens after SDL_GL_DestroyContext.
	void GL3Renderer::createContext()
	{
		sdlContext = SDL_GL_CreateContext(getSDLWindow());

#if defined(USE_GLES)
		// setupWindow() asked for the top of the ladder; walk down until one is accepted.
		for (int i = 1; i < ES_CONTEXT_LADDER_COUNT && sdlContext == nullptr; ++i)
		{
			LOG(LogInfo) << "OpenGL ES " << ES_CONTEXT_LADDER[i - 1].major << "." << ES_CONTEXT_LADDER[i - 1].minor
			             << " context unavailable (" << SDL_GetError() << "), trying "
			             << ES_CONTEXT_LADDER[i].major << "." << ES_CONTEXT_LADDER[i].minor;

			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, ES_CONTEXT_LADDER[i].major);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, ES_CONTEXT_LADDER[i].minor);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);

			sdlContext = SDL_GL_CreateContext(getSDLWindow());
		}
#endif

		if (sdlContext == nullptr)
		{
			const std::string error = "Unable to create " + getDriverName() + " context: " + SDL_GetError();
			LOG(LogError) << error;
			throw std::runtime_error(error);
		}

		if (!SDL_GL_MakeCurrent(getSDLWindow(), sdlContext))
		{
			const std::string error = "Unable to activate " + getDriverName() + " context: " + SDL_GetError();
			LOG(LogError) << error;
			SDL_GL_DestroyContext(sdlContext);
			sdlContext = nullptr;
			throw std::runtime_error(error);
		}

		int contextMajor = 0;
		int contextMinor = 0;
		int contextProfile = 0;
		SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &contextMajor);
		SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &contextMinor);
		SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &contextProfile);
#if defined(USE_GLES)
		if (contextMajor < 3 || contextProfile != SDL_GL_CONTEXT_PROFILE_ES)
#else
		if (contextMajor < 3 || (contextMajor == 3 && contextMinor < 3) || contextProfile != SDL_GL_CONTEXT_PROFILE_CORE)
#endif
		{
			const std::string error = "Requested " + getDriverName() + " but SDL created context " + std::to_string(contextMajor) + "." + std::to_string(contextMinor);
			LOG(LogError) << error;
			SDL_GL_DestroyContext(sdlContext);
			sdlContext = nullptr;
			throw std::runtime_error(error);
		}

		openDrawing();

	}   // createContext

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::destroyContext()
	{
		closeDrawing();
		SDL_GL_DestroyContext(sdlContext);
		sdlContext = nullptr;

	}   // destroyContext

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::setSwapInterval()
	{
		// vsync
		if (Settings::getInstance()->getBool("VSync"))
		{
			// Normal vsync, or late swap tearing (-1) if it does not work
			if (!SDL_GL_SetSwapInterval(1) && !SDL_GL_SetSwapInterval(-1))
				LOG(LogWarning) << "Tried to enable vsync, but failed! (" << SDL_GetError() << ")";
		}
		else
			SDL_GL_SetSwapInterval(0);

	}   // setSwapInterval

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::swapBuffers()
	{
		endFrame();
		SDL_GL_SwapWindow(getSDLWindow());
		startFrame();
	}   // swapBuffers
}   // namespace Renderer
