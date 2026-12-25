#include "es_rust.h"
#include "renderers/Renderer.h"
#include "renderers/RendererInternal.h"
#include "renderers/RendererRust.h"

#include "Log.h"
#include "math/Transform4x4f.h"
#include "Settings.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <string>

namespace Renderer
{
	using namespace Internal;

	// The size of the screen and the places on it, for the components. The screen of ES can be smaller than its
	// window (--screensize, --screenoffset), be turned by quarters of a turn, and have margins. The places are
	// found in Rust, from the values that RendererWindow.cpp gives. The settings of the user for the small
	// screens and the size of the texts are read here.

	EsScreen screenGeometry()
	{
		return { windowWidth, windowHeight, screenWidth, screenHeight, screenOffsetX, screenOffsetY, screenMargin.x(), screenMargin.y(), screenRotate };
	}

	Rect screenToviewport(const Rect& rect)
	{
		const EsScreen screen = screenGeometry();
		return fromRust(es_screen_in_margins(&screen, toRust(rect)));
	}

	Rect getScreenRect(const Transform4x4f& transform, const Vector3f& size, bool viewPort)
	{
		return getScreenRect(transform, Vector2f(size.x(), size.y()), viewPort);
	}

	Rect getScreenRect(const Transform4x4f& transform, const Vector2f& size, bool viewPort)
	{
		const Rect rect = fromRust(es_rect_of_component(&transform.r0().x(), size.x(), size.y()));
		return viewPort ? screenToviewport(rect) : rect;
	}

	Vector2i physicalScreenToRotatedScreen(int x, int y)
	{
		const EsScreen screen = screenGeometry();
		es_screen_from_window(&screen, &x, &y);
		return Vector2i(x, y);
	}

	SDL_Window* getSDLWindow()
	{
		return sdlWindow;
	}
	int getWindowWidth()
	{
		return windowWidth;
	}
	int getWindowHeight()
	{
		return windowHeight;
	}
	int getScreenWidth()
	{
		return screenWidth;
	}
	int getScreenHeight()
	{
		return screenHeight;
	}
	int getScreenOffsetX()
	{
		return screenOffsetX;
	}
	int getScreenOffsetY()
	{
		return screenOffsetY;
	}
	int getScreenRotate()
	{
		return screenRotate;
	}
	bool isVerticalScreen()
	{
		return screenHeight > screenWidth;
	}

	float getScreenProportion()
	{
		if (screenHeight == 0)
			return 1.0;

		return (float)screenWidth / (float)screenHeight;
	}

	// The closest shape that the themes know, as "16/9"
	std::string getAspectRatio()
	{
		return Utils::RustText::text(es_screen_shape(screenWidth, screenHeight));
	}

	bool isSmallScreen()
	{
		return ScreenSettings::isSmallScreen();
		// return screenWidth <= 480 || screenHeight <= 480;
	};

	bool ScreenSettings::isSmallScreen()
	{
		auto menus = Settings::getInstance()->getString("ForceSmallScreen");
		if (!menus.empty())
			return menus == "true";

		return screenWidth <= 480 || screenHeight <= 480;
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
		return es_screen_font_scale(Utils::String::toFloat(Settings::getInstance()->getString("MenuFontScale")), screenWidth, screenHeight);
	}

	float ScreenSettings::fontScale()
	{
		return es_screen_font_scale(Utils::String::toFloat(Settings::getInstance()->getString("FontScale")), screenWidth, screenHeight);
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
		if (windowWidth == width && windowHeight == height)
			return false;

		windowWidth = width;
		windowHeight = height;

		// Geometry explicitly requested on the command line (--screensize / --screenoffset)
		// is only read in createWindow(). Re-apply it here so that a window size change
		// does not silently discard it. When it was not set, behaviour is unchanged.
		int userScreenWidth = Settings::getInstance()->getInt("ScreenWidth");
		int userScreenHeight = Settings::getInstance()->getInt("ScreenHeight");

		screenWidth = userScreenWidth ? userScreenWidth : width;
		screenHeight = userScreenHeight ? userScreenHeight : height;
		screenOffsetX = Settings::getInstance()->getInt("ScreenOffsetX");
		screenOffsetY = Settings::getInstance()->getInt("ScreenOffsetY");

		if (screenRotate == 1 || screenRotate == 3)
		{
			int tmp = screenWidth;
			screenWidth = screenHeight;
			screenHeight = tmp;
		}

		resetCache();
		updateProjection();
		swapBuffers();
		return true;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

}   // namespace Renderer
