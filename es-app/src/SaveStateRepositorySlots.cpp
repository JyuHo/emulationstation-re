#include "SaveStateRepository.h"
#include "SystemData.h"
#include "FileData.h"
#include "SaveStateConfigFile.h"

#include <algorithm>
#include <vector>

int SaveStateRepository::getNextFreeSlot(FileData* game, const std::shared_ptr<SaveStateConfig>& config)
{
	if (!isEnabled(game))
		return -99;

	auto repo = game->getSourceFileData()->getSystem()->getSaveStateRepository();
	auto states = repo->getSaveStates(game, config);

	if (states.size() == 0)
		return config != nullptr ? config->firstslot : 0;

	for (int i = 99999; i >= 0; i--)
	{
		auto it = std::find_if(states.cbegin(), states.cend(), [i](const SaveState* x)
		    { return x->slot == i; });
		if (it != states.cend())
			return i + 1;
	}

	return -99;
}

// Keep the states of a game contiguous from the layout's first slot, leaving
// autosaves (-1) where they are; copyToSlot also renames the screenshots.
void SaveStateRepository::renumberSlots(FileData* game, const std::shared_ptr<SaveStateConfig>& config)
{
	if (!isEnabled(game))
		return;

	auto repo = game->getSourceFileData()->getSystem()->getSaveStateRepository();
	repo->refresh();

	auto states = repo->getSaveStates(game, config);
	if (states.size() == 0)
		return;

	std::sort(states.begin(), states.end(), [](const SaveState* file1, const SaveState* file2)
	    { return file1->slot < file2->slot; });

	int slot = config == nullptr ? 0 : config->firstslot;

	for (auto state : states)
	{
		if (state->slot < 0)
			continue;

		if (state->slot != slot)
			state->copyToSlot(slot, true);

		slot++;
	}
}