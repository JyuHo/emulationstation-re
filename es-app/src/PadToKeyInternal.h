#pragma once

#include <es-launcher/LaunchContext.h>
#include <SDL3/SDL.h>

#include <string>
#include <vector>

// Helpers shared by the PadToKey implementation files.
namespace PadToKeyDetail
{
	bool isModifier(int code);
	void sortTargets(std::vector<int>& keys);
	bool resolveTrigger(const es::launcher::Controller& pad, const std::string& name, es::launcher::InputBinding& out);
	SDL_JoystickID findJoystick(const es::launcher::Controller& pad, const SDL_JoystickID* ids, int count);
	const es::launcher::Controller* playerController(const std::vector<es::launcher::Controller>& controllers, int player);
}   // namespace PadToKeyDetail
