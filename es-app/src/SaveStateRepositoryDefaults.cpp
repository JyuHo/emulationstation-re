#include "SaveStateRepository.h"
#include "SystemData.h"
#include "FileData.h"
#include "SaveStateConfigFile.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <vector>

SaveState* SaveStateRepository::getDefaultAutoSaveSaveState()
{
	if (_autosave == nullptr)
		_autosave = new SaveState(-1);

	return _autosave;
}

SaveState* SaveStateRepository::getDefaultNewGameSaveState()
{
	if (_newGame == nullptr)
		_newGame = new SaveState(-2);

	return _newGame;
}

SaveState* SaveStateRepository::getEmptySaveState()
{
	return _empty;
}

// Prefer the game's emulator and core, then the emulator alone, then the first
// layout of the system: autosave must still work when a core has no own layout.
SaveState* SaveStateRepository::getGameAutoSave(FileData* game)
{
	std::shared_ptr<SaveStateConfig> current;

	const std::string emul = game->getEmulator();
	const std::string core = game->getCore();

	const auto confs = SaveStateConfigFile::getSaveStateConfigs(game->getSourceFileData()->getSystem());
	std::vector<EsStateLayoutName> names;
	names.reserve(confs.size());
	for (const auto& conf : confs)
		names.push_back({ Utils::RustText::view(conf->emulator), Utils::RustText::view(conf->core) });

	const int32_t place = es_state_choose_auto_save(names.data(), names.size(), Utils::RustText::view(emul), Utils::RustText::view(core));
	if (place >= 0 && static_cast<size_t>(place) < confs.size())
		current = confs[place];

	if (current)
	{
		auto states = getSaveStates(game, current);
		auto it = std::find_if(states.cbegin(), states.cend(), [](const SaveState* x)
		    { return x->slot == -1; });
		if (it != states.cend())
			return *it;
	}

	return getDefaultAutoSaveSaveState();
}