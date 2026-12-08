#pragma once

#include <string>

// A row in the key mapping editor: the action name, its localized label and
// the icon(s) used to draw it. A combination uses two icons.
struct MappingInfo
{
	std::string name;
	std::string dispName;
	std::string icon;
	std::string combination = {};   // empty but for the hotkey combinations
};
