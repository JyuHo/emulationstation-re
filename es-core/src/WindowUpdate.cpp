// What goes on in the window with the time.
#include "Window.h"

#include "AudioManager.h"
#include "Log.h"
#include "components/AsyncNotificationComponent.h"
#include "components/BatteryIndicatorComponent.h"
#include "components/ControllerActivityComponent.h"
#include "components/TextComponent.h"
#include "components/VolumeInfoComponent.h"
#include "es_rust_window_dispatch.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"

#include <SDL3/SDL_mouse.h>
#include <ctime>

void Window::textInput(const char* text)
{
	if (peekGui())
		peekGui()->textInput(text);
}

void Window::update(int deltaTime)
{
	TextureResource::cleanupVRAM();

	if (es_pointer_wait(&mLastShowCursor, deltaTime))
		SDL_HideCursor();

	TRYCATCH("processPostedFunction", mPosted.run())
	processSongTitleNotifications();
	processNotificationMessages();

	deltaTime = es_rest_advance(&mRest, deltaTime, mFrames.average);

	for (auto extra : mScreenExtras)
		extra->update(deltaTime);

	if (mVolumeInfo)
		mVolumeInfo->update(deltaTime);

	updateStatistics(deltaTime);
	updateClock(deltaTime);

	if (peekGui())
		peekGui()->update(deltaTime);

	if (mScreenSaver)
		mScreenSaver->update(deltaTime);

	if (mControllerActivity)
		mControllerActivity->update(deltaTime);

	if (mBatteryIndicator)
		mBatteryIndicator->update(deltaTime);

	updateAsyncNotifications(deltaTime);
	updateNotificationPopups(deltaTime);

	AudioManager::update(deltaTime);
}

// The statistics and clock guards are decided in Rust (window_dispatch.rs), while the
// formatting of the text and the calls to the renderer stay here.
// What F9 shows
void Window::updateStatistics(int deltaTime)
{
	EsFrames counted = {};
	if (!es_window_update_statistics(&mFrames, deltaTime, Settings::DrawFramerate(), &counted))
		return;

	const auto megabytes = [](size_t bytes)
	{ return static_cast<float>(bytes) / 1024.0f / 1024.0f; };
	const auto drawn = Renderer::getRenderStats();
	const EsStatistics now = {
		megabytes(Font::getTotalMemoryUsage()),
		megabytes(TextureResource::getTotalMemoryUsage(MemoryUsageType::VRAM)),
		megabytes(TextureResource::getTotalMemoryUsage(MemoryUsageType::RAM)),
		megabytes(TextureResource::getTotalMemoryUsage(MemoryUsageType::Estimated)),
		static_cast<size_t>(Settings::getInstance()->getInt("MaxVRAM")),
		static_cast<int32_t>(TextureResource::getQueueSize()),
		drawn.draws,
		drawn.quads,
		drawn.singleQuadDraws,
		drawn.indexedDraws,
	};
	std::string text;
	es_window_statistics(&counted, &now, &text, Utils::RustText::append);
	mFrameDataText = std::unique_ptr<TextCache>(mDefaultFonts[3]->buildTextCache(text, Vector2f(50.f, 50.f), 0xFFFF40FF, 0.0f, ALIGN_LEFT, 1.2f));
}

void Window::updateClock(int deltaTime)
{
	if (!es_window_update_clock(&mRest, deltaTime, Settings::DrawClock(), mClock != nullptr))
		return;

	const time_t now = time(nullptr);
	// Before 2001 the computer has no clock, and no network yet: the time has no value
	if (es_window_clock_year_is_set(localtime(&now)->tm_year))
		mClock->setText(Utils::Time::timeToString(now, Utils::RustText::text(es_window_clock_format(Settings::ClockMode12()))));
}
