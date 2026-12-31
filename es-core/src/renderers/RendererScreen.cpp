#include "es_rust.h"
#include "es_rust_core_socle.h"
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
	using Utils::RustText::view;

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
		return es_core_screen_is_vertical(screen.width, screen.height);
	}

	float getScreenProportion()
	{
		return es_core_screen_proportion(screen.width, screen.height);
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
		const std::string forced = Settings::getInstance()->getString("ForceSmallScreen");
		return es_core_screen_is_small(view(forced), screen.width, screen.height);
	}

	bool ScreenSettings::fullScreenMenus()
	{
		const std::string full = Settings::getInstance()->getString("FullScreenMenu");
		const std::string forced = Settings::getInstance()->getString("ForceSmallScreen");
		return es_core_screen_fullscreen_menus(view(full), view(forced), screen.width, screen.height);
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
		Settings* settings = Settings::getInstance();
		const int userScreenWidth = settings->getInt("ScreenWidth");
		const int userScreenHeight = settings->getInt("ScreenHeight");
		const int offsetX = settings->getInt("ScreenOffsetX");
		const int offsetY = settings->getInt("ScreenOffsetY");

		EsCoreScreenResize resized = {};
		if (!es_core_screen_resize(screen.window_width, screen.window_height, width, height, userScreenWidth, userScreenHeight, offsetX, offsetY, screen.turns, &resized))
			return false;

		screen.window_width = resized.window_width;
		screen.window_height = resized.window_height;
		screen.width = resized.width;
		screen.height = resized.height;
		screen.offset_x = resized.offset_x;
		screen.offset_y = resized.offset_y;

		resetCache();
		es_gl_fit(drawing(), &screen);
		swapBuffers();
		return true;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

}   // namespace Renderer
