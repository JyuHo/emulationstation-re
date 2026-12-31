// Tells if a button is held on a pad: the game under the control center only stops when none is, since a stopped
// game would not see its release.
#include "ControlCenterInternal.h"
#include "es_rust_control_center.h"

#include <SDL3/SDL.h>

#include <cstdlib>

namespace
{
	// An axis is held when it left its place at rest, which is an end for the triggers
	bool isAxisHeld(SDL_Joystick* joystick, int axis)
	{
		Sint16 rest = 0;
		SDL_GetJoystickAxisInitialState(joystick, axis, &rest);
		return es_control_center_axis_held(SDL_GetJoystickAxis(joystick, axis), rest);
	}

	bool isHeld(SDL_Joystick* joystick)
	{
		for (int i = 0; i < SDL_GetNumJoystickButtons(joystick); ++i)
			if (SDL_GetJoystickButton(joystick, i))
				return true;
		for (int i = 0; i < SDL_GetNumJoystickHats(joystick); ++i)
			if (SDL_GetJoystickHat(joystick, i) != SDL_HAT_CENTERED)
				return true;
		for (int i = 0; i < SDL_GetNumJoystickAxes(joystick); ++i)
			if (isAxisHeld(joystick, i))
				return true;
		return false;
	}
}   // namespace

namespace ControlCenterDetail
{
	bool isAnyButtonHeld()
	{
		int count = 0;
		SDL_JoystickID* ids = SDL_GetJoysticks(&count);
		bool isAnyHeld = false;
		for (int i = 0; i < count && !isAnyHeld; ++i)
		{
			SDL_Joystick* joystick = SDL_GetJoystickFromID(ids[i]);   // none if it is not open
			isAnyHeld = joystick != nullptr && isHeld(joystick);
		}
		SDL_free(ids);
		return isAnyHeld;
	}
}   // namespace ControlCenterDetail
