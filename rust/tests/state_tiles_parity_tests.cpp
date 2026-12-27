// Compares the tiles of the window of the save states with the C++ code they replaced: GuiSaveState::loadGrid. Built with
// -DES_TESTS=ON, run with ctest.

#include "es_rust_state_tiles.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <numeric>
#include <random>
#include <string>
#include <vector>

using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261227);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(bool same, const char* what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what);
	}

	bool oldIsBefore(const EsSaveState& a, const EsSaveState& b)
	{
		if (a.emulator != b.emulator)
			return a.emulator < b.emulator;
		if (a.isIncremental != b.isIncremental)
			return a.isIncremental;
		if (a.isIncremental && a.date != b.date)
			return a.date > b.date;
		return a.slot < b.slot;
	}

	std::vector<std::string> oldTiles(const std::vector<EsSaveState>& states, bool hasAutoSave)
	{
		std::vector<std::string> tiles = { "START NEW GAME" };
		if (hasAutoSave && std::none_of(states.cbegin(), states.cend(), [](const EsSaveState& state)
		        { return state.slot == -1; }))
			tiles.push_back("START NEW AUTO SAVE");

		std::vector<size_t> order(states.size());
		std::iota(order.begin(), order.end(), 0);
		std::stable_sort(order.begin(), order.end(), [&states](size_t a, size_t b)
		    { return oldIsBefore(states[a], states[b]); });
		for (const size_t place : order)
		{
			const auto& state = states[place];
			const std::string name = state.slot == -1 ? "AUTO SAVE" : (state.isIncremental ? "" : "SLOT");
			tiles.push_back(name + "#" + std::to_string(place));
		}
		return tiles;
	}

	std::string nameOf(EsStateTile tile)
	{
		const std::string place = "#" + std::to_string(tile.place);
		switch (tile.kind)
		{
		case EsStateTileKind::NewGame:
			return "START NEW GAME";
		case EsStateTileKind::NewAutoSave:
			return "START NEW AUTO SAVE";
		case EsStateTileKind::AutoSave:
			return "AUTO SAVE" + place;
		case EsStateTileKind::Dated:
			return place;
		default:
			return "SLOT" + place;
		}
	}

	void compareTiles()
	{
		std::vector<EsSaveState> states(below(10));
		for (auto& state : states)
			state = { static_cast<int64_t>(below(6)), static_cast<int32_t>(below(8)) - 1, static_cast<int32_t>(below(3)), below(2) == 0 };
		const bool hasAutoSave = below(2) == 0;

		std::vector<std::string> tiles;
		es_state_tiles({ states.data(), states.size() }, hasAutoSave, &tiles, [](void* tiles, EsStateTile tile)
		    { static_cast<std::vector<std::string>*>(tiles)->push_back(nameOf(tile)); });
		check(tiles == oldTiles(states, hasAutoSave), "tiles");
	}

	void compareEmulator(const std::string& emulator, const std::string& core)
	{
		const std::string expected = core.empty() || emulator == core ? emulator : emulator + ": " + core;
		std::string name;
		es_state_tile_emulator(view(emulator), view(core), &name, Utils::RustText::append);
		check(name == expected, "name of the emulator");
	}
}

int main()
{
	for (int i = 0; i < 50000; ++i)
		compareTiles();
	compareEmulator("libretro", "snes9x");
	compareEmulator("ppsspp", "ppsspp");
	compareEmulator("pcsx2", "");
	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
