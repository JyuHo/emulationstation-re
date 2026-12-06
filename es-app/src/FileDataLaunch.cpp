#include "FileData.h"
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

#include "utils/FileSystemUtil.h"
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
#include "resources/TextureData.h"
#include "views/gamelist/GameNameFormatter.h"
#include "watchers/WatchersManager.h"

using namespace Utils::Platform;

static std::string formatCommandLineArgument(const std::string& name)
{
	if (name.find(" ") != std::string::npos)
		return "\"" + Utils::String::replace(name, "\"", "\\\"") + "\"";

	return Utils::String::replace(name, "\"", "\\\"");
};

std::string FileData::getlaunchCommand(LaunchGameOptions& options, bool includeControllers)
{
	FileData* gameToUpdate = getSourceFileData();
	if (gameToUpdate == nullptr)
		return "";

	SystemData* system = gameToUpdate->getSystem();
	if (system == nullptr)
		return "";

	// must really;-) be done before window->deinit while it closes joysticks
	std::string controllersConfig = InputManager::getInstance()->configureEmulators();

	if (gameToUpdate->isLightGunGame())
		controllersConfig = controllersConfig + "-lightgun ";

	if (gameToUpdate->isWheelGame())
		controllersConfig = controllersConfig + "-wheel ";

	if (gameToUpdate->isTrackballGame())
		controllersConfig = controllersConfig + "-trackball ";

	if (gameToUpdate->isSpinnerGame())
		controllersConfig = controllersConfig + "-spinner ";

	std::string systemName = system->getName();
	std::string emulator = getEmulator();
	std::string core = getCore();

	bool forceCore = false;

	if (options.netPlayMode == CLIENT && !options.core.empty() && core != options.core)
	{
		for (auto& em : system->getEmulators())
		{
			for (auto& cr : em.cores)
			{
				if (cr.name == options.core)
				{
					emulator = em.name;
					core = cr.name;
					forceCore = true;
					break;
				}
			}

			if (forceCore)
				break;
		}
	}
	/*else if (!isExtensionCompatible())
	{
	    auto extension = Utils::String::toLower(Utils::FileSystem::getExtension(gameToUpdate->getPath()));

	    for (auto emul : system->getEmulators())
	    {
	        if (std::find(emul.incompatibleExtensions.cbegin(), emul.incompatibleExtensions.cend(), extension) == emul.incompatibleExtensions.cend())
	        {
	            for (auto coreZ : emul.cores)
	            {
	                if (std::find(coreZ.incompatibleExtensions.cbegin(), coreZ.incompatibleExtensions.cend(), extension) == coreZ.incompatibleExtensions.cend())
	                {
	                    emulator = emul.name;
	                    core = coreZ.name;
	                    break;
	                }
	            }
	        }
	    }
	}*/

	std::string command = system->getLaunchCommand(emulator, core);

	if (forceCore)
	{
		if (command.find("%EMULATOR%") == std::string::npos && command.find("-emulator") == std::string::npos)
			command = command + " -emulator %EMULATOR%";

		if (command.find("%CORE%") == std::string::npos && command.find("-core") == std::string::npos)
			command = command + " -core %CORE%";
	}

	const std::string rom = Utils::FileSystem::getEscapedPath(getPath());
	const std::string basename = Utils::FileSystem::getStem(getPath());
	const std::string rom_raw = Utils::FileSystem::getPreferredPath(getPath());

	command = Utils::String::replace(command, "%SYSTEM%", systemName);
	command = Utils::String::replace(command, "%ROM%", rom);
	command = Utils::String::replace(command, "%BASENAME%", basename);
	command = Utils::String::replace(command, "%ROM_RAW%", rom_raw);
	command = Utils::String::replace(command, "%EMULATOR%", emulator);
	command = Utils::String::replace(command, "%CORE%", core);
	command = Utils::String::replace(command, "%HOME%", Paths::getHomePath());
	command = Utils::String::replace(command, "%GAMENAME%", formatCommandLineArgument(gameToUpdate->getName()));
	command = Utils::String::replace(command, "%SYSTEMNAME%", formatCommandLineArgument(system->getFullName()));

	// Export Game info XML is requested
	std::string fileInfo = Paths::getRuntimePath() + "/game.xml";

	if (command.find("%GAMEINFOXML%") != std::string::npos && saveToXml(gameToUpdate, fileInfo, true))
		command = Utils::String::replace(command, "%GAMEINFOXML%", Utils::FileSystem::getEscapedPath(fileInfo));
	else
	{
		command = Utils::String::replace(command, "%GAMEINFOXML%", "");
		Utils::FileSystem::removeFile(fileInfo);
	}

	if (includeControllers)
		command = Utils::String::replace(command, "%CONTROLLERSCONFIG%", controllersConfig);

	if (options.netPlayMode != DISABLED && (forceCore || gameToUpdate->isNetplaySupported()) && command.find("%NETPLAY%") == std::string::npos)
		command = command + " %NETPLAY%";   // Add command line parameter if the netplay option is defined at <core netplay="true"> level

	if (SystemConf::getInstance()->get("global.netplay.nickname").empty())
	{
		SystemConf::getInstance()->set("global.netplay.nickname", ApiSystem::getInstance()->getApplicationName() + " Player");
		SystemConf::getInstance()->saveSystemConf();
	}

	if (options.netPlayMode == CLIENT || options.netPlayMode == SPECTATOR)
	{
		std::string mode = (options.netPlayMode == SPECTATOR ? "spectator" : "client");
		std::string pass;

		if (!options.netplayClientPassword.empty())
			pass = " -netplaypass " + options.netplayClientPassword;

		// mitm_session: Should inject this into retroarch -> --mitm-session=ID
		std::string session;
		if (!options.session.empty())
			session = " -netplaysession " + options.session;

		command = Utils::String::replace(command, "%NETPLAY%", "-netplaymode " + mode + " -netplayport " + std::to_string(options.port) + " -netplayip " + options.ip + session + pass);
	}
	else if (options.netPlayMode == SERVER)
	{
		command = Utils::String::replace(command, "%NETPLAY%", "-netplaymode host");
	}
	else
		command = Utils::String::replace(command, "%NETPLAY%", "");

	int monitorId = Settings::getInstance()->getInt("MonitorID");
	if (monitorId >= 0 && command.find(" -system ") != std::string::npos)
		command = command + " -monitor " + std::to_string(monitorId);

	if (SaveStateRepository::isEnabled(this))
	{
		if (options.saveStateInfo != nullptr && options.saveStateInfo->isSlotValid())
			LOG(LogInfo) << "Save state: slot " << options.saveStateInfo->slot
			             << ", file " << options.saveStateInfo->fileName;

		if (options.saveStateInfo == nullptr)
		{
			if (getCurrentGameSetting("autosave") == "1")
				options.saveStateInfo = system->getSaveStateRepository()->getGameAutoSave(this);
			else
				options.saveStateInfo = SaveStateRepository::getEmptySaveState();
		}

		command = options.saveStateInfo->setupSaveState(this, command);
	}

	return command;
}

