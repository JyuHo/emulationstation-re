#include "SaveStateSlots.h"

#include <algorithm>
#include <numeric>

std::vector<std::pair<size_t, int>> SaveStateSlots::renumber(const std::vector<int>& slots, int first)
{
	std::vector<size_t> order(slots.size());
	std::iota(order.begin(), order.end(), size_t{ 0 });
	std::stable_sort(order.begin(), order.end(), [&slots](size_t a, size_t b)
	    { return slots[a] < slots[b]; });

	std::vector<std::pair<size_t, int>> moves;
	int next = std::max(first, 0);
	for (size_t state : order)
	{
		if (slots[state] < next)
			continue;

		if (slots[state] != next)
			moves.emplace_back(state, next);

		next++;
	}

	return moves;
}
