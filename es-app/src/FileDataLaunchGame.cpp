#include "FileData.h"
#include "LaunchFollower.h"
#include "FileDataInternal.h"
#include "ControlCenter.h"
#include "GameLauncher.h"
#include "HotkeyExitWatcher.h"
#include "romm/RommMediaCache.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommWork.h"
#include "PadToKey.h"
#include "StateHotkey.h"
#include "bezel/GameBezel.h"
#include "es_rust_launch_command.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"
#include "AudioManager.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Log.h"
#include "MameNames.h"
#include "utils/Platform.h"
#include "Scripting.h"
#include "SystemData.h"
#include "VolumeControl.h"
#include "Window.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include <assert.h>
#include "SystemConf.h"
#include "InputManager.h"
#include "scrapers/ThreadedScraper.h"
#include "Gamelist.h"
#include "ApiSystem.h"
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <mutex>
#include "LangParser.h"
#include "resources/ResourceManager.h"
#include "RetroAchievements.h"
#include "SaveStateRepository.h"
#include "Genres.h"
#include "TextToSpeech.h"
#include "LocaleES.h"
#include "guis/GuiMsgBox.h"
#include "Paths.h"
#include "views/gamelist/GameNameFormatter.h"
#include "watchers/WatchersManager.h"

using namespace Utils::Platform;
using Utils::RustText::view;

bool prepareGameLaunch(FileData* file, Window* window, LaunchGameOptions& options, std::unique_ptr<es::launcher::Launch>& launch, std::string& command, std::string& launchId,
    std::filesystem::path& bezelOverlay, bool& closeOnHotkey);

