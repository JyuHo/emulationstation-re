#include "Window.h"

#include "components/HelpComponent.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "InputManager.h"
#include "Log.h"
#include "Scripting.h"
#include <algorithm>
#include <iomanip>
#include "guis/GuiInfoPopup.h"
#include "SystemConf.h"
#include "LocaleES.h"
#include "AudioManager.h"
#include <SDL3/SDL_events.h>
#include "ThemeData.h"
#include <mutex>
#include "components/AsyncNotificationComponent.h"
#include "components/ControllerActivityComponent.h"
#include "components/BatteryIndicatorComponent.h"
#include "guis/GuiMsgBox.h"
#include "components/VolumeInfoComponent.h"
#include "Splash.h"
#include "PowerSaver.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include <ctime>
#include <SDL3/SDL_timer.h>
#include "Paths.h"
#include <thread>
#include "../es-app/src/ApiSystem.h"
#include "utils/StringUtil.h"

void Window::renderSindenBorders()
{
	bool drawGunBorders = false;

	for (auto gun : InputManager::getInstance()->getGuns())
		if (gun->needBorders())
			drawGunBorders = true;

	// normal (default) : draw borders when required
	// hidden : the border are not displayed (assume that there are provided by an other way like bezels)
	// force  : force even if no gun requires it (or even no gun at all)
	// gameonly : borders are not visible in es, just in game (for boards having a sinden gun alway plugged in)
	auto bordersMode = SystemConf::getInstance()->get("controllers.guns.bordersmode");
	if (drawGunBorders)
		if (bordersMode == "hidden" || bordersMode == "gameonly")
			drawGunBorders = false;

	if (!drawGunBorders)
		if (bordersMode == "force")
			// SETTING FOR DEBUGGING BORDERS
			drawGunBorders = true;

	if (drawGunBorders && !mRenderScreenSaver)
	{
		int outerBorderWidth = ceil(Renderer::getScreenWidth() * 0.00f);
		int innerBorderWidth = ceil(Renderer::getScreenWidth() * 0.02f);

		// sinden.bordersize=thin/big/medium
		auto bordersize = SystemConf::getInstance()->get("controllers.guns.borderssize");
		if (bordersize == "thin")
		{
			outerBorderWidth = ceil(Renderer::getScreenWidth() * 0.00f);
			innerBorderWidth = ceil(Renderer::getScreenWidth() * 0.01f);
		}
		else if (bordersize == "big")
		{
			outerBorderWidth = ceil(Renderer::getScreenWidth() * 0.01f);
			innerBorderWidth = ceil(Renderer::getScreenWidth() * 0.02f);
		}

		Renderer::setScreenMargin(0, 0);
		Renderer::setMatrix(Transform4x4f::Identity());

		const unsigned int outerBorderColor = 0x000000FF;
		unsigned int innerBorderColor = 0xFFFFFFFF;

		auto bordersColor = SystemConf::getInstance()->get("controllers.guns.borderscolor");
		if (bordersColor == "red")
			innerBorderColor = 0xFF0000FF;
		if (bordersColor == "green")
			innerBorderColor = 0x00FF00FF;
		if (bordersColor == "blue")
			innerBorderColor = 0x0000FFFF;
		if (bordersColor == "white")
			innerBorderColor = 0xFFFFFFFF;

		int borderWidth = 0;
		int borderOffset = 0;

		std::string bordersRatio = SystemConf::getInstance()->get("controllers.guns.bordersratio");
		if (bordersRatio == "4:3")
		{
			borderWidth = Renderer::getScreenHeight() / 3 * 4;
			borderOffset = (Renderer::getScreenWidth() - borderWidth) / 2;
		}
		else
		{
			borderWidth = Renderer::getScreenWidth();
			borderOffset = 0;
		}

		// outer border
		Renderer::drawRect(borderOffset, 0, borderWidth, outerBorderWidth, outerBorderColor);
		Renderer::drawRect(borderOffset + borderWidth - outerBorderWidth, 0, outerBorderWidth, Renderer::getScreenHeight(), outerBorderColor);
		Renderer::drawRect(borderOffset, Renderer::getScreenHeight() - outerBorderWidth, borderWidth, outerBorderWidth, outerBorderColor);
		Renderer::drawRect(borderOffset, 0, outerBorderWidth, Renderer::getScreenHeight(), outerBorderColor);

		// inner border
		Renderer::drawRect(borderOffset + outerBorderWidth, outerBorderWidth, borderWidth - outerBorderWidth * 2, innerBorderWidth, innerBorderColor);
		Renderer::drawRect(borderOffset + borderWidth - outerBorderWidth - innerBorderWidth, outerBorderWidth, innerBorderWidth, Renderer::getScreenHeight() - outerBorderWidth * 2, innerBorderColor);
		Renderer::drawRect(borderOffset + outerBorderWidth, Renderer::getScreenHeight() - outerBorderWidth - innerBorderWidth, borderWidth - outerBorderWidth * 2, innerBorderWidth, innerBorderColor);
		Renderer::drawRect(borderOffset + outerBorderWidth, outerBorderWidth, innerBorderWidth, Renderer::getScreenHeight() - outerBorderWidth * 2, innerBorderColor);

		Renderer::setScreenMargin(borderOffset + outerBorderWidth + innerBorderWidth, outerBorderWidth + innerBorderWidth);
		Renderer::setMatrix(Transform4x4f::Identity());
	}
	else
		Renderer::setScreenMargin(0, 0);
}

void Window::renderMenuBackgroundShader()
{
	auto menuBackground = ThemeData::getMenuTheme()->Background;

	const Renderer::ShaderInfo& info = menuBackground.shader;
	if (!info.path.empty())
	{
		if (mMenuBackgroundShaderTextureCache == (unsigned int)-1)
			Renderer::postProcessShader(info.path, 0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), info.parameters, &mMenuBackgroundShaderTextureCache);

		if (mMenuBackgroundShaderTextureCache != (unsigned int)-1)
		{
			Renderer::bindTexture(mMenuBackgroundShaderTextureCache);
			Renderer::setMatrix(Transform4x4f::Identity());

			int w = Renderer::getScreenWidth();
			int h = Renderer::getScreenHeight();

			Renderer::Vertex vertices[4];
			vertices[0] = { { (float)0, (float)0 }, { 0.0f, 1.0f }, 0xFFFFFFFF };
			vertices[1] = { { (float)0, (float)0 + h }, { 0.0f, 0.0f }, 0xFFFFFFFF };
			vertices[2] = { { (float)0 + w, (float)0 }, { 1.0f, 1.0f }, 0xFFFFFFFF };
			vertices[3] = { { (float)0 + w, (float)0 + h }, { 1.0f, 0.0f }, 0xFFFFFFFF };

			Renderer::drawTriangleStrips(&vertices[0], 4, Renderer::Blend::ONE, Renderer::Blend::ONE);
			Renderer::bindTexture(0);
		}
	}
	else
		resetMenuBackgroundShader();
}

void Window::resetMenuBackgroundShader()
{
	if (mMenuBackgroundShaderTextureCache != (unsigned int)-1)
	{
		Renderer::destroyTexture(mMenuBackgroundShaderTextureCache);
		mMenuBackgroundShaderTextureCache = -1;
	}
}
