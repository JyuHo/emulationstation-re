#pragma once

#ifndef ES_APP_SAVE_STATE_SLOTS_H
#define ES_APP_SAVE_STATE_SLOTS_H

#include <cstddef>
#include <utility>
#include <vector>

namespace SaveStateSlots
{
	// The states to move so that their slots follow each other from the first one, in the order to move them in: the
	// index of a state in "slots", and its new slot. A state never goes to the slot of another one: autosaves (-1),
	// and the states before the first slot, as the quick save of Azahar, stay where they are.
	std::vector<std::pair<size_t, int>> renumber(const std::vector<int>& slots, int first);
}   // namespace SaveStateSlots

#endif
