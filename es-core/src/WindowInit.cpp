#include "Window.h"

#include "ControllerMotion.h"
#include "InputManager.h"
#include "Log.h"
#include "es_rust_window_dispatch.h"
#include "components/BatteryIndicatorComponent.h"
#include "components/ControllerActivityComponent.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/VolumeInfoComponent.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"
#include "utils/FileSystemUtil.h"

bool Window::init(bool initRenderer, bool initInputManager)
{
	LOG(LogInfo) << "Window::init";

	if (initRenderer)
	{
		if (!Renderer::init())
		{
			LOG(LogError) << "Renderer failed to initialize!";
			return false;
		}
	}
	else
		Renderer::activateWindow();

	if (initInputManager)
		InputManager::getInstance()->init();

	ResourceManager::getInstance()->reloadAll();

	// keep a reference to the default fonts, so they don't keep getting destroyed/recreated
	if (mDefaultFonts.empty())
	{
		mDefaultFonts.push_back(Font::get(FONT_SIZE_SMALL));
		mDefaultFonts.push_back(Font::get(FONT_SIZE_MEDIUM));
		mDefaultFonts.push_back(Font::get(FONT_SIZE_LARGE));
		mDefaultFonts.push_back(Font::get(FONT_SIZE_MINI));
	}

	mBackgroundOverlay->setImage(":/scroll_gradient.png");
	mBackgroundOverlay->setResize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	if (mClock == nullptr)
	{
		mClock = std::make_shared<TextComponent>(this);
		mClock->setFont(Font::get(FONT_SIZE_SMALL));
		mClock->setHorizontalAlignment(ALIGN_RIGHT);
		mClock->setVerticalAlignment(ALIGN_TOP);
		const EsWindowClockPlacement placement = es_window_clock_placement(Renderer::getScreenWidth(), Renderer::getScreenHeight(), Font::get(FONT_SIZE_SMALL)->getHeight());
		mClock->setPosition(placement.x, placement.y);
		mClock->setSize(placement.width, placement.height);
		mClock->setColor(es_window_clock_color());
	}

	if (mControllerActivity == nullptr)
		mControllerActivity = std::make_shared<ControllerActivityComponent>(this);

	if (mBatteryIndicator == nullptr)
		mBatteryIndicator = std::make_shared<BatteryIndicatorComponent>(this);

	if (mVolumeInfo == nullptr)
		mVolumeInfo = std::make_shared<VolumeInfoComponent>(this);
	else
		mVolumeInfo->reset();

	// update our help because font sizes probably changed
	if (peekGui())
		peekGui()->updateHelpPrompts();

	return true;
}

void Window::reactivateGui()
{
	for (auto extra : mScreenExtras)
		extra->onShow();

	for (auto i = mGuiStack.cbegin(); i != mGuiStack.cend(); i++)
		(*i)->onShow();

	if (peekGui())
		peekGui()->updateHelpPrompts();
}

void Window::deinit(bool deinitRenderer)
{
	resetMenuBackgroundShader();

	// The splash restores vsync in its destructor: release it while the renderer is still alive.
	closeSplashScreen();

	for (auto extra : mScreenExtras)
		extra->onHide();

	// Hide all GUI elements on uninitialisation - this disable
	for (auto i = mGuiStack.cbegin(); i != mGuiStack.cend(); i++)
		(*i)->onHide();

	if (deinitRenderer)
	{
		ControllerMotion::getInstance()->deinit();
		InputManager::getInstance()->deinit();
	}

	TextureResource::clearQueue();
	ResourceManager::getInstance()->unloadAll();

	if (deinitRenderer)
		Renderer::deinit();
}
