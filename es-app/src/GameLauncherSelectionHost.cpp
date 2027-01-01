// The host that gives the game, the save state and the NetPlay cores of a launch to the selection rules of Rust.
#include "GameLauncherSelectionHost.h"

#include "FileData.h"
#include "LaunchGameOptions.h"
#include "SaveState.h"
#include "SaveStateConfig.h"
#include "SystemData.h"
#include "challenges/Challenge.h"
#include "es_rust_app_custom_filters.h"
#include "utils/RustText.h"
#include "versus/VersusMatch.h"

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	struct ActiveContext
	{
		FileData* game;
		SaveStateConfig* config;
	};

	bool saveStateIsActive(void* context) noexcept
	{
		const ActiveContext* active = static_cast<const ActiveContext*>(context);
		return active->config != nullptr && active->config->isActiveConfig(active->game);
	}

	void eachNetplayCore(void* context, void* out, EsGameCorePairAdd add) noexcept
	{
		FileData* game = static_cast<FileData*>(context);
		if (game == nullptr || game->getSystem() == nullptr)
			return;

		for (const EmulatorData& emulator : game->getSystem()->getEmulators())
			for (const CoreData& core : emulator.cores)
				add(out, view(emulator.name), view(core.name));
	}
}   // namespace

GameLauncher::Selection GameLauncher::selectEmulatorFromRules(FileData* game, const LaunchGameOptions& options)
{
	const std::string gameEmulator = game->getEmulator();
	const std::string gameCore = game->getCore();
	const bool hasChallenge = options.challenge != nullptr;
	const std::string challengeCore = hasChallenge ? options.challenge->core : "";
	const bool hasVersus = options.versus != nullptr;
	const bool versusFlycast = hasVersus && options.versus->versus->isFlycast;
	const std::string versusCore = hasVersus ? options.versus->versus->core : "";

	const SaveState* state = options.saveStateInfo;
	const bool hasInfo = state != nullptr;
	const bool validSlot = hasInfo && state->isSlotValid();
	SaveStateConfig* config = hasInfo ? state->config.get() : nullptr;
	const std::string configEmulator = config != nullptr ? config->emulator : "";
	const std::string configCore = config != nullptr ? config->core : "";
	ActiveContext active{ game, config };
	const EsGameSaveStateInput saveState = { hasInfo, validSlot, view(configEmulator), view(configCore), &active, saveStateIsActive };
	const EsGameNetplayInput netplay = { options.netPlayMode == CLIENT, view(options.core), game, eachNetplayCore };

	const EsSelectedEmulator selected = es_game_select_emulator(view(gameEmulator), view(gameCore), hasChallenge, view(challengeCore),
	    hasVersus, versusFlycast, view(versusCore), &saveState, &netplay);
	return { text(selected.emulator), text(selected.core) };
}
