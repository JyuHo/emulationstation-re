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

// Builds the launch command line from the emulator/configuration settings.
// The command can include controller configuration snippets and is kept in
// the exact order the launcher expects; percent tokens are expanded with the
// system and game names. The message table below maps emulator exit codes to
// the localized errors shown to the user.
// Launch command construction.
//
// The command is assembled from the emulator configuration, the system
// command template and the optional controller snippets. Tokens such as
// %GAMENAME% and %SYSTEMNAME% are expanded last so their values are quoted
// exactly once. The function also records the effective emulator/core pair
// in the launch options so the caller and the save-state logic agree on what
// was started.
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

	    for (const auto& emul : system->getEmulators())
	    {
	        if (std::find(emul.incompatibleExtensions.cbegin(), emul.incompatibleExtensions.cend(), extension) == emul.incompatibleExtensions.cend())
	        {
	            for (const auto& coreZ : emul.cores)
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
	// The shell expands the home folder itself (main() exports it): the path never becomes command text
	command = Utils::String::replace(command, "%HOME%", "${ES_HOME}");
	// Game names come from scrapers: single quotes, so that $(...) or `...` stay text
	command = Utils::String::replace(command, "%GAMENAME%", Utils::String::shellQuote(gameToUpdate->getName()));
	command = Utils::String::replace(command, "%SYSTEMNAME%", Utils::String::shellQuote(system->getFullName()));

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
			pass = " -netplaypass " + Utils::String::shellQuote(options.netplayClientPassword);

		// mitm_session: Should inject this into retroarch -> --mitm-session=ID
		std::string session;
		if (!options.session.empty())
			session = " -netplaysession " + Utils::String::shellQuote(options.session);

		command = Utils::String::replace(command, "%NETPLAY%", "-netplaymode " + mode + " -netplayport " + std::to_string(options.port) + " -netplayip " + Utils::String::shellQuote(options.ip) + session + pass);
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
