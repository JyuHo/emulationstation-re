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

void Window::textInput(const char* text)
{
	if (peekGui())
		peekGui()->textInput(text);
}

void Window::update(int deltaTime)
{
	TextureResource::cleanupVRAM();

	if (mLastShowCursor >= 0)
	{
		mLastShowCursor += deltaTime;
		if (mLastShowCursor > 5000)
		{
			SDL_HideCursor();
			mLastShowCursor = -1;
		}
	}

	TRYCATCH("processPostedFunction", mPosted.run())
	processSongTitleNotifications();
	processNotificationMessages();

	if (mNormalizeNextUpdate)
	{
		mNormalizeNextUpdate = false;
		if (deltaTime > mAverageDeltaTime)
			deltaTime = mAverageDeltaTime;
	}

	for (auto extra : mScreenExtras)
		extra->update(deltaTime);

	if (mVolumeInfo)
		mVolumeInfo->update(deltaTime);

	mFrameTimeElapsed += deltaTime;
	mFrameCountElapsed++;
	if (mFrameTimeElapsed > 250)
	{
		mAverageDeltaTime = mFrameTimeElapsed / mFrameCountElapsed;

		if (Settings::DrawFramerate())
		{
			std::stringstream ss;

			// fps
			ss << std::fixed << std::setprecision(1) << (1000.0f * (float)mFrameCountElapsed / (float)mFrameTimeElapsed) << "fps, ";
			ss << std::fixed << std::setprecision(2) << ((float)mFrameTimeElapsed / (float)mFrameCountElapsed) << "ms";

			// vram
			float textureVramUsageMb = TextureResource::getTotalMemoryUsage(MemoryUsageType::VRAM) / 1024.0f / 1024.0f;
			float textureKnownUsageMb = TextureResource::getTotalMemoryUsage(MemoryUsageType::Estimated) / 1024.0f / 1024.0f;
			float textureCacheUsageMb = TextureResource::getTotalMemoryUsage(MemoryUsageType::RAM) / 1024.0f / 1024.0f;
			float fontVramUsageMb = Font::getTotalMemoryUsage() / 1024.0f / 1024.0f;
			size_t max_texture = Settings::getInstance()->getInt("MaxVRAM");

			int queueSize = TextureResource::getQueueSize();

			ss << "\nFont VRAM: " << fontVramUsageMb << " Tex VRAM: " << textureVramUsageMb << " Cached Tex RAM: " << textureCacheUsageMb << " Known Tex: " << textureKnownUsageMb << " Max VRAM: " << max_texture << " Queued : " << queueSize;

			const Renderer::RenderStats stats = Renderer::getRenderStats();
			ss << "\nDraws: " << stats.draws << " Quads: " << stats.quads << " (single " << stats.singleQuadDraws << ", indexed " << stats.indexedDraws << ")";

			mFrameDataText = std::unique_ptr<TextCache>(mDefaultFonts[3]->buildTextCache(ss.str(), Vector2f(50.f, 50.f), 0xFFFF40FF, 0.0f, ALIGN_LEFT, 1.2f));
		}

		mFrameTimeElapsed = 0;
		mFrameCountElapsed = 0;
	}

	/* draw the clock */
	if (Settings::DrawClock() && mClock)
	{
		mClockElapsed -= deltaTime;
		if (mClockElapsed <= 0)
		{
			time_t clockNow = time(nullptr);
			struct tm clockTstruct = *localtime(&clockNow);

			if (clockTstruct.tm_year > 100)
			{
				// Display the clock only if year is more than 1900+100 ; rpi have no internal clock and out of the networks, the date time information has no value
				// Visit http://en.cppreference.com/w/cpp/chrono/c/strftime for more information about date/time format

				std::string clockBuf;
				if (Settings::ClockMode12())
					clockBuf = Utils::Time::timeToString(clockNow, "%I:%M %p");
				else
					clockBuf = Utils::Time::timeToString(clockNow, "%H:%M");

				mClock->setText(clockBuf);
			}

			mClockElapsed = 1000;   // next update in 1000ms
		}
	}

	mTimeSinceLastInput += deltaTime;

	if (peekGui())
		peekGui()->update(deltaTime);

	// Update the screensaver
	if (mScreenSaver)
		mScreenSaver->update(deltaTime);

	// update pads
	if (mControllerActivity)
		mControllerActivity->update(deltaTime);

	if (mBatteryIndicator)
		mBatteryIndicator->update(deltaTime);

	updateAsyncNotifications(deltaTime);
	updateNotificationPopups(deltaTime);

	AudioManager::update(deltaTime);
}
