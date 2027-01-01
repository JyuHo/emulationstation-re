// EmulationStation, a graphical front-end for ROM browsing. Created by Alec "Aloshi" Lofquist.
// http://www.aloshi.com
//
// Program entry point. The startup runs in a fixed order: the command line and the home folder are
// read before the logger and the locale, the window and the view controller are created next, and
// the systems configuration is loaded while the slow initializations (VLC, names, genres) run in a
// thread pool. The RomM synchronization, the network thread and the web server start once the UI is
// up; runMainLoop() then owns the event loop and shutdownEmulationStation() stops the workers.

#include "services/HttpServerThread.h"
#include "romm/RommSync.h"
#include "romm/RommMediaCache.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "guis/GuiDetectDevice.h"
#include "utils/Environment.h"
#include "utils/FileSystemUtil.h"
#include "views/ViewController.h"
#include "guis/GuiRenderDemo.h"
#include "CollectionSystemManager.h"
#include "ControllerMotion.h"
#include "EmulationStation.h"
#include "InputManager.h"
#include "Log.h"
#include "MameNames.h"
#include "Genres.h"
#include "utils/Platform.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemData.h"
#include "SystemScreenSaver.h"
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_timer.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <time.h>
#include "LocaleES.h"
#include <SystemConf.h>
#include "ApiSystem.h"
#include "AudioManager.h"
#include "NetworkThread.h"
#include "scrapers/ThreadedScraper.h"
#include "ThreadedHasher.h"
#include "ImageIO.h"
#include "components/VideoVlcComponent.h"
#include <csignal>
#include "InputConfig.h"
#include "RetroAchievements.h"
#include "TextToSpeech.h"
#include "Paths.h"
#include "resources/PdfHandler.h"
#include "Scripting.h"
#include "watchers/WatchersManager.h"
#include "HttpReq.h"
#include <thread>
#include "ZaparooSupport.h"
#include "utils/ThreadPool.h"

#include "MainInternal.h"
#include "SystemStart.h"
#include "es_rust_main_window.h"
#include "es_rust_ui_layout.h"
#include "utils/RustText.h"
#if defined(_WIN32)
#include "windows/WindowsLayout.h"
#endif

std::string gPlayVideo;
int gPlayVideoDuration = 0;
bool gRenderDemo = false;
std::string gRenderDemoCapture;
bool enable_startup_game = true;