std::string FileData::getMessageFromExitCode(int exitCode)
{
	switch (exitCode)
	{
	case 200:
		return _("THE EMULATOR EXITED UNEXPECTEDLY");
	case 201:
		return _("BAD COMMAND LINE ARGUMENTS");
	case 202:
		return _("INVALID CONFIGURATION");
	case 203:
		return _("UNKNOWN EMULATOR");
	case 204:
		return _("EMULATOR IS MISSING");
	case 205:
		return _("CORE IS MISSING");
	case 299:
	case 250:
	{
		std::string messageFile = Paths::getRuntimePath() + "/launch_error.log";
		if (Utils::FileSystem::exists(messageFile))
		{
			auto message = Utils::FileSystem::readAllText(messageFile);
			Utils::FileSystem::removeFile(messageFile);

			if (!message.empty())
				return message;
		}
	}
	}

	return _("UKNOWN ERROR") + " : " + std::to_string(exitCode);
}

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

	if (options.saveStateInfo == nullptr && SaveStateRepository::isEnabled(this))
	{
		if (getCurrentGameSetting("autosave") == "1")
			options.saveStateInfo = system->getSaveStateRepository()->getGameAutoSave(this);
		else
			options.saveStateInfo = SaveStateRepository::getEmptySaveState();
	}

	// es-launcher writes the emulator configuration itself when it has a generator for the
	// emulator; otherwise the es_systems.cfg command runs as before
	std::unique_ptr<es::launcher::Launch> launch = GameLauncher::create(this, options);

	std::string command;
	std::string launchId;
	std::filesystem::path bezelOverlay;
	bool closeOnHotkey = false;
	if (launch)
	{
		try
		{
			es::launcher::Command prepared = launch->prepare();
			bezelOverlay = prepared.bezelOverlay;
			launchId = std::to_string(::getpid()) + "-" +
			    std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
			prepared.env["ES_RE_LAUNCH_ID"] = launchId;
			command = prepared.toShellLine();
			// "exithotkey=0" in the ES configuration turns it off
			closeOnHotkey = prepared.closeOnHotkey && launch->context().settings.getBool("exithotkey", true);
		}
		catch (const std::exception& e)   // es::launcher::LaunchError carries a message for the player
		{
			LOG(LogError) << "es-launcher: " << launch->context().emulator << ": " << e.what();
			window->pushGui(new GuiMsgBox(window, _("AN ERROR OCCURRED") + ":\r\n" + e.what(), _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR));
			return false;
		}
	}
	else
		command = getlaunchCommand(options);

	if (command.empty())
		return false;

	AudioManager::getInstance()->deinit();
	VolumeControl::getInstance()->deinit();

	bool hideWindow = Settings::getInstance()->getBool("HideWindow");
	window->deinit(hideWindow);

	const std::string rom = Utils::FileSystem::getEscapedPath(getPath());
	const std::string basename = Utils::FileSystem::getStem(getPath());

	Scripting::fireEvent("game-start", rom, basename, getName());

	time_t tstart = time(NULL);

	std::string logCommand = command;
	if (!options.netplayClientPassword.empty())
		logCommand = Utils::String::replace(logCommand, "-netplaypass " + options.netplayClientPassword, "-netplaypass ***");

	LOG(LogInfo) << "	" << logCommand;

	auto p2kConv = convertP2kFile();

	mRunningGame = gameToUpdate;

	// Pause watchers before game launch
	WatchersManager::pause();

	ProcessStartInfo process(command);
	process.window = hideWindow ? NULL : window;
	process.processMatch = getPath();
	process.launchId = launchId;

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

	// The quick settings card shown over the game with hotkey + select. It needs the ES window
	// and renderer to stay alive, which is the case when HideWindow is off (the default).
	std::unique_ptr<ControlCenter> controlCenter;
	if (launch != nullptr && Settings::getInstance()->getBool("ControlCenter"))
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
			if (controlCenter != nullptr && controlCenter->quitRequested())
				return true;

			if (padToKey != nullptr)
				padToKey->poll();

			return exitWatcher != nullptr && exitWatcher->exitRequested();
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
		int timesPlayed = gameToUpdate->getMetadata().getInt(MetaDataId::PlayCount) + 1;
		gameToUpdate->setMetadata(MetaDataId::PlayCount, std::to_string(static_cast<long long>(timesPlayed)));

		// How long have you played that game? (more than 10 seconds, otherwise
		// you might have experienced a loading problem)
		time_t tend = time(NULL);
		long elapsedSeconds = difftime(tend, tstart);
		long gameTime = gameToUpdate->getMetadata().getInt(MetaDataId::GameTime) + elapsedSeconds;
		if (elapsedSeconds >= 10)
		{
			gameToUpdate->setMetadata(MetaDataId::GameTime, std::to_string(static_cast<long>(gameTime)));

			// Same session sent to RomM (when "SYNC PLAY TIME" is on and it is a RomM game)
			Romm::RommPlaySessions::record(gameToUpdate->getPath(), tstart, tend);
		}

		// update last played time
		gameToUpdate->setMetadata(MetaDataId::LastPlayed, Utils::Time::DateTime(Utils::Time::now()));
		CollectionSystemManager::get()->refreshCollectionSystems(gameToUpdate);
		saveToGamelistRecovery(gameToUpdate);

		// Save files and save states changed during the session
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
		auto find = [&states](const std::function<bool(SaveState*)>& match) -> SaveState*
		{
			for (SaveState* state : states)
				if (match(state))
					return state;
			return nullptr;
		};

		SaveState* restart = find([restartTime](SaveState* state)
		    { return static_cast<time_t>(state->creationDate) == restartTime; });
		if (restart == nullptr)
			restart = find([&restartFile](SaveState* state)
			    { return state->fileName == restartFile; });
		if (restart == nullptr)
			restart = find([restartSlot](SaveState* state)
			    { return state->slot == restartSlot; });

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

	return exitCode == 0;
}

