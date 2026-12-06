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

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): fixed color table
static std::vector<unsigned int> _gunAimColors = { 0xFFFFFF00, 0xFFFF00FF, 0xFF00FFFF, 0xFF0000FF, 0xFFFF0000, 0xFF00FF00 };

// Main window render pass.
//
// Draws the background, the GUI tree, notifications, the Sinden borders and
// the splash overlay in the order expected by the renderer, then swaps the
// buffers unless a nested GUI requested otherwise.
void Window::render()
{
	Transform4x4f transform = Transform4x4f::Identity();

	mRenderedHelpPrompts = false;

	if (mRenderOnlyTop)
	{
		if (mGuiStack.empty())
			return;

		// Keep the control center visible under its own confirmation dialogs.
		size_t first = mGuiStack.size() - 1;
		if (mGuiStack.size() > 1 &&
		    (mGuiStack.back()->isKindOf<GuiMsgBox>() || mGuiStack.back()->getTag() == "popup"))
			first = mGuiStack.size() - 2;

		for (size_t i = first; i < mGuiStack.size(); ++i)
			mGuiStack[i]->render(transform);

		return;
	}

	// draw only bottom and top of GuiStack (if they are different)
	if (mGuiStack.size())
	{
		auto& bottom = mGuiStack.front();
		auto& top = mGuiStack.back();

		auto renderBackdropBlur = [](GuiComponent* topGui)
		{
			if (!Settings::getInstance()->getBool("MenuBackdropBlur"))
				return;

			if (!topGui->isKindOf<GuiMsgBox>() && topGui->getTag() != "popup")
				return;

			Renderer::postProcessShader(":/shaders/kawase_blur_5pass.glslp", 0, 0,
			    Renderer::getScreenWidth(), Renderer::getScreenHeight(), {});

			Renderer::setMatrix(Transform4x4f::Identity());
			Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x00000050);
		};

		auto menuBackground = ThemeData::getMenuTheme()->Background;

		// Don't render bottom if we have a MenuBackgroundShaderTextureCache
		if (mMenuBackgroundShaderTextureCache == (unsigned int)-1)
			bottom->render(transform);

		if (bottom != top)
		{
			if ((top->getTag() == "GuiLoading") && mGuiStack.size() > 2)
			{
				mBackgroundOverlay->render(transform);
				renderMenuBackgroundShader();

				auto& middle = mGuiStack.at(mGuiStack.size() - 2);
				if (middle != bottom)
					middle->render(transform);

				renderBackdropBlur(top);
				top->render(transform);
			}
			else
			{
				if ((top->isKindOf<GuiMsgBox>() || top->getTag() == "popup") && mGuiStack.size() > 2)
				{
					auto& middle = mGuiStack.at(mGuiStack.size() - 2);
					if (middle != bottom)
						middle->render(transform);
				}

				mBackgroundOverlay->render(transform);
				renderMenuBackgroundShader();

				renderBackdropBlur(top);
				top->render(transform);
			}
		}
		else
			resetMenuBackgroundShader();
	}
	else
		resetMenuBackgroundShader();

	renderSindenBorders();

	if (mGuiStack.size() < 2 || !Renderer::ScreenSettings::fullScreenMenus())
		if (!mRenderedHelpPrompts)
			mHelp->render(transform);

	// FPS overlay
	if (Settings::DrawFramerate() && mFrameDataText)
	{
		Renderer::setMatrix(transform);
		Renderer::drawSolidRectangle(40.f, 45.f, mFrameDataText->metrics.size.x() + 10.f, mFrameDataText->metrics.size.y() + 10.f, 0x00000080, 0xFFFFFF30, 2.0f, 3.0f);

		auto trans = transform;
		trans.translate(1, 1);
		Renderer::setMatrix(trans);

		mFrameDataText->setColor(0x000000FF);
		mDefaultFonts.at(1)->renderTextCache(mFrameDataText.get());
		Renderer::setMatrix(transform);

		mFrameDataText->setColor(0xFFFF40FF);
		mDefaultFonts.at(1)->renderTextCache(mFrameDataText.get());
	}

	// clock
	if (Settings::DrawClock() && mClock && (mGuiStack.size() < 2 || !Renderer::ScreenSettings::fullScreenMenus()))
		mClock->render(transform);

	if (Settings::ShowControllerActivity() && mControllerActivity != nullptr && (mGuiStack.size() < 2 || !Renderer::isSmallScreen()))
		mControllerActivity->render(transform);

	if (mBatteryIndicator != nullptr && (mGuiStack.size() < 2 || !Renderer::ScreenSettings::fullScreenMenus()))
		mBatteryIndicator->render(transform);

	Renderer::setMatrix(transform);

	unsigned int screensaverTime = (unsigned int)Settings::ScreenSaverTime();
	if (mTimeSinceLastInput >= screensaverTime && screensaverTime != 0)
		startScreenSaver();

	// Render notifications
	if (!mRenderScreenSaver)
	{
		for (auto popup : mNotificationPopups)
			popup->render(transform);

		renderAsyncNotifications(transform);
	}

	// Always call the screensaver render function regardless of whether the screensaver is active
	// or not because it may perform a fade on transition
	renderScreenSaver();

	if (!mRenderScreenSaver)
	{
		for (auto extra : mScreenExtras)
			extra->render(transform);
	}

	if (mVolumeInfo && Settings::VolumePopup())
		mVolumeInfo->render(transform);

	if (mTimeSinceLastInput >= screensaverTime && screensaverTime != 0)
	{
		if (mAllowSleep && (!mScreenSaver || mScreenSaver->allowSleep()))
		{
			// go to sleep
			if (mSleeping == false)
			{
				mSleeping = true;
				onSleep();
			}
		}
	}

	// Render calibration dark background & text
	if (mCalibrationText)
	{
		Renderer::setMatrix(transform);
		Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x000000A0);
		mCalibrationText->render(transform);
	}

	// Render guns aims
	auto guns = InputManager::getInstance()->getGuns();
	if (!mRenderScreenSaver && guns.size() && Settings::DrawGunCrosshair())
	{
		auto margin = Renderer::setScreenMargin(0, 0);
		Renderer::setMatrix(Transform4x4f::Identity());

		if (mGunAimTexture == nullptr)
			mGunAimTexture = TextureResource::get(":/gun.png", false, false, true, false);

		if (mGunAimTexture->bind())
		{
			for (auto gun : guns)
			{
				if (gun->isMouse())
				{
					continue;
				}

				if (gun->isLastTickElapsed())
					continue;

				int pointerSize = (Renderer::isVerticalScreen() ? Renderer::getScreenWidth() : Renderer::getScreenHeight()) / 32;

				Vector2f topLeft = { gun->x() - pointerSize, gun->y() - pointerSize };
				Vector2f bottomRight = { gun->x() + pointerSize, gun->y() + pointerSize };

				auto aimColor = guns.size() == 1 ? 0xFFFFFFFF : _gunAimColors[gun->index() % _gunAimColors.size()];

				if (gun->isLButtonDown() || gun->isRButtonDown())
				{
					auto mixIndex = (gun->index() + 3) % _gunAimColors.size();
					auto invertColor = _gunAimColors[mixIndex];

					aimColor = Renderer::mixColors(aimColor, invertColor, 0.5);
				}

				Renderer::Vertex vertices[4];
				vertices[0] = { { topLeft.x(), topLeft.y() }, { 0.0f, 0.0f }, aimColor };
				vertices[1] = { { topLeft.x(), bottomRight.y() }, { 0.0f, 1.0f }, aimColor };
				vertices[2] = { { bottomRight.x(), topLeft.y() }, { 1.0f, 0.0f }, aimColor };
				vertices[3] = { { bottomRight.x(), bottomRight.y() }, { 1.0f, 1.0f }, aimColor };

				Renderer::drawTriangleStrips(&vertices[0], 4);
			}
		}

		Renderer::setScreenMargin(margin.x(), margin.y());
	}
}
