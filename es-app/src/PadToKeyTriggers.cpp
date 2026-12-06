#include "PadToKeyInternal.h"

#include <linux/input-event-codes.h>

#include <algorithm>
#include <utility>

namespace PadToKeyDetail
{
	bool isModifier(int code)
	{
		switch (code)
		{
		case KEY_LEFTCTRL:
		case KEY_RIGHTCTRL:
		case KEY_LEFTALT:
		case KEY_RIGHTALT:
		case KEY_LEFTSHIFT:
		case KEY_RIGHTSHIFT:
		case KEY_LEFTMETA:
		case KEY_RIGHTMETA:
			return true;
		default:
			return false;
		}
	}

	// Modifiers first, so KEY_LEFTCTRL + KEY_Q is a chord and not two unrelated keys.
	void sortTargets(std::vector<int>& keys)
	{
		std::stable_sort(keys.begin(), keys.end(), [](int a, int b)
		    { return isModifier(a) && !isModifier(b); });
	}

	bool resolveTrigger(const es::launcher::Controller& pad, const std::string& name, es::launcher::InputBinding& out)
	{
		if (const es::launcher::InputBinding* direct = pad.find(name))
		{
			out = *direct;
			return true;
		}

		// ES maps a stick with its up/left binding: down/right are the same axis, other sign.
		static const std::pair<const char*, const char*> derived[] = {
			{ "joystick1down", "joystick1up" },
			{ "joystick1right", "joystick1left" },
			{ "joystick2down", "joystick2up" },
			{ "joystick2right", "joystick2left" },
		};

		for (const auto& [down, up] : derived)
		{
			if (name != down)
				continue;

			const es::launcher::InputBinding* binding = pad.find(up);
			if (binding == nullptr || binding->type != es::launcher::InputBinding::Type::Axis)
				return false;

			out = *binding;
			out.value = -out.value;
			return true;
		}

		return false;
	}

	SDL_JoystickID findJoystick(const es::launcher::Controller& pad, const SDL_JoystickID* ids, int count)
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

		// Identical pads can change order between launches: the GUID is still a good match.
		for (int i = 0; i < count; ++i)
		{
			char guid[40];
			SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[i]), guid, sizeof(guid));
			if (pad.guid == guid)
				return ids[i];
		}

		return 0;
	}

	const es::launcher::Controller* playerController(const std::vector<es::launcher::Controller>& controllers, int player)
	{
		for (const es::launcher::Controller& controller : controllers)
			if (controller.player == player)
				return &controller;

		return nullptr;
	}
}   // namespace PadToKeyDetail
