#include "renderers/Renderer.h"
#include "renderers/RendererInternal.h"

#include "Log.h"
#include "math/Transform4x4f.h"
#include "Settings.h"
#include "utils/StringUtil.h"

#include <map>
#include <string>

namespace Renderer
{
	using namespace Internal;

	Rect screenToviewport(const Rect& rect)
	{
		Rect rc = rect;

		float dx = (screenWidth - 2 * screenMargin.x()) / (float)screenWidth;
		float dy = (screenHeight - 2 * screenMargin.y()) / (float)screenHeight;

		rc.x = screenMargin.x() + rc.x * dx;
		rc.y = screenMargin.y() + rc.y * dy;
		rc.w = (float)rc.w * dx;
		rc.h = (float)rc.h * dy;

		return rc;
	}

	Rect getScreenRect(const Transform4x4f& transform, const Vector3f& size, bool viewPort)
	{
		return getScreenRect(transform, Vector2f(size.x(), size.y()), viewPort);
	}

	Rect getScreenRect(const Transform4x4f& transform, const Vector2f& size, bool viewPort)
	{
		auto rc = Rect(
		    (int)Math::round(transform.translation().x()),
		    (int)Math::round(transform.translation().y()),
		    (int)Math::round(size.x() * transform.r0().x()),
		    (int)Math::round(size.y() * transform.r1().y()));

		if (viewPort && screenMargin.x() != 0 && screenMargin.y() != 0)
			return screenToviewport(rc);

		return rc;
	}

	Vector2i physicalScreenToRotatedScreen(int x, int y)
	{
		int mx = x;
		int my = y;

		switch (Renderer::getScreenRotate())
		{
		case 1:
			mx = Renderer::getScreenHeight() - mx;
			std::swap(mx, my);
			break;
		case 2:
			mx = Renderer::getScreenWidth() - mx;
			my = Renderer::getScreenHeight() - my;
			break;
		case 3:
			my = Renderer::getScreenWidth() - my;
			std::swap(mx, my);
			break;
		}

		return Vector2i(mx, my);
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

	std::map<std::string, float> ratios = {   // NOLINT
		{ "4/3", 4.0f / 3.0f },
		{ "16/9", 16.0f / 9.0f },
		{ "16/10", 16.0f / 10.0f },
		{ "16/15", 16.0f / 15.0f },
		{ "21/9", 21.0f / 9.0f },
		{ "1/1", 1 / 1 },   // NOLINT
		{ "2/1", 2.0f / 1.0f },
		{ "3/2", 3.0f / 2.0f },
		{ "3/4", 3.0f / 4.0f },
		{ "4/1", 4.0f / 1.0f },
		{ "9/16", 9.0f / 16.0f },
		{ "5/4", 5.0f / 4.0f },
		{ "6/5", 6.0f / 5.0f },
		{ "7/9", 7.0f / 9.0f },
		{ "8/3", 8.0f / 3.0f },
		{ "8/7", 8.0f / 7.0f },
		{ "19/12", 19.0f / 12.0f },
		{ "19/14", 19.0f / 14.0f },
		{ "30/17", 30.0f / 17.0f },
		{ "32/9", 32.0f / 9.0f }
	};

	std::string getAspectRatio()
	{
		float nearDist = 9999999;
		std::string nearName = "";

		float prop = Renderer::getScreenProportion();

		for (auto ratio : ratios)   // NOLINT
		{
			float dist = abs(prop - ratio.second);
			if (dist < nearDist)
			{
				nearDist = dist;
				nearName = ratio.first;
			}
		}

		return nearName;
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
		auto scale = Settings::getInstance()->getString("MenuFontScale");
		if (!scale.empty())
		{
			auto val = Utils::String::toFloat(scale);
			if (val > 0 && val < 4)
				return val;
		}

		float sz = Math::min(Renderer::getScreenWidth(), Renderer::getScreenHeight());
		if (sz < 320)
			return 1.5f;   // GPI 320x240

		if (sz >= 320 && sz < 720)   // ODROID 480x320;
			return 1.31f;

		return 1.0f;
	}

	float ScreenSettings::fontScale()
	{
		auto scale = Settings::getInstance()->getString("FontScale");
		if (!scale.empty())
		{
			auto val = Utils::String::toFloat(scale);
			if (val > 0 && val < 4)
				return val;
		}

		float sz = Math::min(Renderer::getScreenWidth(), Renderer::getScreenHeight());
		if (sz < 320)
			return 1.5f;   // GPI 320x240

		if (sz >= 320 && sz < 720)   // ODROID 480x320;
			return 1.31f;

		return 1.0f;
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
