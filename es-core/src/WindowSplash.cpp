// Splash screen and early help rendering.
//
// Splash frames are drawn directly through the renderer because the normal
// GUI tree is not ready yet. The same file handles the screenshot request and
// the help bar that must be drawn before the regular render pass.
#include "Window.h"

#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "Splash.h"
#include "components/HelpComponent.h"
#include "es_rust_window_dispatch.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <ctime>
#include <utility>

void Window::captureScreenshotIfRequested()
{
	if (!es_window_take_screenshot_request(&mScreenshotRequested))
		return;

	if (!Utils::FileSystem::createDirectory(Paths::getScreenShotPath()))
		LOG(LogWarning) << "Could not create the screenshot directory";

	const std::time_t now = std::time(nullptr);
	const std::tm* local = std::localtime(&now);
	const EsDate date = { local->tm_year, local->tm_mon, local->tm_mday, local->tm_hour, local->tm_min, local->tm_sec };

	std::string name, path, message;
	es_window_screenshot_name(date, &name, Utils::RustText::append);
	es_window_screenshot_path(Utils::RustText::view(Paths::getScreenShotPath()), date, &path, Utils::RustText::append);

	const bool saved = Renderer::saveScreenShot(path);
	es_window_screenshot_message(saved, Utils::RustText::view(name), Utils::RustText::view(_("SCREENSHOT SAVED")),
	    Utils::RustText::view(_("SCREENSHOT FAILED")), &message, Utils::RustText::append);
	displayNotificationMessage(message);
}

void Window::renderSplashScreen(std::string text, float percent, float opacity)
{
	if (es_window_splash_create(mSplash != nullptr))
		mSplash = std::make_shared<Splash>(this, getCustomSplashScreenImage());
	mSplash->update(std::move(text), percent);
	mSplash->render(opacity);
}

void Window::renderSplashScreen(float opacity, bool swapBuffers)
{
	if (es_window_splash_render(mSplash != nullptr))
		mSplash->render(opacity, swapBuffers);
}

void Window::closeSplashScreen()
{
	if (es_window_splash_close(mSplash != nullptr))
		mSplash = nullptr;
}

void Window::renderHelpPromptsEarly(const Transform4x4f& transform, unsigned char opacity)
{
	const EsEarlyHelpPlan plan = es_window_early_help(opacity);
	if (plan.action == ES_EARLY_HELP_NORMAL)
		mHelp->render(transform);
	else if (plan.action == ES_EARLY_HELP_WITH_OPACITY)
	{
		auto previous = mHelp->getOpacity();
		mHelp->setOpacity(opacity);
		mHelp->render(transform);
		mHelp->setOpacity(previous);
	}
	mRenderedHelpPrompts = plan.renderedPrompts;
}
