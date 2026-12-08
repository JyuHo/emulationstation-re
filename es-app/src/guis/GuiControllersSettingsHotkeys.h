#pragma once

#include <string>
#include <vector>

// A controller button that can be part of a hotkey.
struct hotkeyInputDefinition
{
	std::string code;
	std::string name;
};

// An action a hotkey can trigger.
struct hotkeyTargetDefinition
{
	std::string code;
	std::string name;
};

std::vector<hotkeyInputDefinition> getHotkeyInputDefinitions();
std::vector<hotkeyTargetDefinition> getHotkeyTargetDefinitions();
