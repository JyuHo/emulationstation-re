#pragma once
#ifndef ES_APP_GAME_PADS_H
#define ES_APP_GAME_PADS_H

// The pads while a game runs: the emulator has the focus, and ES opens them again to read the buttons that the player
// chose. What counts as a pressed button is in rust/es-utils/src/game_pads.rs.

#include <es-launcher/LaunchContext.h>
#include <SDL3/SDL.h>

namespace GamePads
{
	// The joystick of a pad of ES, or 0: by its device, else by its kind and its place. With `inAnyPlace`, the first
	// one of this kind when they changed places.
	SDL_JoystickID find(const es::launcher::Controller& pad, const SDL_JoystickID* ids, int count, bool inAnyPlace = false);

	// What SDL knows of the pad, as in SDL_GAMECONTROLLERCONFIG. Empty when it does not know it
	std::string mapping(SDL_JoystickID id);

	// `kind` is the one of InputBinding::Type
	int state(SDL_Joystick* joystick, int kind, int id);
	bool isPressed(SDL_Joystick* joystick, const es::launcher::InputBinding& input);
	bool isSame(const es::launcher::InputBinding& a, const es::launcher::InputBinding& b);
}   // namespace GamePads

#endif   // ES_APP_GAME_PADS_H
