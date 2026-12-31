#include "GameLauncher.h"

#include "FileData.h"
#include "GameLauncherFiles.h"
#include "GamePads.h"
#include "InputConfig.h"
#include "InputManager.h"
#include "LaunchLock.h"
#include "Paths.h"
#include "SaveState.h"
#include "SaveStateRepository.h"
#include "SaveStateSelection.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "catalog/CatalogInstaller.h"
#include "challenges/Challenge.h"
#include "es-launcher/FindCore.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "renderers/Renderer.h"
#include "versus/VersusMatch.h"

#include <algorithm>
#include <filesystem>
#include <vector>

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
			pad.mapping = GamePads::mapping(config->getDeviceId());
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

	static launcher::LaunchPaths readPaths()
	{
		launcher::LaunchPaths paths;
		paths.bios = Paths::getBiosPath();
		const std::string dataPath = Paths::getDataPath();
		std::string fallback;
		es_game_subpath(Utils::RustText::view(dataPath), Utils::RustText::view("saves"), &fallback, Utils::RustText::append);
		es_game_path_or_default(Utils::RustText::view(Paths::getSavesPath()), Utils::RustText::view(fallback), &fallback, Utils::RustText::append);
		paths.saves = fallback;
		std::string screenshotsFallback;
		es_game_subpath(Utils::RustText::view(dataPath), Utils::RustText::view("screenshots"), &screenshotsFallback, Utils::RustText::append);
		es_game_path_or_default(Utils::RustText::view(Paths::getScreenShotPath()), Utils::RustText::view(screenshotsFallback), &screenshotsFallback, Utils::RustText::append);
		paths.screenshots = screenshotsFallback;
		paths.cache = Paths::getCachePath();
		paths.runtime = Paths::getRuntimePath();
		std::string emulatorConfigs;
		es_game_subpath(Utils::RustText::view(Paths::getConfigPath()), Utils::RustText::view("emulators"), &emulatorConfigs, Utils::RustText::append);
		paths.emulatorConfigs = emulatorConfigs;
		paths.cores = CatalogInstaller::coresPath();

		const auto addPaths = [](const std::string& first, const std::string& second, std::vector<std::filesystem::path>& target)
		{
			const EsText folders[2] = { Utils::RustText::view(first), Utils::RustText::view(second) };
			std::vector<std::string> kept;
			es_game_non_empty_paths({ folders, 2 }, &kept, Utils::RustText::addItem);
			for (const std::string& folder : kept)
				target.push_back(folder);
		};
		addPaths(Paths::getUserVideoFilters(), Paths::getVideoFilters(), paths.videoFilters);
		addPaths(Paths::getUserShadersPath(), Paths::getShadersPath(), paths.shaders);
		addPaths(Paths::getUserDecorationsPath(), Paths::getDecorationsPath(), paths.decorations);

		return paths;
	}

	std::string coreFile(const std::string& core)
	{
		const auto file = launcher::findCore(core, readPaths());
		return file ? file->string() : "";
	}

	static std::optional<launcher::Netplay> readNetplay(const LaunchGameOptions& options)
	{
		if (options.versus != nullptr)
			return LaunchLock::readMatch(*options.versus);

		EsGameNetplay data = {};
		if (!es_game_netplay(options.netPlayMode, Utils::RustText::view(options.ip), options.port,
		        Utils::RustText::view(options.netplayClientPassword), Utils::RustText::view(options.session), &data))
			return std::nullopt;

		launcher::Netplay netplay;
		switch (data.mode)
		{
		case 1:
			netplay.mode = launcher::Netplay::Mode::Host;
			break;
		case 2:
			netplay.mode = launcher::Netplay::Mode::Client;
			break;
		case 3:
			netplay.mode = launcher::Netplay::Mode::Spectator;
			break;
		default:
			return std::nullopt;
		}

		if (netplay.mode != launcher::Netplay::Mode::Host)
		{
			netplay.host = Utils::RustText::text(data.host);
			if (data.port > 0)
				netplay.port = data.port;
			netplay.password = Utils::RustText::text(data.password);
			netplay.session = Utils::RustText::text(data.session);
		}

		return netplay;
	}

	static launcher::SaveState readSaveState(const SaveState* state)
	{
		launcher::SaveState result;
		const bool valid = state != nullptr && state->isSlotValid();
		const EsSaveStateChoice choice = es_game_save_state(valid, valid ? state->slot : -1);
		result.autoSave = choice.autoSave;
		if (choice.hasSlot)
			result.slot = choice.slot;
		if (choice.hasFile)
			result.file = state->fileName;
		return result;
	}

	// A normal launch keeps the slot of the most recent state, so RetroArch's
	// in-game "load state" shortcut loads the game the player actually saved,
	// not slot 0. Auto-index then continues from there.
	static std::optional<int> latestSaveSlot(FileData* game)
	{
		if (game == nullptr)
			return std::nullopt;

		const bool enabled = SaveStateRepository::isEnabled(game);
		std::vector<int32_t> slots;
		if (enabled)
		{
			auto repository = game->getSourceFileData()->getSystem()->getSaveStateRepository();
			for (const SaveState* state : repository->getSaveStates(game->getSourceFileData()))
				slots.push_back(state->slot);
		}

		const int32_t latest = es_game_latest_save_slot(enabled, slots.data(), slots.size());
		return latest >= 0 ? std::optional<int>(latest) : std::nullopt;
	}

	Selection selectEmulator(FileData* game, const LaunchGameOptions& options)
	{
		using Utils::RustText::text;
		using Utils::RustText::view;

		// The addresses of a challenge or of a match are only right with its core
		const std::string gameEmulator = game->getEmulator();
		const std::string gameCore = game->getCore();
		const bool hasChallenge = options.challenge != nullptr;
		const std::string challengeCore = hasChallenge ? options.challenge->core : "";
		const bool hasVersus = options.versus != nullptr;
		const bool versusFlycast = hasVersus && options.versus->versus->isFlycast;
		const std::string versusCore = hasVersus ? options.versus->versus->core : "";
		const EsGameSelection base = es_game_base_selection(view(gameEmulator), view(gameCore), hasChallenge, view(challengeCore),
		    hasVersus, versusFlycast, view(versusCore));
		Selection selection{ text(base.emulator), text(base.core) };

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
			std::vector<EsText> emulators;
			std::vector<EsText> cores;
			for (auto& emulator : game->getSystem()->getEmulators())
			{
				for (auto& core : emulator.cores)
				{
					emulators.push_back(view(emulator.name));
					cores.push_back(view(core.name));
				}
			}

			const int32_t index = es_game_netplay_core(view(selection.core), view(options.core), { cores.data(), cores.size() });
			if (index >= 0 && static_cast<size_t>(index) < emulators.size())
				return { text(emulators[index]), text(cores[index]) };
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
			const std::string value = conf->get(prefix + ".eslauncher");
			const EsLauncherAction action = es_game_eslauncher_action(Utils::RustText::view(value), options.isLocked());
			if (action == EsLauncherAction::Disable)   // only es-launcher can lock a game
				return nullptr;
			if (action == EsLauncherAction::Use)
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
		ctx.challenge = LaunchLock::read(options);
		ctx.screenWidth = Renderer::getScreenWidth();
		ctx.screenHeight = Renderer::getScreenHeight();

		return std::make_unique<launcher::Launch>(std::move(ctx));
	}
}
