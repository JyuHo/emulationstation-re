#include "es_rust.h"
#include "es_rust_gl.h"
#include "renderers/Renderer.h"
#include "renderers/RendererInternal.h"
#include "renderers/RendererRust.h"

#include "Log.h"
#include "math/Transform4x4f.h"
#include "Settings.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "math/Vector2i.h"

#include <string>
#include <utility>

namespace Renderer
{
	using namespace Internal;

	// The size of the screen and the places on it, for the components. The screen of ES can be smaller than its
	// window (--screensize, --screenoffset), be turned by quarters of a turn, and have margins. The places are
	// found in Rust, from the values that RendererWindow.cpp gives. The settings of the user for the small
	// screens and the size of the texts are read here.

	Rect getScreenRect(const Transform4x4f& transform, const Vector3f& size, bool viewPort)
	{
		return getScreenRect(transform, Vector2f(size.x(), size.y()), viewPort);
	}

	Rect getScreenRect(const Transform4x4f& transform, const Vector2f& size, bool viewPort)
	{
		const Rect rect = fromRust(es_rect_of_component(&transform.r0().x(), size.x(), size.y()));
		return viewPort ? fromRust(es_screen_in_margins(&screen, toRust(rect))) : rect;
	}

	Vector2i physicalScreenToRotatedScreen(int x, int y)
	{
		es_screen_from_window(&screen, &x, &y);
		return Vector2i(x, y);
	}

	SDL_Window* getSDLWindow()
	{
		return sdlWindow;
	}
	int getScreenWidth()
	{
		return screen.width;
	}
	int getScreenHeight()
	{
		return screen.height;
	}
	int getScreenRotate()
	{
		return screen.turns;
	}
	bool isVerticalScreen()
	{
		return screen.height > screen.width;
	}

	float getScreenProportion()
	{
		if (screen.height == 0)
			return 1.0;

		return (float)screen.width / (float)screen.height;
	}

	// The closest shape that the themes know, as "16/9"
	std::string getAspectRatio()
	{
		return Utils::RustText::text(es_screen_shape(screen.width, screen.height));
	}

	bool isSmallScreen()
	{
		return ScreenSettings::isSmallScreen();
		// return screen.width <= 480 || screen.height <= 480;
	};

	bool ScreenSettings::isSmallScreen()
	{
		auto menus = Settings::getInstance()->getString("ForceSmallScreen");
		if (!menus.empty())
			return menus == "true";

		return screen.width <= 480 || screen.height <= 480;
	}

	bool ScreenSettings::fullScreenMenus()
	{
		auto menus = Settings::getInstance()->getString("FullScreenMenu");
		if (!menus.empty())
			return menus == "true";

		// return true;
		return isSmallScreen();
	}

	float ScreenSettings::menuFontScale()
	{
		return es_screen_font_scale(Utils::String::toFloat(Settings::getInstance()->getString("MenuFontScale")), screen.width, screen.height);
	}

	float ScreenSettings::fontScale()
	{
		return es_screen_font_scale(Utils::String::toFloat(Settings::getInstance()->getString("FontScale")), screen.width, screen.height);
	}

	void setWindowResizable(bool resizable)
	{
		if (sdlWindow == nullptr || !Settings::getInstance()->getBool("Windowed"))
			return;

		SDL_SetWindowResizable(sdlWindow, resizable);
	}

	// SDL3: fullscreen without a display mode set is the desktop fullscreen. A windowed ES receives the
	// resize and reloads its views at the new size (MainLoop.cpp).
	void toggleFullScreen()
	{
		if (sdlWindow != nullptr)
			SDL_SetWindowFullscreen(sdlWindow, (SDL_GetWindowFlags(sdlWindow) & SDL_WINDOW_FULLSCREEN) == 0);
	}

	bool onScreenSizeChanged(int width, int height)
	{
		if (screen.window_width == width && screen.window_height == height)
			return false;

		screen.window_width = width;
		screen.window_height = height;

		// Geometry explicitly requested on the command line (--screensize / --screenoffset)
		// is only read in createWindow(). Re-apply it here so that a window size change
		// does not silently discard it. When it was not set, behaviour is unchanged.
		int userScreenWidth = Settings::getInstance()->getInt("ScreenWidth");
		int userScreenHeight = Settings::getInstance()->getInt("ScreenHeight");

		screen.width = userScreenWidth ? userScreenWidth : width;
		screen.height = userScreenHeight ? userScreenHeight : height;
		screen.offset_x = Settings::getInstance()->getInt("ScreenOffsetX");
		screen.offset_y = Settings::getInstance()->getInt("ScreenOffsetY");

		if (screen.turns == 1 || screen.turns == 3)
		{
			std::swap(screen.width, screen.height);
		}

		resetCache();
		es_gl_fit(drawing(), &screen);
		swapBuffers();
		return true;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

}   // namespace Renderer
