// The command that starts a game without es-launcher: the one of its system in es_systems.cfg, with the words like %ROM%
// replaced in rust/es-utils/src/launch_command.rs. The save state adds its part at the end.
#include "ApiSystem.h"
#include "FileData.h"
#include "Gamelist.h"
#include "InputManager.h"
#include "Log.h"
#include "Paths.h"
#include "SaveStateRepository.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "es_rust_launch_command.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <string>

using Utils::RustText::append;
using Utils::RustText::view;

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

	const std::string gameName = gameToUpdate->getName();
	const std::string systemCommand = system->getLaunchCommand(emulator, core);
	const std::string rom = Utils::FileSystem::getEscapedPath(getPath());
	const std::string basename = Utils::FileSystem::getStem(getPath());
	const std::string rawRom = Utils::FileSystem::getPreferredPath(getPath());

	// Export Game info XML is requested
	std::string gameInfo = Paths::getRuntimePath() + "/game.xml";
	if (systemCommand.find("%GAMEINFOXML%") != std::string::npos && saveToXml(gameToUpdate, gameInfo, true))
		gameInfo = Utils::FileSystem::getEscapedPath(gameInfo);
	else
	{
		Utils::FileSystem::removeFile(gameInfo);
		gameInfo.clear();
	}

	if (SystemConf::getInstance()->get("global.netplay.nickname").empty())
	{
		SystemConf::getInstance()->set("global.netplay.nickname", ApiSystem::getInstance()->getApplicationName() + " Player");
		SystemConf::getInstance()->saveSystemConf();
	}

	const EsText controllers = view(controllersConfig);
	EsLaunchCommand launch = {};
	launch.command = view(systemCommand);
	launch.system = view(system->getName());
	launch.systemName = view(system->getFullName());
	launch.emulator = view(emulator);
	launch.core = view(core);
	launch.isCoreForced = forceCore;
	launch.rom = view(rom);
	launch.romRaw = view(rawRom);
	launch.basename = view(basename);
	launch.gameName = view(gameName);
	launch.gameInfo = view(gameInfo);
	launch.controllers = includeControllers ? &controllers : nullptr;
	launch.addsOnline = gameToUpdate->isNetplaySupported();
	launch.monitor = Settings::getInstance()->getInt("MonitorID");
	launch.online = options.netPlayMode;
	launch.port = options.port;
	launch.address = view(options.ip);
	launch.session = view(options.session);
	launch.password = view(options.netplayClientPassword);

	std::string command;
	es_launch_command(&launch, &command, append);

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
