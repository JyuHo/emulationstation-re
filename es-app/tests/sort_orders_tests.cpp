// The orders given to std::sort must be right for all the values, or it can read out of the list.
// Built with -DES_TESTS=ON, run with ctest.

#include "SortOrders.h"

#include <cstdio>
#include <vector>

namespace
{
	int failures = 0;

	void check(bool result, const char* what)
	{
		if (!result && ++failures <= 10)
			std::fprintf(stderr, "FAILED: %s\n", what);
	}

	template <typename Order>
	void testOrder(const std::vector<Order>& items)
	{
		const auto same = [](const Order& a, const Order& b)
		{ return !(a < b) && !(b < a); };
		for (const Order& a : items)
		{
			check(!(a < a), "an item is not before itself");
			for (const Order& b : items)
			{
				check(!(a < b && b < a), "two items are not before each other");
				for (const Order& c : items)
				{
					check(!(a < b && b < c) || a < c, "the order goes on");
					check(!(same(a, b) && same(b, c)) || same(a, c), "the same place goes on");
				}
			}
		}
	}
}   // namespace

int main()
{
	std::vector<SaveStateOrder> states;
	for (int emulator = 0; emulator < 3; ++emulator)
		for (bool isIncremental : { false, true })
			for (int date = 0; date < 3; ++date)
				for (int slot = -1; slot < 2; ++slot)
					states.push_back({ emulator, isIncremental, date, slot });
	testOrder(states);
	check(SaveStateOrder{ 0, true, 1, 5 } < SaveStateOrder{ 1, true, 2, 1 }, "the emulator that is used is first");
	check(SaveStateOrder{ 0, true, 2, 5 } < SaveStateOrder{ 0, true, 1, 1 }, "the newest is first");
	check(SaveStateOrder{ 0, false, 1, 1 } < SaveStateOrder{ 0, false, 2, 5 }, "the slots are in their order");

	std::vector<LobbyOrder> games;
	for (bool isCrcValid : { false, true })
		for (bool coreExists : { false, true })
			games.push_back({ isCrcValid, coreExists });
	testOrder(games);
	check(LobbyOrder{ true, false } < LobbyOrder{ false, true }, "the same file is first");
	check(LobbyOrder{ false, true } < LobbyOrder{ false, false }, "then the core that is here");

	if (failures == 0)
		std::printf("OK\n");
	return failures == 0 ? 0 : 1;
}
