// Splash screen and early help rendering.
//
// Splash frames are drawn directly through the renderer because the normal
// GUI tree is not ready yet. The same file handles the screenshot request and
// the help bar that must be drawn before the regular render pass.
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

void Window::captureScreenshotIfRequested()
{
	if (!mScreenshotRequested)
		return;

	mScreenshotRequested = false;

	if (!Utils::FileSystem::createDirectory(Paths::getScreenShotPath()))
		LOG(LogWarning) << "Could not create the screenshot directory";

	char stamp[32] = { 0 };
	const std::time_t now = std::time(nullptr);
	std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", std::localtime(&now));

	const std::string name = std::string("ES-") + stamp + ".png";
	const std::string path = Utils::FileSystem::combine(Paths::getScreenShotPath(), name);

	if (Renderer::saveScreenShot(path))
		displayNotificationMessage(_("SCREENSHOT SAVED") + ": " + name);
	else
		displayNotificationMessage(_("SCREENSHOT FAILED"));
}

void Window::renderSplashScreen(std::string text, float percent, float opacity)
{
	if (mSplash == nullptr)
		mSplash = std::make_shared<Splash>(this, getCustomSplashScreenImage());

	mSplash->update(std::move(text), percent);
	mSplash->render(opacity);
}

void Window::renderSplashScreen(float opacity, bool swapBuffers)
{
	if (mSplash != nullptr)
		mSplash->render(opacity, swapBuffers);
}

void Window::closeSplashScreen()
{
	mSplash = nullptr;
}

void Window::renderHelpPromptsEarly(const Transform4x4f& transform, unsigned char opacity)
{
	if (opacity == 255)
		mHelp->render(transform);
	else if (opacity > 0)
	{
		auto previous = mHelp->getOpacity();
		mHelp->setOpacity(opacity);
		mHelp->render(transform);
		mHelp->setOpacity(previous);
	}

	mRenderedHelpPrompts = true;
}