bool FileData::launchGame(Window* window, LaunchGameOptions options)
{
	LOG(LogInfo) << "Attempting to launch game...";

	FileData* gameToUpdate = getSourceFileData();
	if (gameToUpdate == nullptr)
		return false;

	// A RomM game that is not downloaded yet cannot be launched directly.
	if (gameToUpdate->isRemote())
	{
		LOG(LogWarning) << "Not launching a RomM game that is not downloaded yet: " << gameToUpdate->getPath();
		return false;
	}

	SystemData* system = gameToUpdate->getSystem();
	if (system == nullptr)
		return false;

	if (options.saveStateInfo == nullptr && !options.isLocked() && SaveStateRepository::isEnabled(this))
	{
		if (getCurrentGameSetting("autosave") == "1")
			options.saveStateInfo = system->getSaveStateRepository()->getGameAutoSave(this);
		else
			options.saveStateInfo = SaveStateRepository::getEmptySaveState();
	}

	std::string command;
	std::string launchId;
	std::filesystem::path bezelOverlay;
	bool closeOnHotkey = false;

	std::unique_ptr<es::launcher::Launch> launch = GameLauncher::create(this, options);

	if (!prepareGameLaunch(this, window, options, launch, command, launchId, bezelOverlay, closeOnHotkey) || command.empty())
		return false;

	// Before the window is closed: a game whose score cannot be read must not start
	const auto follower = LaunchFollower::create(window, options);
	if (!follower->start(launch.get()))
		return false;

	AudioManager::getInstance()->deinit();
	VolumeControl::getInstance()->deinit();

	bool hideWindow = Settings::getInstance()->getBool("HideWindow");
	window->deinit(hideWindow);

	const std::string rom = Utils::FileSystem::getEscapedPath(getPath());
	const std::string basename = Utils::FileSystem::getStem(getPath());

	Scripting::fireEvent("game-start", rom, basename, getName());

	time_t tstart = time(nullptr);

	std::string logCommand = command;
	if (!options.netplayClientPassword.empty())
		logCommand = Utils::String::replace(logCommand, "-netplaypass " + Utils::String::shellQuote(options.netplayClientPassword), "-netplaypass ***");

	LOG(LogInfo) << "	" << logCommand;

	auto p2kConv = convertP2kFile();

	mRunningGame = gameToUpdate;

	// Pause watchers before launch and resume them when the game returns.
	WatchersManager::pause();

	ProcessStartInfo process(command);
	process.window = hideWindow ? nullptr : window;
	process.processMatch = getPath();
	process.launchId = launchId;
	process.endWithGame = launch != nullptr;

	// Azahar has no command-line option for a state file; send its load hotkey after start.
	std::unique_ptr<StateHotkey> stateHotkey;
	if (launch != nullptr && options.saveStateInfo != nullptr)
		stateHotkey = std::make_unique<StateHotkey>(
		    options.saveStateInfo->fileName, options.saveStateInfo->slot, launch->context().emulator);

	// A standalone emulator can get an X11 bezel window over its full-screen output.
	std::unique_ptr<GameBezel> gameBezel;
	if (!bezelOverlay.empty() && GameBezel::isEnabled())
		gameBezel = std::make_unique<GameBezel>(bezelOverlay);

	// RomM background work waits while a game runs
	Romm::setGameRunning(true);

	// for the emulators that cannot quit on hotkey + start themselves
	std::unique_ptr<HotkeyExitWatcher> exitWatcher;
	if (closeOnHotkey)
		exitWatcher = std::make_unique<HotkeyExitWatcher>(launch->context().controllers);

	// The keyboard keys the game's pad-to-keyboard profile maps to the pad.
	std::unique_ptr<PadToKey> padToKey;
	if (launch != nullptr && gameToUpdate->isFeatureSupported(EmulatorFeatures::Features::padTokeyboard))
	{
		KeyMappingFile mapping = gameToUpdate->getKeyboardMapping();
		if (mapping.isValid())
			padToKey = std::make_unique<PadToKey>(mapping, launch->context().controllers);

		if (padToKey != nullptr && !padToKey->isEnabled())
			padToKey.reset();
	}

	std::unique_ptr<ControlCenter> controlCenter;
	if (launch != nullptr && !options.isLocked() && Settings::getInstance()->getBool("ControlCenter"))
	{
		if (hideWindow)
			LOG(LogWarning) << "ControlCenter: HideWindow is on, the window is gone while the game runs";
		else
		{
			controlCenter = std::make_unique<ControlCenter>(window, gameToUpdate, launch->context().controllers, [&process](bool paused)
			    {
				    if (process.pauseProcess)
					    process.pauseProcess(paused); }, [&gameBezel](bool visible)
			    {
				    if (gameBezel)
					    gameBezel->setVisible(visible); });
			if (!controlCenter->isEnabled())
				controlCenter.reset();
		}
	}

	if (closeOnHotkey || padToKey != nullptr || controlCenter != nullptr || gameBezel != nullptr || stateHotkey != nullptr)
	{
		process.stopRequested = [&exitWatcher, &padToKey, &controlCenter]
		{
			if (padToKey != nullptr)
				padToKey->poll();

			const bool isClosing = (controlCenter != nullptr && controlCenter->quitRequested()) || (exitWatcher != nullptr && exitWatcher->exitRequested());
			if (isClosing && padToKey != nullptr)
				padToKey->stop();   // the next window would get the keys that are still down
			return isClosing;
		};
	}

	if (controlCenter != nullptr || gameBezel != nullptr || stateHotkey != nullptr)
		process.tick = [&controlCenter, &gameBezel, &stateHotkey]
		{
			if (controlCenter != nullptr)
				controlCenter->poll();
			if (gameBezel != nullptr)
				gameBezel->tick();
			if (stateHotkey != nullptr)
				stateHotkey->poll();
		};

	int exitCode = process.run();
	// the player would only see ES come back
	const bool hasFailedAtOnce = launch && exitCode != 0 && time(nullptr) - tstart < 5;

	follower->finish();
	gameBezel.reset();
	controlCenter.reset();
	stateHotkey.reset();
	Romm::setGameRunning(false);
	padToKey.reset();
	exitWatcher.reset();

	if (launch)
		launch->finish();

	// Resume watchers when returning to ES
	WatchersManager::resume();

	if (exitCode != 0)
		LOG(LogWarning) << "...launch terminated with nonzero exit code " << exitCode << "!";

	mRunningGame = nullptr;

	Utils::FileSystem::FileSystemCache::reset();

	if (SaveStateRepository::isEnabled(this))
	{
		if (options.saveStateInfo != nullptr)
			options.saveStateInfo->onGameEnded(this);

		getSourceFileData()->getSystem()->getSaveStateRepository()->refresh();
	}

	if (!p2kConv.empty())   // delete .keys file if it has been converted from p2k
		Utils::FileSystem::removeFile(p2kConv);

	Scripting::fireEvent("game-end");

	if (!hideWindow && Settings::getInstance()->getBool("HideWindowFullReinit"))
	{
		ResourceManager::getInstance()->reloadAll();
		window->deinit();
		window->init();
		window->setCustomSplashScreen(gameToUpdate->getImagePath(), gameToUpdate->getName(), gameToUpdate);
	}
	else
		window->init(hideWindow);

	VolumeControl::getInstance()->init();
	AudioManager::getInstance()->init();

	window->normalizeNextUpdate();

	// update number of times the game has been launched
	if (exitCode == 0)
	{
		// How long have you played that game? (more than 10 seconds, otherwise
		// you might have experienced a loading problem)
		const time_t tend = time(nullptr);
		const std::string times = gameToUpdate->getMetadata(MetaDataId::PlayCount);
		const std::string seconds = gameToUpdate->getMetadata(MetaDataId::GameTime);
		int64_t gameTime = 0;
		gameToUpdate->setMetadata(MetaDataId::PlayCount, std::to_string(es_game_played(view(times), view(seconds), tend - tstart, &gameTime)));
		if (gameTime >= 0)
		{
			gameToUpdate->setMetadata(MetaDataId::GameTime, std::to_string(gameTime));

			// Same session sent to RomM (when "SYNC PLAY TIME" is on and it is a RomM game)
			Romm::RommPlaySessions::record(gameToUpdate->getPath(), tstart, tend);
		}

		// update last played time
		gameToUpdate->setMetadata(MetaDataId::LastPlayed, Utils::Time::DateTime(Utils::Time::now()));
		CollectionSystemManager::get()->refreshCollectionSystems(gameToUpdate);
		saveToGamelistRecovery(gameToUpdate);

		// Save files and save states changed during the session
		if (!options.isLocked())   // it has its own saves
			Romm::RommSaves::afterGameAsync(gameToUpdate);
	}

	window->reactivateGui();

	std::string restartFile;
	time_t restartTime = 0;
	int restartSlot = -99;
	{
		std::lock_guard<std::mutex> lock(sRestartLock);
		if (sRestartGame == this)
		{
			restartFile = sRestartFile;
			restartTime = sRestartTime;
			restartSlot = sRestartSlot;
		}
		sRestartGame = nullptr;
	}

	if (exitCode == 0 && restartSlot != -99)
	{
		auto states = getSourceFileData()->getSystem()->getSaveStateRepository()->getSaveStates(this);
		std::vector<EsChosenState> found;
		for (const SaveState* state : states)
			found.push_back({ view(state->fileName), static_cast<time_t>(state->creationDate), state->slot });

		const EsChosenState chosen = { view(restartFile), restartTime, restartSlot };
		const int64_t place = es_state_find_again({ found.data(), found.size() }, &chosen);
		SaveState* restart = place >= 0 ? states[place] : nullptr;
		if (restart != nullptr)
		{
			LaunchGameOptions restartOptions;
			restartOptions.saveStateInfo = restart;
			window->postToUiThread([this, restartOptions]
			    { ViewController::get()->launch(this, restartOptions); });
		}
		else
			LOG(LogWarning) << "ControlCenter: the selected save state is gone, not restarting";
	}

	if (system != nullptr && system->getTheme() != nullptr)
		AudioManager::getInstance()->changePlaylist(system->getTheme(), true);
	else
		AudioManager::getInstance()->playRandomMusic();

	if (exitCode >= 200 && exitCode <= 300)
		window->pushGui(new GuiMsgBox(window, _("AN ERROR OCCURRED") + ":\r\n" + getMessageFromExitCode(exitCode), _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR));
	else if (hasFailedAtOnce)
		window->pushGui(new GuiMsgBox(window, getMessageFromExitCode(200), _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR));
	else
		follower->show();

	return exitCode == 0;
}
