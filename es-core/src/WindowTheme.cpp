// Window theme callback.
//
// onThemeChanged() reapplies the window-level elements (background, overlay,
// help bar and splash) when the active theme changes, and keeps the Sinden
// calibration state in sync with the renderer. The callback is deliberately
// cheap: heavy element parsing is left to the individual components.
#include "Window.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "es_rust_window_dispatch.h"
#include "components/BatteryIndicatorComponent.h"
#include "components/ControllerActivityComponent.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/VolumeInfoComponent.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"

void Window::onThemeChanged(const std::shared_ptr<ThemeData>& theme)
{
	for (auto extra : mScreenExtras)
		delete extra;

	mScreenExtras.clear();
	mScreenExtras = ThemeData::makeExtras(theme, "screen", this);

	if (!mScreenExtras.empty())
		es_window_sort_extras(reinterpret_cast<void**>(mScreenExtras.data()), mScreenExtras.size(), [](const void* extra)
		    { return static_cast<const GuiComponent*>(extra)->getZIndex(); });

	if (mBackgroundOverlay)
	{
		mBackgroundOverlay->setImage(ThemeData::getMenuTheme()->Background.fadePath);
		mBackgroundOverlay->setResize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	}

	if (mClock)
	{
		mClock->setFont(Font::get(FONT_SIZE_SMALL));
		mClock->setColor(es_window_clock_color());
		mClock->setOrigin(Vector2f::Zero());
		mClock->setHorizontalAlignment(ALIGN_RIGHT);
		mClock->setVerticalAlignment(ALIGN_TOP);

		const bool hasClock = theme->getElement("screen", "clock", "text") != nullptr;
		const ThemeData::ThemeElement* help = hasClock ? nullptr : theme->getElement("system", "help", "helpsystem");
		const EsWindowClockFallback fallback = es_window_clock_fallback(hasClock, help != nullptr, help != nullptr && help->has("textColor"),
		    help != nullptr && help->has("fontPath"), help != nullptr && help->has("fontSize"));
		if (fallback.useColor)
			mClock->setColor(help->get<unsigned int>("textColor"));
		if (fallback.useFont)
			mClock->setFont(Font::getFromTheme(help, ThemeFlags::ALL, Font::get(FONT_SIZE_MEDIUM)));

		const EsWindowClockPlacement placement = es_window_clock_placement(Renderer::getScreenWidth(), Renderer::getScreenHeight(), mClock->getFont()->getHeight());
		mClock->setPosition(placement.x, placement.y);
		mClock->setSize(placement.width, placement.height);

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