bool FileData::hasContentFiles()
{
	if (mPath.empty())
		return false;

	std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(mPath));
	if (ext == ".m3u" || ext == ".cue" || ext == ".ccd" || ext == ".gdi")
		return getSourceFileData()->getSystemEnvData()->isValidExtension(ext) && getSourceFileData()->getSystemEnvData()->mSearchExtensions.size() > 1;

	return false;
}

static std::vector<std::string> getTokens(const std::string& string)
{
	std::vector<std::string> tokens;

	bool inString = false;
	int startPos = 0;
	int i = 0;
	for (;;)
	{
		char c = string[i];

		switch (c)
		{
		case '\"':
			inString = !inString;
			if (inString)
				startPos = i + 1;

		case '\0':
		case ' ':
		case '\t':
		case '\r':
		case '\n':
			if (!inString)
			{
				std::string value = string.substr(startPos, i - startPos);
				if (!value.empty())
					tokens.push_back(value);

				startPos = i + 1;
			}
			break;
		}

		if (c == '\0')
			break;

		i++;
	}

	return tokens;
}

std::set<std::string> FileData::getContentFiles()
{
	std::set<std::string> files;

	if (mPath.empty())
		return files;

	if (Utils::FileSystem::isDirectory(mPath))
	{
		for (auto file : Utils::FileSystem::getDirContent(mPath, true, true))
			files.insert(file);
	}
	else if (hasContentFiles())
	{
		auto path = Utils::FileSystem::getParent(mPath);
		auto ext = Utils::String::toLower(Utils::FileSystem::getExtension(mPath));

		if (ext == ".cue")
		{
			std::string start = "FILE";

			std::ifstream cue(WINSTRINGW(mPath));
			if (cue && cue.is_open())
			{
				std::string line;
				while (std::getline(cue, line))
				{
					if (!Utils::String::startsWith(line, start))
						continue;

					auto tokens = getTokens(line);
					if (tokens.size() > 1)
						files.insert(path + "/" + tokens[1]);
				}

				cue.close();
			}
		}
		else if (ext == ".ccd")
		{
			std::string stem = Utils::FileSystem::getStem(mPath);
			files.insert(path + "/" + stem + ".cue");
			files.insert(path + "/" + stem + ".img");
			files.insert(path + "/" + stem + ".bin");
			files.insert(path + "/" + stem + ".sub");
		}
		else if (ext == ".m3u" || ext == ".xbox360")
		{
			std::ifstream m3u(WINSTRINGW(mPath));
			if (m3u && m3u.is_open())
			{
				std::string line;
				while (std::getline(m3u, line))
				{
					auto trim = Utils::String::trim(line);
					if (trim.empty() || trim[0] == '#')
						continue;

					trim = Utils::String::replace(trim, "\\", "/");

					if (Utils::FileSystem::isAbsolute(trim))
						files.insert(Utils::FileSystem::getGenericPath(trim));
					else if (trim[0] == '/')
						continue;
					else
						files.insert(Utils::FileSystem::getCanonicalPath(path + "/" + trim));
				}

				m3u.close();
			}
		}
		else if (ext == ".gdi")
		{
			std::ifstream gdi(WINSTRINGW(mPath));
			if (gdi && gdi.is_open())
			{
				std::string line;
				while (std::getline(gdi, line))
				{
					auto tokens = getTokens(line);
					if (tokens.size() > 5 && tokens[4].find(".") != std::string::npos)
						files.insert(path + "/" + tokens[4]);
				}

				gdi.close();
			}
		}
	}

	return files;
}

void FileData::deleteGameFiles()
{
	if (mType != FileType::GAME)
		return;

	if (isRemote())   // nothing on disk yet
		return;

	std::string path = getPath();
	if (path.empty() || getSystemEnvData()->mStartPath == path)
		return;

	for (auto mdd : mMetadata.getMDD())
	{
		if (mMetadata.getType(mdd.id) != MetaDataType::MD_PATH)
			continue;

		std::string path = mMetadata.get(mdd.id);
		if (Utils::FileSystem::exists(path) && !Utils::FileSystem::isDirectory(path))
			Utils::FileSystem::removeFile(mMetadata.get(mdd.id));
	}

	if (Utils::FileSystem::isDirectory(path))
	{
		Utils::FileSystem::deleteDirectoryFiles(path, true);
		return;
	}

	Utils::FileSystem::removeFile(path);

	for (auto contentFile : getContentFiles())
		Utils::FileSystem::removeFile(contentFile);
}
