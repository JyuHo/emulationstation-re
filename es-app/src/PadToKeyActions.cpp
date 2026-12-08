#include "PadToKey.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

bool PadToKey::pressed(SDL_Joystick* joystick, const Binding& binding) const
{
	if (!binding.valid || joystick == nullptr)
		return false;

	const es::launcher::InputBinding& input = binding.input;
	switch (input.type)
	{
	case es::launcher::InputBinding::Type::Button:
		return input.id >= 0 && SDL_GetJoystickButton(joystick, input.id);
	case es::launcher::InputBinding::Type::Hat:
		return input.id >= 0 && (SDL_GetJoystickHat(joystick, input.id) & static_cast<unsigned>(input.value)) != 0;
	case es::launcher::InputBinding::Type::Axis:
	{
		const int value = SDL_GetJoystickAxis(joystick, input.id);
		return input.value < 0 ? value < -16000 : value > 16000;
	}
	case es::launcher::InputBinding::Type::Key:
		break;
	}

	return false;
}

bool PadToKey::actionPressed(SDL_Joystick* joystick, const Action& action) const
{
	if (action.triggers.empty())
		return false;

	if (action.mode == "any")
	{
		for (const Binding& trigger : action.triggers)
			if (pressed(joystick, trigger))
				return true;
		return false;
	}

	for (const Binding& trigger : action.triggers)
		if (!pressed(joystick, trigger))
			return false;

	return true;
}

void PadToKey::setAction(Action& action, bool active)
{
	if (action.active == active)
		return;

	if (active)
	{
		for (int code : action.keys)
			pressKey(code);

		for (int code : action.mouseButtons)
			pressMouseButton(code);
	}
	else
	{
		for (auto it = action.mouseButtons.rbegin(); it != action.mouseButtons.rend(); ++it)
			releaseMouseButton(*it);

		for (auto it = action.keys.rbegin(); it != action.keys.rend(); ++it)
			releaseKey(*it);
	}

	action.active = active;
}

void PadToKey::moveMouse(Pad& pad)
{
	if (!pad.mouse.valid || pad.joystick == nullptr)
		return;

	constexpr int deadzone = 6000;
	constexpr double maxSpeed = 48.0;   // pixels per poll, at full deflection

	auto speed = [](int raw) -> double
	{
		const int magnitude = std::abs(raw);
		if (magnitude <= deadzone)
			return 0.0;

		const double normalized = std::min(double(magnitude - deadzone) / double(32767 - deadzone), 1.0);
		return normalized * normalized * maxSpeed;
	};

	const int rawX = SDL_GetJoystickAxis(pad.joystick, pad.mouse.axisX);
	const int rawY = SDL_GetJoystickAxis(pad.joystick, pad.mouse.axisY);

	pad.mouse.pendingX += std::copysign(speed(rawX), double(rawX) * pad.mouse.signX);
	pad.mouse.pendingY += std::copysign(speed(rawY), double(rawY) * pad.mouse.signY);

	const int moveX = static_cast<int>(pad.mouse.pendingX);
	const int moveY = static_cast<int>(pad.mouse.pendingY);
	pad.mouse.pendingX -= moveX;
	pad.mouse.pendingY -= moveY;

	if (moveX != 0 || moveY != 0)
		emitMouseMove(moveX, moveY);
}
