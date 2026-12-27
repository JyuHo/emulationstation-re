#pragma once
#ifndef ES_REFERENCE_OLD_KEY_EDITOR_H
#define ES_REFERENCE_OLD_KEY_EDITOR_H

#include "KeyboardMapping.h"

#include <set>
#include <string>
#include <vector>

// The C++ code that es-utils/src/key_editor.rs replaced.
struct OldKeyEditor
{
	std::vector<KeyMappingFile::PlayerMapping> players;

	bool updateMapping(int player, const std::string& trigger, const std::set<std::string>& targets);
	bool removeMapping(int player, const std::string& trigger);
	bool updateMappingDescription(int player, const std::string& trigger, const std::string& description);
	std::string getMouseMapping(int player);
	bool setMouseMapping(int player, const std::string& trigger);
	void clearAnalogJoysticksMappings(int player, const std::string& trigger);

	struct Row
	{
		std::string name;
		std::string label;
		std::vector<std::string> pictures;
		int mapping;   // or -1
		bool operator==(const Row&) const = default;
	};
	std::vector<Row> rows(bool isEditable);
};

#endif   // ES_REFERENCE_OLD_KEY_EDITOR_H
