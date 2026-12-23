#include "GameLauncher.h"

#include "FileData.h"
#include "InputConfig.h"
#include "InputManager.h"
#include "Paths.h"
#include "SaveState.h"
#include "SaveStateRepository.h"
#include "SaveStateSelection.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "catalog/CatalogInstaller.h"
#include "challenges/Challenge.h"
#include "renderers/Renderer.h"
#include "versus/Versus.h"

#include <algorithm>

namespace GameLauncher
{
	namespace launcher = es::launcher;

	// Every SystemConf key starting with prefix, without the prefix
	static launcher::Settings::Layer readLayer(const std::string& prefix)
	{
		launcher::Settings::Layer layer;

		auto conf = SystemConf::getInstance();
		for (const auto& key : conf->getKeysStartingWith(prefix))
		{
			std::string name = key.substr(prefix.size());
			if (!name.empty())
				layer[name] = conf->get(key);
		}

		return layer;
	}

	static std::optional<launcher::InputBinding> toBinding(const Input& input)
	{
		launcher::InputBinding binding;
		binding.id = input.id;
		binding.value = input.value;

		switch (input.type)
		{
		case TYPE_BUTTON: binding.type = launcher::InputBinding::Type::Button; break;
		case TYPE_AXIS:   binding.type = launcher::InputBinding::Type::Axis; break;
		case TYPE_HAT:    binding.type = launcher::InputBinding::Type::Hat; break;
		case TYPE_KEY:    binding.type = launcher::InputBinding::Type::Key; break;
		default:          return std::nullopt;   // CEC remote buttons mean nothing to an emulator
		}

		return binding;
	}

	static std::vector<launcher::Controller> readControllers()
	{
		std::vector<launcher::Controller> controllers;

		for (const auto& [player, config] : InputManager::getInstance()->getPlayersConfigs())
		{
			if (config == nullptr)
				continue;

			launcher::Controller pad;
			pad.player = player + 1;
			pad.deviceIndex = config->getDeviceIndex();
			pad.guid = config->getDeviceGUIDString();
			pad.name = config->getDeviceName();
			pad.devicePath = config->getDevicePath();
			pad.buttonCount = config->getDeviceNbButtons();
			pad.hatCount = config->getDeviceNbHats();
			pad.axisCount = config->getDeviceNbAxes();

			for (const auto& [name, input] : config->getInputs())
				if (auto binding = toBinding(input))
					pad.inputs[name] = *binding;

			controllers.push_back(std::move(pad));
		}

		return controllers;
	}

	static std::string orDefault(const std::string& path, const std::string& fallback)
	{
		return path.empty() ? fallback : path;
	}

	static launcher::LaunchPaths readPaths()
	{
		launcher::LaunchPaths paths;
		paths.bios = Paths::getBiosPath();
		paths.saves = orDefault(Paths::getSavesPath(), Paths::getDataPath() + "/saves");
		paths.screenshots = orDefault(Paths::getScreenShotPath(), Paths::getDataPath() + "/screenshots");
		paths.cache = Paths::getCachePath();
		paths.runtime = Paths::getRuntimePath();
		paths.emulatorConfigs = Paths::getConfigPath() + "/emulators";
		paths.cores = CatalogInstaller::coresPath();

		for (const auto& dir : { Paths::getUserVideoFilters(), Paths::getVideoFilters() })
			if (!dir.empty())
				paths.videoFilters.push_back(dir);

		for (const auto& dir : { Paths::getUserShadersPath(), Paths::getShadersPath() })
			if (!dir.empty())
				paths.shaders.push_back(dir);

		for (const auto& dir : { Paths::getUserDecorationsPath(), Paths::getDecorationsPath() })
			if (!dir.empty())
				paths.decorations.push_back(dir);

		return paths;
	}

	std::string coreFile(const std::string& core)
	{
		const auto file = launcher::findCore(core, readPaths());
		return file ? file->string() : "";
	}

	static launcher::Netplay readMatch(const VersusMatch& match)
	{
		launcher::Netplay netplay;
		netplay.mode = match.isHost() ? launcher::Netplay::Mode::Host : launcher::Netplay::Mode::Client;
		netplay.password = match.password;
		netplay.nickname = match.nickname;
		netplay.announce = match.announce;
		netplay.relay = match.relay;
		if (match.room)
		{
			netplay.host = "127.0.0.1";
			netplay.port = match.bridgePort;
			netplay.password.clear();   // the bridge gives it
			netplay.session = match.room->session;
		}
		return netplay;
	}

	// The configuration that nobody can change during the game
	static std::optional<launcher::Challenge> readLock(const LaunchGameOptions& options)
	{
		if (options.versus != nullptr)
			return launcher::Challenge{ ChallengeSession::freePort(), {}, "versus" };
		if (options.challenge != nullptr)
			return launcher::Challenge{ ChallengeSession::freePort(), options.challenge->coreOptions() };
		return std::nullopt;
	}

