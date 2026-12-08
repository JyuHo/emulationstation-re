// Screen capture and X11 window mapping of the control center: the thumbnail is taken by the first
// tool that exists (grim, spectacle, ffmpeg, import, scrot), and the hidden overlay window is
// unmapped through libX11 when the compositor keeps a stale Xwayland frame.
#include "ControlCenterInternal.h"
#include "utils/WaylandUtil.h"

#include <SDL3/SDL.h>

#include <dlfcn.h>
#include <unistd.h>

#include <cstdlib>
#include <string>
#include <vector>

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

	void setX11Focus(SDL_Window* window)
	{
		SDL_PropertiesID props = SDL_GetWindowProperties(window);
		const Sint64 windowNumber = SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
		if (windowNumber == 0)
			return;

		void* library = dlopen("libX11.so.6", RTLD_LAZY);
		if (library == nullptr)
			return;

		using XOpenDisplayFn = void* (*)(const char*);
		using XSetInputFocusFn = int (*)(void*, unsigned long, int, unsigned long);
		using XWindowFn = int (*)(void*, unsigned long);
		using XFlushFn = int (*)(void*);
		using XCloseDisplayFn = int (*)(void*);

		auto openDisplay = reinterpret_cast<XOpenDisplayFn>(dlsym(library, "XOpenDisplay"));
		auto setInputFocus = reinterpret_cast<XSetInputFocusFn>(dlsym(library, "XSetInputFocus"));
		auto raiseWindow = reinterpret_cast<XWindowFn>(dlsym(library, "XRaiseWindow"));
		auto flush = reinterpret_cast<XFlushFn>(dlsym(library, "XFlush"));
		auto closeDisplay = reinterpret_cast<XCloseDisplayFn>(dlsym(library, "XCloseDisplay"));

		if (openDisplay != nullptr && setInputFocus != nullptr && raiseWindow != nullptr && flush != nullptr && closeDisplay != nullptr)
		{
			void* display = openDisplay(nullptr);
			if (display != nullptr)
			{
				const unsigned long windowId = static_cast<unsigned long>(windowNumber);
				raiseWindow(display, windowId);
				setInputFocus(display, windowId, 1, 0);   // RevertToPointerRoot, CurrentTime
				flush(display);
				closeDisplay(display);
			}
		}

		dlclose(library);
	}

	bool captureScreen(const std::string& path)
	{
		unlink(path.c_str());

		if (Wayland::isAvailable() && commandExists("grim"))
		{
			if (runProcess({ "grim", path }) && waitForFile(path, 1000))
				return true;
		}

		if (commandExists("spectacle"))
		{
			if (runProcess({ "spectacle", "-b", "-n", "-f", "-o", path }) && waitForFile(path, 2000))
				return true;
		}

		const char* display = std::getenv("DISPLAY");
		if (display != nullptr && *display != '\0' && commandExists("ffmpeg"))
		{
			int width = 1920;
			int height = 1080;
			if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay()))
			{
				width = mode->w;
				height = mode->h;
			}

			const std::string size = std::to_string(width) + "x" + std::to_string(height);
			if (runProcess({ "ffmpeg", "-loglevel", "error", "-f", "x11grab", "-video_size", size,
			        "-i", display, "-frames:v", "1", "-y", path }) &&
			    waitForFile(path, 2000))
				return true;
		}

		if (commandExists("import"))
		{
			if (runProcess({ "import", "-window", "root", path }) && waitForFile(path, 2000))
				return true;
		}

		if (commandExists("scrot"))
		{
			if (runProcess({ "scrot", path }) && waitForFile(path, 1000))
				return true;
		}

		return false;
	}
}   // namespace ControlCenterDetail
