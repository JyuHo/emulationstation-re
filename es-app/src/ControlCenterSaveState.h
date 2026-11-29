#pragma once

#include <string>

// One row of the control center's save-state page. The card only needs the text; the runtime
// keeps the SaveState pointer or the melonDS slot needed to load it.
struct ControlCenterSaveState
{
	int slot = -99;
	std::string label;
	std::string date;
	std::string thumbnail;
};
