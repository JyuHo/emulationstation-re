// What the window draws, in its order.
#include "Window.h"

#include "InputManager.h"
#include "Scripting.h"
#include "ThemeData.h"
#include "components/AsyncNotificationComponent.h"
#include "components/BatteryIndicatorComponent.h"
#include "components/ControllerActivityComponent.h"
#include "components/HelpComponent.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/VolumeInfoComponent.h"
#include "es_rust_window_dispatch.h"
#include "guis/GuiInfoPopup.h"
#include "guis/GuiMsgBox.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"

#include <algorithm>
#include <iterator>
#include <utility>

std::vector<EsPage> Window::pages() const
{
	std::vector<EsPage> pages;
	std::ranges::transform(mGuiStack, std::back_inserter(pages), [](GuiComponent* gui)
	    { return es_window_page(gui->isKindOf<GuiMsgBox>(), gui->getTag() == "popup", gui->getTag() == "GuiLoading"); });
	return pages;
}

void Window::render()
{
	const Transform4x4f transform = Transform4x4f::Identity();

	mRenderedHelpPrompts = false;

	if (mRenderOnlyTop)
	{
		const auto all = pages();
		for (size_t i = es_window_first_over_game({ all.data(), all.size() }); i < mGuiStack.size(); ++i)
			mGuiStack[i]->render(transform);
		return;
	}

	renderPages();
	renderGunBorders();

	// What to draw over the pages and the window chrome, and which extras are visible, is
	// decided by es_rust_window_dispatch.h (window_dispatch.rs) from the window state.
	const EsRenderPlan plan = es_window_render_plan(mGuiStack.size(), Renderer::ScreenSettings::fullScreenMenus(), Renderer::isSmallScreen(),
	    Settings::DrawFramerate(), mFrameDataText != nullptr, Settings::DrawClock(), mClock != nullptr, Settings::ShowControllerActivity(),
	    mControllerActivity != nullptr, mRenderedHelpPrompts, mBatteryIndicator != nullptr);
	if (plan.help)
		mHelp->render(transform);

	if (plan.statistics)
		renderStatistics();

	if (plan.clock)
		mClock->render(transform);

	if (plan.controllerActivity)
		mControllerActivity->render(transform);

	if (plan.battery)
		mBatteryIndicator->render(transform);

	Renderer::setMatrix(transform);

	const auto screensaverTime = static_cast<unsigned int>(Settings::ScreenSaverTime());
	if (es_rest_is_long(&mRest, screensaverTime))
		startScreenSaver();

	// The overlay plan decides which elements are drawn after the screensaver update.
	const EsRenderOverlayPlan overlay = es_window_render_overlay_plan(mRenderScreenSaver, mVolumeInfo != nullptr, Settings::VolumePopup(),
	    mCalibrationText != nullptr, !InputManager::getInstance()->getGuns().empty(), Settings::DrawGunCrosshair());
	if (overlay.notifications)
	{
		for (auto& entry : mNotificationPopups)
			entry.second->render(transform);

		renderAsyncNotifications(transform);
	}

	// Even if it is not there: it can fade out
	if (overlay.renderScreenSaver)
		renderScreenSaver();

	if (overlay.screenExtras)
		for (auto extra : mScreenExtras)
			extra->render(transform);

	if (overlay.volume)
		mVolumeInfo->render(transform);

	if (es_window_render_sleep(&mRest, screensaverTime, mScreenSaver != nullptr, mScreenSaver, [](void* saver) noexcept
	        { return static_cast<Window::ScreenSaver*>(saver)->allowSleep(); }))
		Scripting::fireEvent("sleep");

	if (overlay.calibration)
	{
		Renderer::setMatrix(transform);
		Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x000000A0);
		mCalibrationText->render(transform);
	}

	if (overlay.gunAims)
		renderGunAims();
}

// Only the first page and the last one, with the shade between them. A small page leaves the one below visible
void Window::renderPages()
{
	const auto all = pages();
	std::vector<std::pair<EsLayer, size_t>> layers;
	es_window_layers({ all.data(), all.size() }, mMenuBackgroundShaderTextureCache != (unsigned int)-1, &layers, [](void* out, EsLayer layer, size_t page)
	    { static_cast<decltype(layers)*>(out)->emplace_back(layer, page); });

	const Transform4x4f transform = Transform4x4f::Identity();
	for (const auto& [layer, page] : layers)
	{
		switch (layer)
		{
		case EsLayer::Page:
			mGuiStack[page]->render(transform);
			break;
		case EsLayer::Shade:
			mBackgroundOverlay->render(transform);
			renderMenuBackgroundShader();
			break;
		case EsLayer::Blur:
			renderBlur();
			break;
		case EsLayer::NoShade:
			resetMenuBackgroundShader();
			break;
		}
	}
}

void Window::renderBlur()
{
	if (!es_window_blur_enabled(Settings::getInstance()->getBool("MenuBackdropBlur")))
		return;

	const int width = Renderer::getScreenWidth(), height = Renderer::getScreenHeight();
	Renderer::postProcessShader(":/shaders/kawase_blur_5pass.glslp", 0, 0, width, height, {});
	Renderer::setMatrix(Transform4x4f::Identity());
	Renderer::drawRect(0, 0, width, height, 0x00000050);
}

// The text of F9, with its shadow
void Window::renderStatistics()
{
	const Transform4x4f transform = Transform4x4f::Identity();
	const auto& size = mFrameDataText->metrics.size;
	Renderer::setMatrix(transform);
	Renderer::drawSolidRectangle(40.f, 45.f, size.x() + 10.f, size.y() + 10.f, 0x00000080, 0xFFFFFF30, 2.0f, 3.0f);

	auto shadow = transform;
	shadow.translate(1, 1);
	Renderer::setMatrix(shadow);
	mFrameDataText->setColor(0x000000FF);
	mDefaultFonts.at(1)->renderTextCache(mFrameDataText.get());

	Renderer::setMatrix(transform);
	mFrameDataText->setColor(0xFFFF40FF);
	mDefaultFonts.at(1)->renderTextCache(mFrameDataText.get());
}
