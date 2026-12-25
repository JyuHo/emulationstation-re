#include "SaveStateRepository.h"
#include "SystemData.h"
#include "FileData.h"
#include "SaveStateConfigFile.h"
#include "SaveStateSlots.h"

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

// Keep the states of a game contiguous from the layout's first slot, see SaveStateSlots.h;
// copyToSlot also renames the screenshots.
void SaveStateRepository::renumberSlots(FileData* game, const std::shared_ptr<SaveStateConfig>& config)
{
	if (!isEnabled(game))
		return;

	auto repo = game->getSourceFileData()->getSystem()->getSaveStateRepository();
	repo->refresh();

	const auto states = repo->getSaveStates(game, config);

	std::vector<int> slots;
	for (const SaveState* state : states)
		slots.push_back(state->slot);

	for (const auto& [state, slot] : SaveStateSlots::renumber(slots, config == nullptr ? 0 : config->firstslot))
		states[state]->copyToSlot(slot, true);
}
