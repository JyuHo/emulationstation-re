#include "SaveStateRepository.h"
#include "SystemData.h"
#include "FileData.h"
#include "SaveStateConfigFile.h"

#include "es_rust.h"

#include <vector>

static std::vector<int> slotsOf(const std::vector<SaveState*>& states)
{
	std::vector<int> slots;
	slots.reserve(states.size());
	for (const SaveState* state : states)
		slots.push_back(state->slot);
	return slots;
}

int SaveStateRepository::getNextFreeSlot(FileData* game, const std::shared_ptr<SaveStateConfig>& config)
{
	if (!isEnabled(game))
		return -99;

	auto repo = game->getSourceFileData()->getSystem()->getSaveStateRepository();
	auto states = repo->getSaveStates(game, config);

	const std::vector<int> slots = slotsOf(states);
	return es_state_next_slot({ slots.data(), slots.size() }, config != nullptr ? config->firstslot : 0);
}

// Keep the states of a game contiguous from the layout's first slot. None takes the place of another: autosaves (-1),
// and those before the first slot, as the quick save of Azahar, stay where they are. copyToSlot also renames the screenshots.
void SaveStateRepository::renumberSlots(FileData* game, const std::shared_ptr<SaveStateConfig>& config)
{
	if (!isEnabled(game))
		return;

	auto repo = game->getSourceFileData()->getSystem()->getSaveStateRepository();
	repo->refresh();

	auto states = repo->getSaveStates(game, config);
	const std::vector<int> slots = slotsOf(states);
	es_state_renumber({ slots.data(), slots.size() }, config != nullptr ? config->firstslot : 0, &states, [](void* out, size_t state, int32_t slot)
	    { static_cast<std::vector<SaveState*>*>(out)->at(state)->copyToSlot(slot, true); });
}
