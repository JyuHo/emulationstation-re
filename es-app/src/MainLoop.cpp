// Event loop and shutdown of EmulationStation: the loop waits for SDL events, paces the frames
// according to the FPS limit and the on-demand renderer, and the shutdown stops every background
// worker before releasing the window.
#include "MainInternal.h"

#include "ApiSystem.h"
#include "AudioManager.h"
#include "CollectionSystemManager.h"
#include "InputManager.h"
#include "LocaleES.h"
#include "Log.h"
#include "MameNames.h"
#include "PowerSaver.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "SystemScreenSaver.h"
#include "ThreadedHasher.h"
#include "watchers/WatchersManager.h"
#include "Window.h"
#include "romm/RommMediaCache.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommSync.h"
#include "scrapers/ThreadedScraper.h"
#include "utils/Platform.h"
#include "versus/VersusNews.h"
#include "versus/VersusWait.h"
#include "views/ViewController.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_timer.h>
#include <string>

// The loop waits on SDL with the screen saver timeout, or polls when nothing is scheduled. A frame
// is only drawn when the on-demand renderer says it changed or a screenshot was requested; the FPS
// limit then sleeps the remainder of the frame, which keeps a skipped frame from spinning.
void runMainLoop(Window& window, SystemScreenSaver& screensaver)
{
	int lastTime = SDL_GetTicks();
	int ps_time = SDL_GetTicks();

	bool running = true;

	while (running)
	{
		SDL_Event event;

		int screenSaverTimeout = screensaver.getNextUpdateTimeout();
		bool screenSaverWait = screenSaverTimeout > 0;

		bool ps_standby =
		    !screenSaverWait &&
		    PowerSaver::getState() &&
		    (int)SDL_GetTicks() - ps_time > PowerSaver::getMode();

		int eventResult;

		if (screenSaverWait)
			eventResult = SDL_WaitEventTimeout(&event, screenSaverTimeout);
		else if (ps_standby)
			eventResult = SDL_WaitEventTimeout(&event, PowerSaver::getTimeout());
		else
			eventResult = SDL_PollEvent(&event);

		if (eventResult)
		{
			// PowerSaver can push events to exit SDL_WaitEventTimeout immediatly
			// Reset this event's state
			TRYCATCH("resetRefreshEvent", PowerSaver::resetRefreshEvent());

			do
			{

				TRYCATCH("InputManager::parseEvent", InputManager::getInstance()->parseEvent(event, &window));

				if (event.type == SDL_EVENT_WINDOW_RESIZED && Settings::getInstance()->getBool("Windowed"))
				{
					if (Renderer::onScreenSizeChanged(event.window.data1, event.window.data2))
					{
						Renderer::setWindowResizable(false);

						window.closeSplashScreen();

						while (window.peekGui() && window.peekGui() != ViewController::get())
							delete window.peekGui();

						ViewController::get()->reloadAll(&window);
						window.closeSplashScreen();

						Renderer::setWindowResizable(true);
					}
				}

				if (event.type == SDL_EVENT_QUIT)
					running = false;

				// The compositor may have dropped what was on screen
				if (event.type == SDL_EVENT_WINDOW_EXPOSED || event.type == SDL_EVENT_WINDOW_SHOWN ||
				    event.type == SDL_EVENT_WINDOW_RESTORED || event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
					Renderer::invalidateFrame();
			} while (SDL_PollEvent(&event));

			// check guns
			InputManager::getInstance()->updateGuns(&window);

			// triggered if exiting from SDL_WaitEvent due to event
			if (ps_standby || (screenSaverWait && !screensaver.isScreenSaverActive()))
				// show as if continuing from last event
				lastTime = SDL_GetTicks();

			// reset counter
			ps_time = SDL_GetTicks();
		}
		else if (ps_standby == false)
		{
			// check guns
			InputManager::getInstance()->updateGuns(&window);

			if (screenSaverWait)
				ps_time = SDL_GetTicks();

			// If exitting SDL_WaitEventTimeout due to timeout. Trail considering
			// timeout as an event
			//	ps_time = SDL_GetTicks();
		}

		if (window.isSleeping())
		{
			lastTime = SDL_GetTicks();
			SDL_Delay(1);   // this doesn't need to be accurate, we're just giving up our CPU time until something wakes us up
			continue;
		}

		int curTime = SDL_GetTicks();
		int deltaTime = curTime - lastTime;
		lastTime = curTime;

		// cap deltaTime if it ever goes negative
		if (deltaTime < 0)
			deltaTime = 1000;

		TRYCATCH("Window.update", window.update(deltaTime))

		// Walk the frame once without the GPU and only draw it when it differs from the one on screen
		bool drawFrame = true;
		if (Settings::getInstance()->getBool("RenderOnDemand"))
		{
			// A frame already known to be dirty is drawn directly; probing it first would
			// traverse the whole GUI a second time for nothing.
			if (Renderer::beginFrameProbe())
			{
				TRYCATCH("Window.render", window.render())
				drawFrame = Renderer::endFrameProbe();
			}
		}

		// F12 must capture a fresh frame even when the UI is otherwise idle.
		if (!drawFrame && window.isScreenshotRequested())
			drawFrame = true;

		if (drawFrame)
		{
			Renderer::resetRenderStats();
			TRYCATCH("Window.render", window.render())
		}

		int fpsLimit = Settings::FpsLimit();
		// A skipped frame has no swap to wait on vsync: pace it at 60 Hz instead of spinning
		if (fpsLimit > 0 || !drawFrame)
		{
			int frameTime = fpsLimit > 0 ? (1000 + fpsLimit / 2) / fpsLimit : 16;
			int processDuration = SDL_GetTicks() - curTime;
			if (processDuration < frameTime)
			{
				int timeToWait = frameTime - processDuration;
				if (timeToWait > 0 && timeToWait < 100)
					SDL_Delay(timeToWait);
			}
		}

		if (drawFrame)
		{
			window.captureScreenshotIfRequested();
			Renderer::swapBuffers();
			Renderer::markFramePresented();
		}
	}
}

// Shutdown order: the background workers stop first so that none posts to a deleted screen, then
// the metadata and collections are saved, the GUI is released, and finally the audio and the window.
// A reboot request is handled only after the log is flushed.
void shutdownEmulationStation(Window& window, char* argv[])
{
	if (Utils::Platform::isFastShutdown())
		Settings::getInstance()->setBool("IgnoreGamelist", true);

	Romm::RommSync::stop();
	Romm::RommPlaySessions::stop();
	Romm::RommSaves::stop();
	Romm::stopOnDemand();

	VersusWait::stop();
	VersusNews::stop();
	WatchersManager::stop();
	ThreadedHasher::stop();
	ThreadedScraper::stop();

	ApiSystem::getInstance()->deinit();

	while (window.peekGui() != ViewController::get())
		delete window.peekGui();

	if (SystemData::hasDirtySystems())
		window.renderSplashScreen(_("SAVING METADATA. PLEASE WAIT..."));

	MameNames::deinit();
	ViewController::saveState();
	CollectionSystemManager::deinit();
	SystemData::deleteSystems();
	Scripting::exitScriptingEngine();

	// Delete ViewController
	while (window.peekGui() != nullptr)
		delete window.peekGui();

	// Close the mixer's audio stream while SDL is up: SDL_Quit frees it, and the static
	// mixer would then destroy it again at exit, corrupting the heap.
	AudioManager::getInstance()->deinit();

	window.deinit();

	Utils::Platform::processQuitMode();

	LOG(LogInfo) << "EmulationStation cleanly shutting down.";

	Log::flush();

	Utils::Platform::restartIfRequested(argv);
}
