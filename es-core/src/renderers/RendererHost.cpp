#include "renderers/RendererInternal.h"

#include "Log.h"
#include "es_rust_gl.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <SDL3/SDL_video.h>

using Utils::RustText::text;
using Utils::RustText::view;

// What the drawing (es-utils/src/gl) needs to start.
namespace Renderer
{
#if defined(USE_GLES)
	static const bool IS_ES = true;
#else
	static const bool IS_ES = false;
#endif

	namespace
	{
		// Adds a text to one of Rust
		void give(void* out, EsAppend append, const std::string& value)
		{
			append(out, view(value).data, value.size());
		}

		void writeLog(EsGlLevel level, EsText line) noexcept
		{
			static const LogLevel LEVELS[] = { LogError, LogWarning, LogInfo };
			LOG(LEVELS[static_cast<uint8_t>(level)]) << text(line);
		}

		void giveScreen(EsGlScreen* screen) noexcept
		{
			*screen = { Internal::screen.window_height, Internal::screen.width, Internal::screen.height, Internal::screen.turns, Internal::currentFrame };
		}

		bool readResource(EsText path, void* out, EsAppend append) noexcept
		{
			const auto resources = ResourceManager::getInstance();
			if (!resources->fileExists(text(path)))
				return false;

			const ResourceData data = resources->getFileData(text(path));
			append(out, data.ptr.get(), data.length);
			return true;
		}

		void givePath(EsText path, void* out, EsAppend append) noexcept
		{
			give(out, append, ResourceManager::getInstance()->getResourcePath(text(path)));
		}

		void resolvePath(EsText path, EsText folder, void* out, EsAppend append) noexcept
		{
			give(out, append, Utils::FileSystem::resolveRelativePath(text(path), text(folder), true));
		}

		const void* findFunction(const char* name) noexcept
		{
			return reinterpret_cast<const void*>(SDL_GL_GetProcAddress(name));
		}
	}   // namespace

	EsGl* Internal::drawing()
	{
		static EsGl* const gl = es_gl_new();
		return gl;
	}

	bool Internal::openDrawing()
	{
		const EsGlFunctions functions = { writeLog, giveScreen, readResource, givePath, resolvePath };
		return es_gl_open(drawing(), &functions, findFunction, IS_ES);
	}
}   // namespace Renderer
