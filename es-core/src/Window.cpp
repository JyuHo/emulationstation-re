#include "Window.h"

#include "Splash.h"
#include "es_rust_window_storage.h"
#include "components/HelpComponent.h"
#include "components/ImageComponent.h"
#include "es_rust_window_dispatch.h"
#include "es_rust_window_notifications.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <algorithm>
#include <utility>

Window::Window()
    : mScreenSaver(nullptr), mRenderScreenSaver(false), mWindowNotifications(es_window_notifications_new()), mMouseCapture(nullptr),
      mMenuBackgroundShaderTextureCache(-1)
{
	mHelp = new HelpComponent(this);
	mBackgroundOverlay = new ImageComponent(this);
	mBackgroundOverlay->setImage(":/scroll_gradient.png");

	mSplash = nullptr;
	mLastShowCursor = -2;
}

Window::~Window()
{
	{
		std::lock_guard<std::mutex> lock(mStorageDispatch->mutex);
		mStorageDispatch->alive = false;
	}
	unregisterPostedFunctions(this);

	resetMenuBackgroundShader();

	for (auto extra : mScreenExtras)
		delete extra;

	delete mBackgroundOverlay;

	// delete all our GUIs
	while (peekGui())
		delete peekGui();

	if (mStorageState != nullptr)
	{
		es_window_storage_free(mStorageState);
		mStorageState = nullptr;
	}

	delete mHelp;

	es_window_notifications_free(mWindowNotifications);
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
	mRest.isNextShort = true;
}

std::string Window::getCustomSplashScreenImage()
{
	const std::string alternateSplashScreen = Settings::getInstance()->getString("AlternateSplashScreen");
	if (es_window_use_alternate_splash(Utils::RustText::view(alternateSplashScreen), nullptr, [](void*, EsText path)
	        { return Utils::FileSystem::exists(Utils::RustText::text(path)); }))
		return alternateSplashScreen;
	return DEFAULT_SPLASH_IMAGE;
}

void Window::setCustomSplashScreen(const std::string& imagePath, std::string customText, IBindable* bindable)
{
	const EsCustomSplash choice = es_window_custom_splash(Settings::getInstance()->getBool("HideWindow"), Utils::RustText::view(imagePath), nullptr,
	    [](void*, EsText path)
	    { return Utils::FileSystem::exists(Utils::RustText::text(path)); });
	if (choice == ES_CUSTOM_SPLASH_HIDDEN)
		return;

	if (choice == ES_CUSTOM_SPLASH_USE_IMAGE)
		mSplash = std::make_shared<Splash>(this, imagePath, false, bindable);
	else
		mSplash = std::make_shared<Splash>(this, getCustomSplashScreenImage(), false, bindable);

	mSplash->update(std::move(customText));
}

void Window::setReloadGamelistsCallback(const std::function<void()>& func)
{
	mReloadGamelistsCallback = func;
	if (mStorageState != nullptr)
		es_window_storage_set_reload_callback(mStorageState, static_cast<bool>(mReloadGamelistsCallback));
}
