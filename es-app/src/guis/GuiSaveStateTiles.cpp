// The tiles of the window of the save states: Rust gives which ones there are and their order, from
// rust/es-utils/src/state_tiles.rs
#include "guis/GuiSaveState.h"

#include "FileData.h"
#include "LocaleES.h"
#include "SaveStateRepository.h"
#include "SystemConf.h"
#include "utils/RustText.h"

#include <algorithm>

using Utils::RustText::view;

namespace
{
	// 0 for the emulator that is used, then one number for each of the others
	class EmulatorNumbers
	{
	  public:
		explicit EmulatorNumbers(FileData* game)
		    : mGame(game)
		{
		}

		int of(const std::shared_ptr<SaveStateConfig>& config)
		{
			if (config == nullptr || config->isActiveConfig(mGame))
				return 0;

			const auto known = std::find_if(mOthers.cbegin(), mOthers.cend(), [&config](const auto& other)
			    { return other->equals(config); });
			const int number = 1 + static_cast<int>(known - mOthers.cbegin());
			if (known == mOthers.cend())
				mOthers.push_back(config);
			return number;
		}

	  private:
		FileData* mGame;
		std::vector<std::shared_ptr<SaveStateConfig>> mOthers;
	};

	std::string emulatorOf(const SaveState* state, FileData* game)
	{
		const auto& config = state->config;
		if (config == nullptr || config->emulator.empty() || config->isActiveConfig(game))
			return "";

		std::string name = "\r\n";
		es_state_tile_emulator(view(config->emulator), view(config->core), &name, Utils::RustText::append);
		return name;
	}
}   // namespace

void GuiSaveState::addTile(SaveState* state, EsStateTileKind kind)
{
	std::string name;
	if (kind == EsStateTileKind::AutoSave)
		name = _("AUTO SAVE") + std::string("\r\n");
	else if (kind == EsStateTileKind::Slot)
		name = _("SLOT") + std::string(" ") + std::to_string(state->slot) + "\r\n";

	const std::string picture = state->getScreenShot();
	mGrid->add(name + state->creationDate.toLocalTimeString() + emulatorOf(state, mGame), picture.empty() ? mGame->getImagePath() : picture, SaveStateItem(state));
}

void GuiSaveState::loadGrid()
{
	mGrid->clear();
	mGrid->onSizeChanged();   // To Rebuild tiles

	auto states = mRepository->getSaveStates(mGame);
	std::erase(states, nullptr);

	const bool canIncrement = SystemConf::getIncrementalSaveStates();
	const bool isIncremental = canIncrement && mRepository->supportsIncrementalSaveStates();
	EmulatorNumbers emulators(mGame);
	std::vector<EsSaveState> items;
	for (const auto* state : states)
		items.push_back({ state->creationDate.getTime(), state->slot, emulators.of(state->config), canIncrement && state->config != nullptr ? state->config->incremental : isIncremental });

	std::vector<EsStateTile> tiles;
	const bool hasAutoSave = mRepository->supportsAutoSave() && mGame->getCurrentGameSetting("autosave") == "1";
	es_state_tiles({ items.data(), items.size() }, hasAutoSave, &tiles, [](void* tiles, EsStateTile tile)
	    { static_cast<std::vector<EsStateTile>*>(tiles)->push_back(tile); });

	for (const auto& tile : tiles)
	{
		if (tile.kind == EsStateTileKind::NewGame)
			mGrid->add(_("START NEW GAME"), ":/freeslot.svg", SaveStateItem(mRepository->getDefaultNewGameSaveState()));
		else if (tile.kind == EsStateTileKind::NewAutoSave)
			mGrid->add(_("START NEW AUTO SAVE"), ":/freeslot.svg", SaveStateItem(mRepository->getDefaultAutoSaveSaveState()));
		else
			addTile(states[tile.place], tile.kind);
	}
}
