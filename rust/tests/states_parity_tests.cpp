// Compares what is found of the saved states in Rust with the C++ code it replaced (reference/): the names of the
// files, and the slots. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldStates.h"

#include "SaveStateLayouts.h"

#include <cstdio>
#include <random>
#include <set>

namespace
{
	using Utils::RustText::text;

	int failures = 0;
	std::mt19937 generator(20261224);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	const std::string& pick(const std::vector<std::string>& list)
	{
		return list[below(list.size())];
	}

	void check(const std::string& old, const std::string& now, const std::string& what)
	{
		if (old != now && ++failures <= 10)
			printf("FAILED %s\n--- old\n%s\n--- new\n%s\n", what.c_str(), old.c_str(), now.c_str());
	}

	std::string described(const OldStates::State& state)
	{
		return state.rom + "|" + state.romExtra + "|" + std::to_string(state.slot) + "|" + state.fileGenerator + "|" + state.imageGenerator + "|" + state.image;
	}

	std::vector<SaveStateConfig> layouts()
	{
		std::vector<SaveStateConfig> all;
		for (const char* emulator : { "pcsx2", "dolphin", "duckstation", "ppsspp", "mupen64plus", "azahar" })
			for (const auto& layout : SaveStateLayouts::builtIn(emulator))
				all.push_back(*layout);

		// The one of RetroArch, then what a player could write
		SaveStateConfig retroarch;
		retroarch.file = "{{romfilename}}.state{{slot}}";
		retroarch.image = "{{romfilename}}.state{{slot}}.png";
		retroarch.autosave = true;
		retroarch.autosave_file = "{{romfilename}}.state.auto";
		retroarch.autosave_image = "{{romfilename}}.state.auto.png";
		all.push_back(retroarch);
		SaveStateConfig other = retroarch;
		other.autosave = false;
		all.push_back(other);
		other.slotGroup = 5;
		all.push_back(other);
		other = retroarch;
		other.autosave_image = "";
		other.romGroup = 0;
		all.push_back(other);
		other = retroarch;
		other.file = "";
		all.push_back(other);
		return all;
	}

	void testNames(int count)
	{
		static const std::vector<std::string> games = { "Mario", "Zelda (USA).state1", "SLUS-21423", "SLUS-00594", "GALE01", "ULUS10041_1.00", "0004000000030600", "Test Game (U) [!]-2B3873BA", "\xC3\xA9t\xC3\xA9", "" };
		int found = 0;
		for (const SaveStateConfig& layout : layouts())
			for (int i = 0; i < count; i++)
			{
				const std::string& pattern = below(4) ? layout.file : (below(2) ? layout.autosave_file : layout.image);
				std::string name = OldStates::replaceGameTokens(pattern, pick(games), pick({ "7EA439F5", "0", "" }));
				name = OldStates::replaceSlotTokens(name, static_cast<int>(below(130)) - 1) + (below(6) ? "" : pick({ ".png", ".bak", "1" }));

				OldStates::State old;
				const bool isState = OldStates::read(layout, name, old);
				found += isState;
				OldStates::State now;
				const bool isRead = layout.readFile(name, &now, [](void* out, const EsState* state)
				    { *static_cast<OldStates::State*>(out) = { text(state->game), text(state->extra), state->slot, text(state->filePattern), text(state->imagePattern), text(state->image) }; });
				check(isState ? described(old) : "none", isRead ? described(now) : "none", layout.emulator + ", " + name);
			}
		printf("%d names of states\n", found);
	}

	std::vector<std::pair<int, int>> renumbered(const std::vector<int>& slots, int first)
	{
		std::pair<const std::vector<int>*, std::vector<std::pair<int, int>>> moves = { &slots, {} };
		es_state_renumber({ slots.data(), slots.size() }, first, &moves, [](void* out, size_t state, int32_t slot)
		    {
			auto& [all, found] = *static_cast<decltype(moves)*>(out);
			found.emplace_back(all->at(state), slot); });
		return moves.second;
	}

	// How many states are left once they are moved: one that takes the place of another loses it
	size_t statesLeft(const std::vector<int>& slots, const std::vector<std::pair<int, int>>& moves)
	{
		std::set<int> files(slots.begin(), slots.end());
		for (const auto& [from, to] : moves)
		{
			files.erase(from);
			files.insert(to);
		}
		return files.size();
	}

	void testSlots(int count)
	{
		int kept = 0;
		for (int i = 0; i < count; i++)
		{
			const int first = static_cast<int>(below(3));
			std::set<int> chosen;
			for (size_t state = below(8); state > 0; state--)
				chosen.insert(static_cast<int>(below(12)) - 1);
			std::vector<int> slots(chosen.begin(), chosen.end());
			std::ranges::shuffle(slots, generator);

			std::string what = "first " + std::to_string(first) + ", slots";
			for (const int slot : slots)
				what += " " + std::to_string(slot);
			check(std::to_string(OldStates::getNextFreeSlot(slots, first)), std::to_string(es_state_next_slot({ slots.data(), slots.size() }, first)), what + ", next");

			const auto old = OldStates::renumberSlots(slots, first);
			const auto now = renumbered(slots, first);
			check(std::to_string(slots.size()), std::to_string(statesLeft(slots, now)), what + ", states left");
			// The old code lost states when some were before the first slot
			if (std::ranges::any_of(slots, [first](int slot)
			        { return slot >= 0 && slot < first; }))
			{
				kept += statesLeft(slots, old) < slots.size();
				continue;
			}
			check(OldStates::renumberSlots(slots, first) == now ? "" : "same moves", "", what + ", moves");
		}
		printf("%d lists where the old code lost a state\n", kept);
		check("lost", kept > 0 ? "lost" : "", "the old code");
	}
}   // namespace

int main()
{
	testNames(4000);
	testSlots(20000);
	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
