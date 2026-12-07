// Pad reading of the control center: the SDL joystick of each configured pad is found by device
// path first, then by GUID and index, and a binding is pressed when its button, hat or axis says so.
#include "ControlCenterInternal.h"

#include <SDL3/SDL.h>

#include <string>

using es::launcher::Controller;
using es::launcher::InputBinding;

namespace ControlCenterDetail
{
	bool sameInput(const InputBinding& a, const InputBinding& b)
	{
		return a.type == b.type && a.id == b.id && a.value == b.value;
	}

	bool isPressed(SDL_Joystick* joystick, const InputBinding& input)
	{
		switch (input.type)
		{
		case InputBinding::Type::Button:
			return SDL_GetJoystickButton(joystick, input.id);
		case InputBinding::Type::Hat:
			return (SDL_GetJoystickHat(joystick, input.id) & static_cast<unsigned>(input.value)) != 0;
		case InputBinding::Type::Axis:
		{
			const int value = SDL_GetJoystickAxis(joystick, input.id);
			return input.value < 0 ? value < -16000 : value > 16000;
		}
		case InputBinding::Type::Key:
			break;
		}

		return false;
	}

	// The SDL joystick of a pad ES configured: by device path, else by GUID and index.
	// The device path is the stable identity when the pad has one; otherwise the GUID is matched,
	// with the index as a tie-breaker between two identical pads.
	SDL_JoystickID findJoystick(const Controller& pad, const SDL_JoystickID* ids, int count)
	{
		for (int i = 0; i < count; ++i)
		{
			const char* path = SDL_GetJoystickPathForID(ids[i]);
			if (path != nullptr && !pad.devicePath.empty() && pad.devicePath == path)
				return ids[i];
		}

		for (int i = 0; i < count; ++i)
		{
			char guid[40];
			SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[i]), guid, sizeof(guid));
			if (pad.guid == guid && (pad.deviceIndex == i || pad.deviceIndex < 0))
				return ids[i];
		}

		return 0;
	}
}   // namespace ControlCenterDetail
