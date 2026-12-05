#include "SaveStateRepository.h"
#include "SystemData.h"
#include "FileData.h"
#include "SaveStateConfigFile.h"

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

	auto emul = game->getEmulator();
	auto core = game->getCore();

	auto confs = SaveStateConfigFile::getSaveStateConfigs(game->getSourceFileData()->getSystem());
	for (const auto& conf : confs)
	{
		if (conf->emulator == emul && conf->core == core)
		{
			current = conf;
			break;
		}
	}

	if (!current)
	{
		for (const auto& conf : confs)
		{
			if (conf->emulator == emul)
			{
				current = conf;
				break;
			}
		}
	}

	if (!current && confs.size())
		current = confs[0];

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