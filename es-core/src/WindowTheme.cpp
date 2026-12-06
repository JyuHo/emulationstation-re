// Window theme callback.
//
// onThemeChanged() reapplies the window-level elements (background, overlay,
// help bar and splash) when the active theme changes, and keeps the Sinden
// calibration state in sync with the renderer. The callback is deliberately
// cheap: heavy element parsing is left to the individual components.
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

void Window::onThemeChanged(const std::shared_ptr<ThemeData>& theme)
{
	for (auto extra : mScreenExtras)
		delete extra;

	mScreenExtras.clear();
	mScreenExtras = ThemeData::makeExtras(theme, "screen", this);

	std::stable_sort(mScreenExtras.begin(), mScreenExtras.end(), [](GuiComponent* a, GuiComponent* b)
	    { return b->getZIndex() > a->getZIndex(); });

	if (mBackgroundOverlay)
	{
		mBackgroundOverlay->setImage(ThemeData::getMenuTheme()->Background.fadePath);
		mBackgroundOverlay->setResize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	}

	if (mClock)
	{
		mClock->setFont(Font::get(FONT_SIZE_SMALL));
		mClock->setColor(0x777777FF);
		mClock->setOrigin(Vector2f::Zero());
		mClock->setHorizontalAlignment(ALIGN_RIGHT);
		mClock->setVerticalAlignment(ALIGN_TOP);

		// if clock element does not exist in screen view -> <view name="screen"><text name="clock">
		// skin it from system.helpsystem -> <view name="system"><helpsystem name="help"> )
		if (!theme->getElement("screen", "clock", "text"))
		{
			auto elem = theme->getElement("system", "help", "helpsystem");
			if (elem && elem->has("textColor"))
				mClock->setColor(elem->get<unsigned int>("textColor"));

			if (elem && (elem->has("fontPath") || elem->has("fontSize")))
				mClock->setFont(Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_MEDIUM)));
		}

		mClock->setPosition(Renderer::getScreenWidth() * 0.94, Renderer::getScreenHeight() * 0.9965 - mClock->getFont()->getHeight());
		mClock->setSize(Renderer::getScreenWidth() * 0.05, 0);

		mClock->applyTheme(theme, "screen", "clock", ThemeFlags::ALL ^ (ThemeFlags::TEXT));
	}

	if (mControllerActivity)
		mControllerActivity->applyTheme(theme, "screen", "controllerActivity", ThemeFlags::ALL ^ (ThemeFlags::TEXT));

	if (mBatteryIndicator)
		mBatteryIndicator->applyTheme(theme, "screen", "batteryIndicator", ThemeFlags::ALL);

	mVolumeInfo = std::make_shared<VolumeInfoComponent>(this);
}

void Window::setGunCalibrationState(bool isCalibrating)
{
	if (isCalibrating)
	{
		if (mCalibrationText == nullptr)
		{
			mCalibrationText = std::make_shared<TextComponent>(this);
			mCalibrationText->setText(_("CALIBRATING GUN\nFire on targets to calibrate"));
			mCalibrationText->setFont(Font::get(FONT_SIZE_MEDIUM));
			mCalibrationText->setHorizontalAlignment(ALIGN_CENTER);
			mCalibrationText->setVerticalAlignment(ALIGN_CENTER);
			mCalibrationText->setPosition(0.0f, 0.0f);
			mCalibrationText->setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight() / 2.1f);
			mCalibrationText->setColor(0xFFFFFFFF);
			mCalibrationText->setGlowSize(1);
			mCalibrationText->setGlowColor(0x00000040);
		}
	}
	else
		mCalibrationText = nullptr;
}