int main(int argc, char* argv[])
{
	SystemStart::prepare();

	// Utils::MathExpr::performUnitTests();

	// signal(SIGABRT, signalHandler);
	signal(SIGFPE, signalHandler);
	signal(SIGILL, signalHandler);
	signal(SIGSEGV, signalHandler);
	// SIGINT and SIGTERM are left to SDL, which turns them into SDL_EVENT_QUIT for a clean shutdown

	srand((unsigned int)time(NULL));

	std::locale::global(std::locale("C"));

	if(!parseArgs(argc, argv))
		return 0;

	// only show the console on Windows if HideConsole is false


	//if ~/.emulationstation doesn't exist and cannot be created, bail
	if(!verifyHomeFolderExists())
		return 1;

	// Launch commands refer to the home folder as ${ES_HOME} (the %HOME% tag): set it before any thread starts
	Utils::setEnvironment("ES_HOME", Paths::getHomePath());

	if (!gPlayVideo.empty())
	{
		playVideo();
		return 0;
	}

	//start the logger
	Log::init();	

	LOG(LogInfo) << "EmulationStation - v" << PROGRAM_VERSION_STRING << ", built " << PROGRAM_BUILT_STRING;
#if defined(_WIN32)
	WindowsLayout::logMigration();
#endif

	//always close the log on exit
	atexit(&onExit);

	// Set locale
	setLocale(argv[0]);

	// SDL3 prefers Wayland. The in-game control center relies on X11's activation and
	// always-on-top handling to take focus from a fullscreen game and cover the KDE panel.
	// Keep the historical X11 path on KDE unless the user explicitly selects a driver.
	const char* desktop = std::getenv("XDG_CURRENT_DESKTOP");
	const char* session = std::getenv("XDG_SESSION_TYPE");
	const std::string desktopText = desktop != nullptr ? desktop : "";
	const std::string sessionText = session != nullptr ? session : "";
	if (es_main_prefer_x11(std::getenv("SDL_VIDEODRIVER") != nullptr, std::getenv("ES_WAYLAND") != nullptr,
	        Settings::getInstance()->getBool("ControlCenter"), Utils::RustText::view(desktopText), Utils::RustText::view(sessionText)))
		SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11,wayland");

	const bool isEco = Settings::getInstance()->getBool("EcoMode");
	if (isEco)
	{
		const EsUiEcoMode eco = es_ui_eco_mode(isEco);
		Settings::setFpsLimit(eco.fpsLimit);
		Settings::getInstance()->setBool("VideoPreviews", eco.videoPreviews);
	}

	if(enable_startup_game) {
	  // Run boot game, before Window Create for linux
	  launchStartupGame();
	}

	// Threaded initializations
	auto threadPool = new Utils::ThreadPool("main()", -3);
	threadPool->queueWorkItem([] { ApiSystem::getInstance()->getIpAddress(); });
	threadPool->queueWorkItem([]
	    { MetaDataList::initMetadata(); });
	threadPool->queueWorkItem([] { Genres::init(); });
	threadPool->queueWorkItem([] { HttpReq::resetCookies(); });
	threadPool->start();

	Window window;
	ViewController::init(&window);

	window.setReloadGamelistsCallback([&window] { ViewController::reloadAllGames(&window, true, true); });	
	window.pushGui(ViewController::get());
	if (!window.init(true, false))
	{
		LOG(LogError) << "Window failed to initialize!";
		return 1;
	}

	// after the window: Windows loads one library at a time, and VLC has hundreds of them
	auto vlcInit = threadPool->queueWorkItem([]
	    { VideoVlcComponent::init(); });

	Renderer::setWindowResizable(false);

	bool splashScreen = Settings::getInstance()->getBool("SplashScreen");
	bool splashScreenProgress = Settings::getInstance()->getBool("SplashScreenProgress");

	if (splashScreen)
		window.renderSplashScreen(splashScreenProgress ? _("Loading system config...") : _("Loading..."));

	Scripting::fireEvent("start");

	SystemScreenSaver screensaver(&window);
	CollectionSystemManager::init(&window);
	
	Zaparoo::checkZaparooEnabledAsync();
	PowerSaver::init();
	InputConfig::AssignActionButtons();

	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::PDFEXTRACTION))
		IPdfHandler::instance = ApiSystem::getInstance();

	threadPool->waitAllExcept(vlcInit); // Wait for what's necessary for loadSystemConfigFile

	std::string errorMsg;
	if (!loadSystemConfigFile(splashScreen && splashScreenProgress ? &window : nullptr, errorMsg))
		showNoGames(&window, errorMsg);
	askAbsentFolders(window);

	// MameNames parses ~53k arcade entries. Only libraries with an arcade or Neo Geo
	// system need them during startup; other systems let getInstance() initialise it
	// lazily on first use.
	if (std::ranges::any_of(SystemData::sSystemVector, [](SystemData* system)
	        { return system->hasPlatformId(PlatformIds::ARCADE) || system->hasPlatformId(PlatformIds::NEOGEO); }))
		MameNames::init();

#ifdef _ENABLE_KODI_
	SystemConf* systemConf = SystemConf::getInstance();
	if (systemConf->getBool("kodi.enabled", true) && systemConf->getBool("kodi.atstartup"))
	{
		if (splashScreen)
			window.closeSplashScreen();

		ApiSystem::getInstance()->launchKodi(&window);

		if (splashScreen)
		{
			window.renderSplashScreen("");
			splashScreen = false;
		}
	}
#endif

	// preload what we can right away instead of waiting for the user to select it
	// this makes for no delays when accessing content, but a longer startup time
	ViewController::get()->preload();

	// Initialize input
	InputManager::getInstance()->init();
	ControllerMotion::getInstance()->init();
	SDL_StopTextInput(Renderer::getSDLWindow());

	new NetworkThread(&window); // runs until exit
	HttpServerThread httpServer(&window);

	// RomM library synchronization in the background (no-op unless enabled and paired)
	Romm::RommSync::start(&window);

	// tts
	TextToSpeech::getInstance()->enable(Settings::getInstance()->getBool("TTS"), false);

	if (errorMsg.empty())
	{
		if (splashScreen)
			window.renderSplashScreen(_("Loading theme"));

		ViewController::get()->goToStart(true);
	}

#if defined(_WIN32)
	// the first time, Windows checks VLC for a long while: the window still has to answer
	threadPool->wait([]
	    { SDL_PumpEvents(); }, 5);
#else
	threadPool->wait();
#endif
	delete threadPool;

	window.closeSplashScreen();

	if (gRenderDemo)
		window.pushGui(new GuiRenderDemo(&window, gRenderDemoCapture));

	// Create a flag in  temporary directory to signal READY state
	ApiSystem::getInstance()->setReadyFlag();

	// Play music
	AudioManager::getInstance()->init();

	if (ViewController::get()->getState().viewing == ViewController::GAME_LIST || ViewController::get()->getState().viewing == ViewController::SYSTEM_SELECT)
		AudioManager::getInstance()->changePlaylist(ViewController::get()->getState().getSystem()->getTheme());
	else
		AudioManager::getInstance()->playRandomMusic();



	Renderer::setWindowResizable(true);

	runMainLoop(window, screensaver);
	shutdownEmulationStation(window, argv);

	return 0;
}
