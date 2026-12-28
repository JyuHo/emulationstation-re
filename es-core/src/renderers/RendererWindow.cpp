#include "renderers/Renderer.h"
#include "renderers/RendererInternal.h"

#include "es_rust_gl.h"
#include "math/Vector2i.h"
#include "resources/ResourceManager.h"
#include "ImageIO.h"
#include "Log.h"
#include "Settings.h"

#include <SDL3/SDL.h>

namespace Renderer
{
	using namespace Internal;

	// Window and graphics-context lifecycle: resolves the requested display mode,
	// creates the SDL window and GL context, applies rotation/offsets and restores
	// the window after a game. Screen geometry getters live in RendererScreen.cpp.
	SDL_Window* Internal::sdlWindow = nullptr;
	EsScreen Internal::screen = {};
	int Internal::currentFrame = 0;

	static bool initialCursorState = 1;
	static Vector2i sdlWindowPosition = Vector2i(SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED);   // NOLINT
	static bool transparentWindow = false;

	void setTransparentWindow(bool transparent)
	{
		transparentWindow = transparent;
		invalidateFrame();
	}

	bool isTransparentWindow()
	{
		return transparentWindow;
	}

	static void setIcon()
	{
		size_t width = 0;
		size_t height = 0;
		ResourceData resData = ResourceManager::getInstance()->getFileData(":/window_icon_256.png");
		unsigned char* rawData = ImageIO::loadFromMemoryRGBA32(resData.ptr.get(), resData.length, width, height);

		if (rawData != nullptr)
		{
			ImageIO::flipPixelsVert(rawData, width, height);

			// try creating SDL surface from logo data (bytes are R, G, B, A in memory)
			SDL_Surface* logoSurface = SDL_CreateSurfaceFrom((int)width, (int)height, SDL_PIXELFORMAT_RGBA32, (void*)rawData, (int)(width * 4));

			if (logoSurface != nullptr)
			{
				SDL_SetWindowIcon(sdlWindow, logoSurface);
				SDL_DestroySurface(logoSurface);
			}

			delete[] rawData;
		}

	}   // setIcon

	static EsDisplay chosenDisplay()
	{
		Settings* settings = Settings::getInstance();
		return { settings->getInt("WindowWidth"), settings->getInt("WindowHeight"), settings->getInt("ScreenWidth"), settings->getInt("ScreenHeight"),
			settings->getInt("ScreenOffsetX"), settings->getInt("ScreenOffsetY"), settings->getInt("ScreenRotate"), settings->getBool("Windowed") };
	}

	static void raiseWindow()
	{
		// Windows can only blink the button of the taskbar without this hint, which would restore a maximized window
		const bool isMaximized = (SDL_GetWindowFlags(sdlWindow) & SDL_WINDOW_MAXIMIZED) != 0;
		SDL_SetHint(SDL_HINT_FORCE_RAISEWINDOW, isMaximized ? "0" : "1");
		SDL_RaiseWindow(sdlWindow);
	}

	static bool createWindow()
	{
		LOG(LogInfo) << "Creating window...";

		if (!SDL_Init(SDL_INIT_VIDEO))
		{
			LOG(LogError) << "Error initializing SDL!\n	" << SDL_GetError();
			return false;
		}

		static SDL_DisplayMode dispMode;

		initialCursorState = SDL_CursorVisible();
		SDL_HideCursor();
		if (screen.window_width == 0)
		{
			if (const SDL_DisplayMode* desktopMode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay()))
				dispMode = *desktopMode;
		}

		const EsDisplay chosen = chosenDisplay();
		const EsScreen before = screen;
		screen = es_display_first_size(&chosen, dispMode.w, dispMode.h);
		screen.margin_x = before.margin_x;
		screen.margin_y = before.margin_y;

		int monitorId = Settings::getInstance()->getInt("MonitorID");
		if (monitorId >= 0 && sdlWindowPosition == Vector2i(SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED))
		{
			int displays = 0;
			SDL_DisplayID* displayIds = SDL_GetDisplays(&displays);
			SDL_Rect rc;
			if (displayIds != nullptr && displays > monitorId && SDL_GetDisplayBounds(displayIds[monitorId], &rc))
			{
				int x, y;
				es_display_go_to(&chosen, { rc.x, rc.y, rc.w, rc.h }, &screen, &x, &y);
				sdlWindowPosition = Vector2i(x, y);
			}

			SDL_free(displayIds);
		}

		setupWindow();

		SDL_WindowFlags windowFlags = (Settings::getInstance()->getBool("Windowed") ? 0 : (Settings::getInstance()->getBool("FullscreenBorderless") ? SDL_WINDOW_BORDERLESS : SDL_WINDOW_FULLSCREEN)) | SDL_WINDOW_OPENGL;
#if defined(SDL_WINDOW_TRANSPARENT) && !defined(_WIN32)
		// Keep an alpha buffer available; it stays opaque unless the control center is shown.
		// TODO: on Windows too, once it has a control center.
		windowFlags |= SDL_WINDOW_TRANSPARENT;
#endif

