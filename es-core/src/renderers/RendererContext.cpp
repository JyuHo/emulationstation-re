#include "renderers/RendererInternal.h"

#include "Log.h"
#include "Settings.h"
#include "es_rust_core_socle.h"
#include "es_rust_gl.h"
#include "utils/RustText.h"

#include <SDL3/SDL.h>

#include <stdexcept>
#include <string>

// The OpenGL context of the window. What is drawn in it is in Renderer.cpp.
namespace Renderer
{
	using namespace Internal;

#if defined(USE_GLES)
	static const bool IS_ES = true;
#else
	static const bool IS_ES = false;
#endif

	// Until destroyContext()
	static SDL_GLContext sdlContext = nullptr;

	void Internal::setupWindow()
	{
		const EsCoreGlVersion version = es_core_gl_first_version(IS_ES);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, version.major);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, version.minor);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, IS_ES ? SDL_GL_CONTEXT_PROFILE_ES : SDL_GL_CONTEXT_PROFILE_CORE);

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
	std::string getDriverName()
	{
		std::string name;
		es_core_gl_driver_name(IS_ES, &name, Utils::RustText::append);
		return name;
	}

	// The context owns every GL object the renderer creates. createContext() may
	// downgrade the ES context; destroyContext() releases the caches before the
	// context itself so no GL call happens after SDL_GL_DestroyContext.
	void Internal::createContext()
	{
		sdlContext = SDL_GL_CreateContext(sdlWindow);

		EsCoreGlVersion previous = es_core_gl_first_version(IS_ES);
		EsCoreGlVersion next = {};
		while (sdlContext == nullptr && es_core_gl_next_version(IS_ES, previous, &next))
		{
			std::string message;
			es_core_gl_downgrade_message(previous, next, Utils::RustText::view(SDL_GetError()), &message, Utils::RustText::append);
			LOG(LogInfo) << message;

			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, next.major);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, next.minor);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);

			sdlContext = SDL_GL_CreateContext(sdlWindow);
			previous = next;
		}

		if (sdlContext == nullptr)
		{
			const std::string error = "Unable to create " + getDriverName() + " context: " + SDL_GetError();
			LOG(LogError) << error;
			throw std::runtime_error(error);
		}

		if (!SDL_GL_MakeCurrent(sdlWindow, sdlContext))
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
		const bool profileOk = IS_ES ? contextProfile == SDL_GL_CONTEXT_PROFILE_ES : contextProfile == SDL_GL_CONTEXT_PROFILE_CORE;
		if (!es_core_gl_version_supported(IS_ES, contextMajor, contextMinor, profileOk))
		{
			std::string error;
			es_core_gl_mismatch_message(IS_ES, contextMajor, contextMinor, &error, Utils::RustText::append);
			LOG(LogError) << error;
			SDL_GL_DestroyContext(sdlContext);
			sdlContext = nullptr;
			throw std::runtime_error(error);
		}

		if (!openDrawing())
			throw std::runtime_error("The graphics driver does not have " + getDriverName());

	}   // createContext

	//////////////////////////////////////////////////////////////////////////

	void Internal::destroyContext()
	{
		es_gl_close(drawing());
		SDL_GL_DestroyContext(sdlContext);
		sdlContext = nullptr;

	}   // destroyContext

	//////////////////////////////////////////////////////////////////////////

	void setSwapInterval()
	{
		// vsync
		const bool vsync = Settings::getInstance()->getBool("VSync");
		bool applied = false;
		for (uint32_t attempt = 0; !applied; ++attempt)
		{
			int32_t interval = 0;
			if (!es_core_vsync_attempt(vsync, attempt, &interval))
				break;
			applied = SDL_GL_SetSwapInterval(interval);
		}

		if (vsync && !applied)
			LOG(LogWarning) << "Tried to enable vsync, but failed! (" << SDL_GetError() << ")";

	}   // setSwapInterval

	//////////////////////////////////////////////////////////////////////////

	void swapBuffers()
	{
		++currentFrame;
		es_gl_end_frame(drawing());
		SDL_GL_SwapWindow(sdlWindow);
		es_gl_start_frame(drawing(), isTransparentWindow());
	}   // swapBuffers
}   // namespace Renderer
