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
		    : mGame(game), mNumbers(es_state_emulators_new())
		{
		}

		~EmulatorNumbers()
		{
			es_state_emulators_close(mNumbers);
		}

		EmulatorNumbers(const EmulatorNumbers&) = delete;
		EmulatorNumbers& operator=(const EmulatorNumbers&) = delete;

		int of(const std::shared_ptr<SaveStateConfig>& config)
		{
			const bool isActive = config == nullptr || config->isActiveConfig(mGame);
			const std::string directory = config == nullptr ? "" : config->directory;
			const std::string emulator = config == nullptr ? "" : config->emulator;
			const std::string core = config == nullptr ? "" : config->core;
			const std::string file = config == nullptr ? "" : config->file;
			return es_state_emulator_number(mNumbers, view(directory), view(emulator), view(core), view(file), isActive);
		}

	  private:
		FileData* mGame;
		EsStateEmulators* mNumbers;
	};

	std::string stateText(EsStatePiece piece)
	{
		const std::string words = Utils::RustText::text(piece.text);
		return piece.isTranslated ? _(words.c_str()) : words;
	}

	void sayStateText(void* out, EsStatePiece piece)
	{
		static_cast<std::string*>(out)->append(stateText(piece));
	}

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
	es_state_tile_title(kind, state->slot, &name, sayStateText);

	std::string picture;
	es_state_tile_picture(view(state->getScreenShot()), view(mGame->getImagePath()), &picture, Utils::RustText::append);
	mGrid->add(name + state->creationDate.toLocalTimeString() + emulatorOf(state, mGame), picture, SaveStateItem(state));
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
		items.push_back({ state->creationDate.getTime(), state->slot, emulators.of(state->config), es_state_is_incremental(canIncrement, state->config != nullptr, state->config != nullptr && state->config->incremental, isIncremental) });

	std::vector<EsStateTile> tiles;
	const bool hasAutoSave = es_state_has_auto_save(mRepository->supportsAutoSave(), mGame->getCurrentGameSetting("autosave") == "1");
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
