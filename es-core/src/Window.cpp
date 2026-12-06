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
#include <utility>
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

Window::Window()
    : mScreenSaver(nullptr), mRenderScreenSaver(false), mFrameTimeElapsed(0), mFrameCountElapsed(0),
      mAverageDeltaTime(10), mClockElapsed(0), mNormalizeNextUpdate(false), mAllowSleep(true), mSleeping(false), mTimeSinceLastInput(0), mMouseCapture(nullptr), mMenuBackgroundShaderTextureCache(-1)
{
	mTransitionOffset = 0;

	mHelp = new HelpComponent(this);
	mBackgroundOverlay = new ImageComponent(this);
	mBackgroundOverlay->setImage(":/scroll_gradient.png");

	mSplash = nullptr;
	mLastShowCursor = -2;
}

Window::~Window()
{
	resetMenuBackgroundShader();

	for (auto extra : mScreenExtras)
		delete extra;

	delete mBackgroundOverlay;

	// delete all our GUIs
	while (peekGui())
		delete peekGui();

	delete mHelp;
}

void Window::pushGui(GuiComponent* gui)
{
	resetMenuBackgroundShader();

	if (mGuiStack.size() > 0)
	{
		auto& top = mGuiStack.back();
		top->topWindow(false);
	}

	hitTest(-1, -1);

	gui->onShow();
	mGuiStack.push_back(gui);
	gui->updateHelpPrompts();
}

void Window::removeGui(GuiComponent* gui)
{
	resetMenuBackgroundShader();

	if (mMouseCapture == gui)
		mMouseCapture = nullptr;

	for (auto i = mGuiStack.cbegin(); i != mGuiStack.cend(); i++)
	{
		if (*i == gui)
		{
			gui->onHide();
			i = mGuiStack.erase(i);

			if (i == mGuiStack.cend() && mGuiStack.size())   // we just popped the stack and the stack is not empty
			{
				mGuiStack.back()->updateHelpPrompts();
				mGuiStack.back()->topWindow(true);
			}

			return;
		}
	}
}

GuiComponent* Window::peekGui()
{
	if (mGuiStack.size() == 0)
		return NULL;

	return mGuiStack.back();
}

void Window::normalizeNextUpdate()
{
	mNormalizeNextUpdate = true;
}

bool Window::getAllowSleep()
{
	return mAllowSleep;
}

void Window::setAllowSleep(bool sleep)
{
	mAllowSleep = sleep;
}

std::string Window::getCustomSplashScreenImage()
{
	std::string alternateSplashScreen = Settings::getInstance()->getString("AlternateSplashScreen");
	if (alternateSplashScreen != "" && Utils::FileSystem::exists(alternateSplashScreen))
		return alternateSplashScreen;
	return DEFAULT_SPLASH_IMAGE;
}

void Window::setCustomSplashScreen(const std::string& imagePath, std::string customText, IBindable* bindable)
{
	if (Settings::getInstance()->getBool("HideWindow"))
		return;

	if (!Utils::FileSystem::exists(imagePath))
		mSplash = std::make_shared<Splash>(this, getCustomSplashScreenImage(), false, bindable);
	else
		mSplash = std::make_shared<Splash>(this, imagePath, false, bindable);

	mSplash->update(std::move(customText));
}

void Window::setReloadGamelistsCallback(const std::function<void()>& func)
{
	mReloadGamelistsCallback = func;
}
