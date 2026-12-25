#pragma once
#ifndef ES_TESTS_OLD_STATES_H
#define ES_TESTS_OLD_STATES_H

// The C++ code that es-utils/src/states.rs replaced, from SaveStateConfigMatch.cpp, SaveStateRepositoryScan.cpp and
// SaveStateRepositorySlots.cpp

#include "SaveStateConfigFile.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace OldStates
{
	using Utils::RustText::append;
	using Utils::RustText::view;

	struct State
	{
		std::string rom;
		std::string romExtra;
		int slot = -1;
		std::string fileGenerator;
		std::string imageGenerator;
		std::string image;
	};

	inline std::vector<std::string> readName(const std::string& pattern, const std::string& name)
	{
		std::vector<std::string> parts;
		es_state_name_read(view(pattern), view(name), &parts, Utils::RustText::addItem);
		return parts;
	}

	inline bool matchSlotFile(const SaveStateConfig& config, const std::string& filename, std::string& romName, int& slot, std::string* extra)
	{
		if (config.file.empty())
			return false;

		const std::vector<std::string> parts = readName(config.file, filename);
		if (parts.size() <= static_cast<size_t>(config.romGroup) || parts.size() <= static_cast<size_t>(config.slotGroup))
			return false;

		romName = parts[config.romGroup];
		slot = static_cast<int>(std::strtol(parts[config.slotGroup].c_str(), nullptr, 10));

		if (extra != nullptr)
			*extra = config.extraGroup > 0 && parts.size() > static_cast<size_t>(config.extraGroup) ? parts[config.extraGroup] : "";

		return !romName.empty();
	}

	inline bool matchAutoFile(const SaveStateConfig& config, const std::string& filename, std::string& romName)
	{
		if (!config.autosave || config.autosave_file.empty())
			return false;

		const std::vector<std::string> parts = readName(config.autosave_file, filename);
		if (parts.size() < 2)
			return false;

		romName = parts[1];
		return !romName.empty();
	}

	inline std::string replaceGameTokens(const std::string& pattern, const std::string& rom, const std::string& extra)
	{
		std::string name;
		es_state_name_game(view(pattern), view(rom), view(extra), &name, append);
		return name;
	}

	inline std::string replaceSlotTokens(const std::string& pattern, int slot)
	{
		std::string name;
		es_state_name_slot(view(pattern), slot, &name, append);
		return name;
	}

	// SaveStateRepository::refresh
	inline bool read(const SaveStateConfig& config, const std::string& fileName, State& state)
	{
		std::string rom;
		std::string romExtra;
		int slot = -1;
		if (!matchSlotFile(config, fileName, rom, slot, &romExtra) && !matchAutoFile(config, fileName, rom))
			return false;

		const std::string& filePattern = slot < 0 && !config.autosave_file.empty() ? config.autosave_file : config.file;
		const std::string& imagePattern = slot < 0 && !config.autosave_image.empty() ? config.autosave_image : config.image;
		state = { rom, romExtra, slot, replaceGameTokens(filePattern, rom, romExtra), replaceGameTokens(imagePattern, rom, romExtra), "" };
		if (const std::string& pattern = slot < 0 ? config.autosave_image : config.image; !pattern.empty())
			state.image = replaceSlotTokens(replaceGameTokens(pattern, rom, romExtra), slot);
		return true;
	}

	// SaveStateRepository::getNextFreeSlot
	inline int getNextFreeSlot(const std::vector<int>& states, int firstslot)
	{
		if (states.size() == 0)
			return firstslot;

		for (int i = 99999; i >= 0; i--)
			if (std::find(states.cbegin(), states.cend(), i) != states.cend())
				return i + 1;

		return -99;
	}

	// SaveStateRepository::renumberSlots: the slots from and to which each state is moved
	inline std::vector<std::pair<int, int>> renumberSlots(std::vector<int> states, int slot)
	{
		std::vector<std::pair<int, int>> moves;
		std::sort(states.begin(), states.end());
		for (auto state : states)
		{
			if (state < 0)
				continue;

			if (state != slot)
				moves.emplace_back(state, slot);

			slot++;
		}
		return moves;
	}
}   // namespace OldStates

#endif   // ES_TESTS_OLD_STATES_H