		if (Settings::getInstance()->getBool("Windowed"))
		{
			windowFlags |= SDL_WINDOW_RESIZABLE;

			if (es_display_is_maximized(&chosen))
			{
				screen.window_width = 1280;
				screen.window_height = 720;
				windowFlags |= SDL_WINDOW_MAXIMIZED;
			}
		}

		// Let the fullscreen window land on the primary display instead of wherever the
		// window manager would place a new window before the fullscreen request is applied.
		Vector2i windowPosition = sdlWindowPosition;
		if (!Settings::getInstance()->getBool("Windowed") && windowPosition == Vector2i(SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED))
			windowPosition = Vector2i(SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetPrimaryDisplay()), SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetPrimaryDisplay()));

		SDL_PropertiesID windowProps = SDL_CreateProperties();
		SDL_SetStringProperty(windowProps, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "EmulationStation");
		SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_X_NUMBER, windowPosition.x());
		SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_Y_NUMBER, windowPosition.y());
		SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, screen.window_width);
		SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, screen.window_height);
		SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, windowFlags);
		sdlWindow = SDL_CreateWindowWithProperties(windowProps);
		SDL_DestroyProperties(windowProps);

		if (sdlWindow == nullptr)
		{
			LOG(LogError) << "Error creating SDL window!\n\t" << SDL_GetError();
			return false;
		}

		if (Settings::getInstance()->getBool("Windowed"))
			SDL_SetWindowMinimumSize(sdlWindow, 320, 200);

		// On Wayland and X11 the fullscreen / maximized state is applied asynchronously by the
		// compositor. Without waiting, the splash screen is drawn into the window as it was
		// first mapped (e.g. a quarter of the screen) until the main loop pumps the events
		// that finally make it fullscreen. Wait for the pending state, then size the viewport
		// from the real drawable so the very first frame is already fullscreen.
		SDL_SyncWindow(sdlWindow);

#ifdef _WIN32
		// When ES starts again, the desktop took the keyboard in between
		raiseWindow();
#endif

		if (!Settings::getInstance()->getBool("Windowed"))
		{
			int pixelWidth = 0, pixelHeight = 0;
			if (SDL_GetWindowSizeInPixels(sdlWindow, &pixelWidth, &pixelHeight) && pixelWidth > 0 && pixelHeight > 0 &&
			    (pixelWidth != screen.window_width || pixelHeight != screen.window_height))
			{
				LOG(LogInfo) << "Fullscreen drawable is " << pixelWidth << "x" << pixelHeight << " (requested " << screen.window_width << "x" << screen.window_height << ")";

				es_display_real_size(&chosen, pixelWidth, pixelHeight, &screen);
			}
		}

		if (windowFlags & SDL_WINDOW_MAXIMIZED)
		{
			SDL_Event event;
			while (SDL_PollEvent(&event))
				;

			int width, height;
			SDL_GetWindowSize(sdlWindow, &width, &height);

			screen.window_width = screen.width = width;
			screen.window_height = screen.height = height;
		}

		createContext();
		setIcon();
		setSwapInterval();
		swapBuffers();

		return true;

	}   // createWindow

	static void destroyWindow()
	{
		if (Settings::getInstance()->getBool("Windowed") && Settings::getInstance()->getInt("WindowWidth") && Settings::getInstance()->getInt("WindowHeight"))
		{
			int x;
			int y;
			SDL_GetWindowPosition(sdlWindow, &x, &y);
			sdlWindowPosition = Vector2i(x, y);   // Save position to restore it later
		}

		destroyContext();

		SDL_DestroyWindow(sdlWindow);
		sdlWindow = nullptr;

		if (initialCursorState)
			SDL_ShowCursor();
		else
			SDL_HideCursor();

		SDL_Quit();

	}   // destroyWindow

	void activateWindow()
	{
		if (sdlWindow == nullptr)
			return;

		// the control center hides the window while a game runs, so bring it back when ES returns
		setTransparentWindow(false);
		SDL_SetWindowOpacity(sdlWindow, 1.0f);
		SDL_ShowWindow(sdlWindow);

		if (SDL_GetWindowFlags(sdlWindow) & SDL_WINDOW_MINIMIZED)
			SDL_RestoreWindow(sdlWindow);

		raiseWindow();

		if (Settings::getInstance()->getBool("Windowed"))
		{
			int h;
			int w;
			SDL_GetWindowSize(sdlWindow, &w, &h);

			const SDL_DisplayMode* DM = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(sdlWindow));

			if (DM != nullptr && w == DM->w && h == DM->h)
				SDL_SetWindowPosition(sdlWindow, 0, 0);
		}
	}

	Vector2i setScreenMargin(int marginX, int marginY)
	{
		const Vector2i before(screen.margin_x, screen.margin_y);
		if (before.x() != marginX || before.y() != marginY)
		{
			screen.margin_x = marginX;
			screen.margin_y = marginY;
			es_gl_fit_margins(drawing(), &screen);
		}
		return before;
	}

	bool init()
	{
		if (!createWindow())
			return false;

		es_gl_fit(drawing(), &screen);
		swapBuffers();
		return true;
	}

	void deinit()
	{
		destroyWindow();

	}   // deinit

}   // namespace Renderer