	static std::optional<launcher::Netplay> readNetplay(const LaunchGameOptions& options)
	{
		if (options.versus != nullptr)
			return readMatch(*options.versus);

		launcher::Netplay netplay;

		switch (options.netPlayMode)
		{
		case SERVER:    netplay.mode = launcher::Netplay::Mode::Host; break;
		case CLIENT:    netplay.mode = launcher::Netplay::Mode::Client; break;
		case SPECTATOR: netplay.mode = launcher::Netplay::Mode::Spectator; break;
		default:        return std::nullopt;
		}

		if (netplay.mode != launcher::Netplay::Mode::Host)
		{
			netplay.host = options.ip;
			if (options.port > 0)
				netplay.port = options.port;
			netplay.password = options.netplayClientPassword;
			netplay.session = options.session;
		}

		return netplay;
	}

	static launcher::SaveState readSaveState(const SaveState* state)
	{
		launcher::SaveState result;
		if (state == nullptr || !state->isSlotValid())
			return result;

		if (state->slot == -1)
			result.autoSave = true;
		else if (state->slot >= 0)
			result.slot = state->slot;

		result.file = state->fileName;
		return result;
	}

	// A normal launch keeps the slot of the most recent state, so RetroArch's
	// in-game "load state" shortcut loads the game the player actually saved,
	// not slot 0. Auto-index then continues from there.
	static std::optional<int> latestSaveSlot(FileData* game)
	{
		if (game == nullptr || !SaveStateRepository::isEnabled(game))
			return std::nullopt;

		auto repository = game->getSourceFileData()->getSystem()->getSaveStateRepository();
		int latest = -1;
		for (const SaveState* state : repository->getSaveStates(game->getSourceFileData()))
			if (state->slot >= 0)
				latest = std::max(latest, state->slot);

		return latest >= 0 ? std::optional<int>(latest) : std::optional<int>(0);
	}

	Selection selectEmulator(FileData* game, const LaunchGameOptions& options)
	{
		// The addresses of a challenge or of a match are only right with its core
		if (options.challenge != nullptr)
			return { "libretro", options.challenge->core };
		if (options.versus != nullptr)
			return { "libretro", options.versus->versus->core };

		Selection selection{ game->getEmulator(), game->getCore() };

		// A save state made with another emulator or core is loaded with that one.
		// The default state configuration has an empty emulator: keep the game's
		// normal emulator instead of turning the launch into an empty selection.
		if (options.saveStateInfo != nullptr && options.saveStateInfo->isSlotValid() &&
		    SaveStateSelection::hasExplicitEmulator(options.saveStateInfo->config.get()) &&
		    !options.saveStateInfo->config->isActiveConfig(game))
		{
			selection.emulator = SaveStateSelection::emulatorFor(selection.emulator, options.saveStateInfo->config.get());
			selection.core = SaveStateSelection::coreFor(selection.core, options.saveStateInfo->config.get());
		}

		// A netplay client must run the core of the host
		if (options.netPlayMode == CLIENT && !options.core.empty() && options.core != selection.core)
		{
			for (auto& emulator : game->getSystem()->getEmulators())
			{
				for (auto& core : emulator.cores)
				{
					if (core.name == options.core)
						return { emulator.name, core.name };
				}
			}
		}

		return selection;
	}

	std::unique_ptr<launcher::Launch> create(FileData* game, const LaunchGameOptions& options)
	{
		// A game shown in a collection (favorites, last played, all games...) belongs to the
		// collection's system there: it runs as the game of its own system, with that system's
		// settings and decorations
		if (game != nullptr)
			game = game->getSourceFileData();

		if (game == nullptr || game->getSystem() == nullptr)
			return nullptr;

		Selection selection = selectEmulator(game, options);
		if (!launcher::Registry::instance().contains(selection.emulator))
			return nullptr;

		SystemData* system = game->getSystem();

		// "eslauncher=0" (globally, per system or per game) keeps the es_systems.cfg command
		auto conf = SystemConf::getInstance();
		for (const std::string& prefix : { game->getConfigurationName(), system->getName(), std::string("global") })
		{
			std::string value = conf->get(prefix + ".eslauncher");
			if (value == "0" && !options.isLocked())   // only es-launcher can lock a game
				return nullptr;
			if (value == "1")
				break;
		}

		launcher::LaunchContext ctx;
		ctx.game.rom = game->getPath();
		ctx.game.name = game->getName();
		ctx.game.system = system->getName();
		ctx.game.systemName = system->getFullName();
		ctx.emulator = selection.emulator;
		ctx.core = selection.core;
		ctx.settings = launcher::Settings(readLayer("global."), readLayer(system->getName() + "."), readLayer(game->getConfigurationName() + "."));
		ctx.controllers = readControllers();
		ctx.paths = readPaths();

		// What the emulator catalog installed: es-launcher prefers it to what is in PATH
		for (const auto& [id, item] : CatalogInstaller::loadInstalled().emulators)
			if (!item.command.empty())
				ctx.installedEmulators[id] = item.command;

		ctx.netplay = readNetplay(options);
		ctx.saveState = readSaveState(options.saveStateInfo);
		ctx.currentSlot = latestSaveSlot(game);
		ctx.challenge = readLock(options);
		ctx.screenWidth = Renderer::getScreenWidth();
		ctx.screenHeight = Renderer::getScreenHeight();

		return std::make_unique<launcher::Launch>(std::move(ctx));
	}
}
