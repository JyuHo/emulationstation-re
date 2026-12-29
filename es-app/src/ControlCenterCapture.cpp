// Screen capture and X11 window mapping of the control center: the thumbnail is taken by a tool
// of the desktop (es-utils/src/screenshot.rs), and the hidden overlay window is
// unmapped through libX11 when the compositor keeps a stale Xwayland frame.
#include "ControlCenterInternal.h"
#include "es_rust_control_center.h"
#include "utils/RustText.h"
#include "utils/WaylandUtil.h"

#include <SDL3/SDL.h>

#include <dlfcn.h>

#include <cstdlib>
#include <string>

namespace ControlCenterDetail
{
	// SDL_HideWindow can leave an Xwayland window mapped for a moment under KWin; unmap it at
	// the X11 level too so the game is not covered by a stale overlay frame.
	void setX11Mapped(SDL_Window* window, bool mapped)
	{
		SDL_PropertiesID props = SDL_GetWindowProperties(window);
		const Sint64 windowNumber = SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
		if (windowNumber == 0)
			return;

		void* library = dlopen("libX11.so.6", RTLD_LAZY);
		if (library == nullptr)
			return;

		using XOpenDisplayFn = void* (*)(const char*);
		using XWindowFn = int (*)(void*, unsigned long);
		using XFlushFn = int (*)(void*);
		using XCloseDisplayFn = int (*)(void*);

		auto openDisplay = reinterpret_cast<XOpenDisplayFn>(dlsym(library, "XOpenDisplay"));
		auto unmapWindow = reinterpret_cast<XWindowFn>(dlsym(library, "XUnmapWindow"));
		auto mapWindow = reinterpret_cast<XWindowFn>(dlsym(library, "XMapWindow"));
		auto flush = reinterpret_cast<XFlushFn>(dlsym(library, "XFlush"));
		auto closeDisplay = reinterpret_cast<XCloseDisplayFn>(dlsym(library, "XCloseDisplay"));

		if (openDisplay != nullptr && unmapWindow != nullptr && mapWindow != nullptr && flush != nullptr && closeDisplay != nullptr)
		{
			void* display = openDisplay(nullptr);
			if (display != nullptr)
			{
				(mapped ? mapWindow : unmapWindow)(display, static_cast<unsigned long>(windowNumber));
				flush(display);
				closeDisplay(display);
			}
		}

		dlclose(library);
	}

	bool captureScreen(const std::string& path)
	{
		int width = 1920;
		int height = 1080;
		if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay()))
		{
			width = mode->w;
			height = mode->h;
		}

		const char* display = std::getenv("DISPLAY");
		return es_screenshot(Utils::RustText::view(path), Wayland::isAvailable(), Utils::RustText::view(display != nullptr ? display : ""), width, height);
	}
}   // namespace ControlCenterDetail
