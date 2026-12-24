#pragma once
#ifndef ES_REFERENCE_STATE_NAMES_H
#define ES_REFERENCE_STATE_NAMES_H

#include <regex>
#include <string>

// The C++ code that es-utils/src/state_names.rs replaced.
namespace old_state_names
{
	std::regex buildStateRegex(const std::string& pattern);
	std::string replaceGameTokens(std::string pattern, const std::string& rom, const std::string& extra);
	std::string replaceSlotTokens(std::string ret, int slot);
}   // namespace old_state_names

#endif   // ES_REFERENCE_STATE_NAMES_H
