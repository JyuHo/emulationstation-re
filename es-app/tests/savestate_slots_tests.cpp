// Unit tests for the new slots of the saved states of a game: none may take the place of another.
// Built with -DES_TESTS=ON, run with ctest.

#include "SaveStateSlots.h"

#include <cstdio>
#include <map>
#include <random>
#include <vector>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, line, expression);
			++failures;
		}
	}

#define CHECK(x) check((x), #x, __LINE__)

	using Moves = std::vector<std::pair<size_t, int>>;

	void testKnownLists()
	{
		CHECK(SaveStateSlots::renumber({}, 1).empty());
		CHECK(SaveStateSlots::renumber({ -1, 0, 1, 2 }, 0).empty());
		CHECK((SaveStateSlots::renumber({ 5, -1, 2 }, 0) == Moves{ { 2, 0 }, { 0, 1 } }));
		// Azahar: the quick save is in slot 0, and the others start from 1
		CHECK(SaveStateSlots::renumber({ 0, 1, 2 }, 1).empty());
		CHECK((SaveStateSlots::renumber({ 0, 1, 3 }, 1) == Moves{ { 2, 2 } }));
		// two files with the same slot
		CHECK(SaveStateSlots::renumber({ 1, 1, 2 }, 1).empty());
	}

	// Moves the states as files, and checks that all of them are still there
	void testNoStateIsLost()
	{
		std::mt19937 random(1);
		for (int list = 0; list < 20000; ++list)
		{
			const int first = static_cast<int>(random() % 3);
			std::vector<int> slots;
			std::map<int, size_t> files;
			for (int slot = -1; slot < 12; ++slot)
				if (random() % 2 == 0)
				{
					files[slot] = slots.size();
					slots.push_back(slot);
				}

			const size_t count = files.size();
			for (const auto& [state, slot] : SaveStateSlots::renumber(slots, first))
			{
				CHECK(files.count(slot) == 0);
				files.erase(slots[state]);
				files[slot] = state;
			}
			CHECK(files.size() == count);

			int next = first;
			for (const auto& [slot, state] : files)
				if (slot >= first)
					CHECK(slot == next++);
		}
	}
}   // namespace

int main()
{
	testKnownLists();
	testNoStateIsLost();
	return failures == 0 ? 0 : 1;
}
