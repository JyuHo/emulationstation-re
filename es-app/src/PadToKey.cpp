#include "PadToKey.h"

#include "Log.h"

#include <SDL3/SDL.h>

#include <linux/input-event-codes.h>
#include <linux/uinput.h>

#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string_view>

using es::launcher::Controller;
using es::launcher::InputBinding;

namespace
{
	// The key names the .keys editor writes, as Linux input event codes.
	#define KEY_MAP(name) { #name, name }
	constexpr std::pair<std::string_view, int> keyCodes[] = {
		KEY_MAP(KEY_ESC), KEY_MAP(KEY_1), KEY_MAP(KEY_2), KEY_MAP(KEY_3), KEY_MAP(KEY_4), KEY_MAP(KEY_5),
		KEY_MAP(KEY_6), KEY_MAP(KEY_7), KEY_MAP(KEY_8), KEY_MAP(KEY_9), KEY_MAP(KEY_0), KEY_MAP(KEY_MINUS),
		KEY_MAP(KEY_EQUAL), KEY_MAP(KEY_BACKSPACE), KEY_MAP(KEY_TAB), KEY_MAP(KEY_Q), KEY_MAP(KEY_W),
		KEY_MAP(KEY_E), KEY_MAP(KEY_R), KEY_MAP(KEY_T), KEY_MAP(KEY_Y), KEY_MAP(KEY_U), KEY_MAP(KEY_I),
		KEY_MAP(KEY_O), KEY_MAP(KEY_P), KEY_MAP(KEY_LEFTBRACE), KEY_MAP(KEY_RIGHTBRACE), KEY_MAP(KEY_ENTER),
		KEY_MAP(KEY_LEFTCTRL), KEY_MAP(KEY_A), KEY_MAP(KEY_S), KEY_MAP(KEY_D), KEY_MAP(KEY_F), KEY_MAP(KEY_G),
		KEY_MAP(KEY_H), KEY_MAP(KEY_J), KEY_MAP(KEY_K), KEY_MAP(KEY_L), KEY_MAP(KEY_SEMICOLON),
		KEY_MAP(KEY_APOSTROPHE), KEY_MAP(KEY_GRAVE), KEY_MAP(KEY_LEFTSHIFT), KEY_MAP(KEY_BACKSLASH),
		KEY_MAP(KEY_Z), KEY_MAP(KEY_X), KEY_MAP(KEY_C), KEY_MAP(KEY_V), KEY_MAP(KEY_B), KEY_MAP(KEY_N),
		KEY_MAP(KEY_M), KEY_MAP(KEY_COMMA), KEY_MAP(KEY_DOT), KEY_MAP(KEY_SLASH), KEY_MAP(KEY_RIGHTSHIFT),
		KEY_MAP(KEY_KPASTERISK), KEY_MAP(KEY_LEFTALT), KEY_MAP(KEY_SPACE), KEY_MAP(KEY_CAPSLOCK),
		KEY_MAP(KEY_F1), KEY_MAP(KEY_F2), KEY_MAP(KEY_F3), KEY_MAP(KEY_F4), KEY_MAP(KEY_F5), KEY_MAP(KEY_F6),
		KEY_MAP(KEY_F7), KEY_MAP(KEY_F8), KEY_MAP(KEY_F9), KEY_MAP(KEY_F10), KEY_MAP(KEY_NUMLOCK),
		KEY_MAP(KEY_SCROLLLOCK), KEY_MAP(KEY_KP7), KEY_MAP(KEY_KP8), KEY_MAP(KEY_KP9), KEY_MAP(KEY_KPMINUS),
		KEY_MAP(KEY_KP4), KEY_MAP(KEY_KP5), KEY_MAP(KEY_KP6), KEY_MAP(KEY_KPPLUS), KEY_MAP(KEY_KP1),
		KEY_MAP(KEY_KP2), KEY_MAP(KEY_KP3), KEY_MAP(KEY_KP0), KEY_MAP(KEY_KPDOT), KEY_MAP(KEY_F11),
		KEY_MAP(KEY_F12), KEY_MAP(KEY_KPENTER), KEY_MAP(KEY_RIGHTCTRL), KEY_MAP(KEY_KPSLASH),
		KEY_MAP(KEY_RIGHTALT), KEY_MAP(KEY_HOME), KEY_MAP(KEY_UP), KEY_MAP(KEY_PAGEUP), KEY_MAP(KEY_LEFT),
		KEY_MAP(KEY_RIGHT), KEY_MAP(KEY_END), KEY_MAP(KEY_DOWN), KEY_MAP(KEY_PAGEDOWN), KEY_MAP(KEY_INSERT),
		KEY_MAP(KEY_DELETE), KEY_MAP(KEY_PAUSE), KEY_MAP(KEY_PRINT), KEY_MAP(KEY_MENU), KEY_MAP(KEY_LEFTMETA),
		KEY_MAP(KEY_RIGHTMETA), KEY_MAP(BTN_LEFT), KEY_MAP(BTN_RIGHT), KEY_MAP(BTN_MIDDLE),
	};
	#undef KEY_MAP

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
		std::stable_sort(keys.begin(), keys.end(), [](int a, int b) { return isModifier(a) && !isModifier(b); });
	}

	bool resolveTrigger(const Controller& pad, const std::string& name, InputBinding& out)
	{
		if (const InputBinding* direct = pad.find(name))
		{
			out = *direct;
			return true;
		}

		// ES maps a stick with its up/left binding: down/right are the same axis, other sign.
		static const std::pair<const char*, const char*> derived[] = {
			{ "joystick1down", "joystick1up" }, { "joystick1right", "joystick1left" },
			{ "joystick2down", "joystick2up" }, { "joystick2right", "joystick2left" },
		};

		for (const auto& [down, up] : derived)
		{
			if (name != down)
				continue;

			const InputBinding* binding = pad.find(up);
			if (binding == nullptr || binding->type != InputBinding::Type::Axis)
				return false;

			out = *binding;
			out.value = -out.value;
			return true;
		}

		return false;
	}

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

	const Controller* playerController(const std::vector<Controller>& controllers, int player)
	{
		for (const Controller& controller : controllers)
			if (controller.player == player)
				return &controller;

		return nullptr;
	}
}

PadToKey::PadToKey(const KeyMappingFile& mapping, const std::vector<Controller>& controllers)
{
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK))
	{
		LOG(LogWarning) << "PadToKey: cannot open the pads: " << SDL_GetError();
		return;
	}
	mInitialized = true;

	int count = 0;
	SDL_JoystickID* ids = SDL_GetJoysticks(&count);

	for (size_t player = 0; player < mapping.players.size(); ++player)
	{
		const KeyMappingFile::PlayerMapping& playerMapping = mapping.players[player];
		if (playerMapping.mappings.empty())
			continue;

		const Controller* controller = playerController(controllers, static_cast<int>(player) + 1);
		if (controller == nullptr)
			continue;

		SDL_JoystickID id = ids != nullptr ? findJoystick(*controller, ids, count) : 0;
		SDL_Joystick* joystick = id != 0 ? SDL_OpenJoystick(id) : nullptr;
		if (joystick == nullptr)
		{
			LOG(LogWarning) << "PadToKey: cannot open the joystick of player " << (player + 1);
			continue;
		}

		Pad pad;
		pad.joystick = joystick;

		for (const KeyMappingFile::KeyMapping& map : playerMapping.mappings)
		{
			if (map.type == "mouse")
			{
				// One analog stick moves the mouse cursor; the profile stores "joystick1" or
				// "joystick2" as the trigger.
				for (const std::string& trigger : map.triggers)
				{
					if (trigger != "joystick1" && trigger != "joystick2")
						continue;

					const InputBinding* left = controller->find(trigger + "left");
					const InputBinding* up = controller->find(trigger + "up");
					if (left == nullptr || up == nullptr ||
						left->type != InputBinding::Type::Axis || up->type != InputBinding::Type::Axis)
						continue;

					pad.mouse.axisX = left->id;
					pad.mouse.axisY = up->id;
					pad.mouse.signX = left->value < 0 ? 1 : -1;
					pad.mouse.signY = up->value < 0 ? 1 : -1;
					pad.mouse.valid = true;
				}
				continue;
			}

			if (!map.type.empty() && map.type != "key")
				continue;   // exec mappings need a different backend

			if (map.mode == "sequence")
				continue;   // waiting for a sequence is not useful for a held chord

			Action action;
			action.mode = map.mode;

			bool valid = true;
			for (const std::string& trigger : map.triggers)
			{
				Binding binding;
				if (!resolveTrigger(*controller, trigger, binding.input) || binding.input.type == InputBinding::Type::Key)
				{
					valid = false;
					break;
				}
				binding.valid = true;
				action.triggers.push_back(binding);
			}

			if (!valid || action.triggers.empty())
				continue;

			for (const std::string& target : map.targets)
			{
				int code = keyCode(target);
				if (code == 0)
					continue;

				std::vector<int>& list = target.rfind("BTN_", 0) == 0 ? action.mouseButtons : action.keys;
				if (std::find(list.begin(), list.end(), code) == list.end())
					list.push_back(code);
			}

			if (action.keys.empty() && action.mouseButtons.empty())
				continue;

			sortTargets(action.keys);
			pad.actions.push_back(std::move(action));
		}

		if (pad.actions.empty() && !pad.mouse.valid)
		{
			SDL_CloseJoystick(joystick);
			continue;
		}

		mPads.push_back(std::move(pad));
	}

	SDL_free(ids);

	openKeyboard();
	openMouse();
	mEnabled = (mKeyboard >= 0 || mMouse >= 0) && !mPads.empty();

	if (mEnabled)
	{
		size_t actions = 0;
		size_t mice = 0;
		for (const Pad& pad : mPads)
		{
			actions += pad.actions.size();
			if (pad.mouse.valid)
				++mice;
		}
		LOG(LogInfo) << "PadToKey: " << actions << " mapping(s) on " << mPads.size()
			<< " pad(s), " << mice << " mouse stick(s)";
	}
	else
	{
		stop();
	}
}

PadToKey::~PadToKey()
{
	stop();
}

int PadToKey::keyCode(const std::string& name)
{
	for (const auto& [keyName, code] : keyCodes)
		if (keyName == name)
			return code;

	return 0;
}

void PadToKey::openKeyboard()
{
	std::set<int> keys;
	for (const Pad& pad : mPads)
		for (const Action& action : pad.actions)
			keys.insert(action.keys.begin(), action.keys.end());

	if (keys.empty())
		return;

	mKeyboard = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
	if (mKeyboard < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot open /dev/uinput: " << std::strerror(errno);
		return;
	}

	if (ioctl(mKeyboard, UI_SET_EVBIT, EV_KEY) < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot enable keyboard events: " << std::strerror(errno);
		close(mKeyboard);
		mKeyboard = -1;
		return;
	}

	for (int code : keys)
		ioctl(mKeyboard, UI_SET_KEYBIT, code);

	uinput_setup setup;
	std::memset(&setup, 0, sizeof(setup));
	std::snprintf(setup.name, UINPUT_MAX_NAME_SIZE, "EmulationStation-RE PadToKey");
	setup.id.bustype = BUS_USB;
	setup.id.vendor = 0x1209;
	setup.id.product = 0x0001;
	setup.id.version = 1;

	if (ioctl(mKeyboard, UI_DEV_SETUP, &setup) < 0 || ioctl(mKeyboard, UI_DEV_CREATE) < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot create the virtual keyboard: " << std::strerror(errno);
		ioctl(mKeyboard, UI_DEV_DESTROY);
		close(mKeyboard);
		mKeyboard = -1;
		return;
	}

	// Give userspace a moment to see the new input device before the first key.
	usleep(100000);
}

void PadToKey::openMouse()
{
	bool needed = false;
	for (const Pad& pad : mPads)
	{
		if (pad.mouse.valid)
			needed = true;

		for (const Action& action : pad.actions)
			if (!action.mouseButtons.empty())
				needed = true;
	}

	if (!needed)
		return;

	mMouse = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
	if (mMouse < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot open /dev/uinput for the mouse: " << std::strerror(errno);
		return;
	}

	if (ioctl(mMouse, UI_SET_EVBIT, EV_KEY) < 0 || ioctl(mMouse, UI_SET_EVBIT, EV_REL) < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot enable mouse events: " << std::strerror(errno);
		close(mMouse);
		mMouse = -1;
		return;
	}

	for (int code : { BTN_LEFT, BTN_RIGHT, BTN_MIDDLE })
		ioctl(mMouse, UI_SET_KEYBIT, code);

	for (int code : { REL_X, REL_Y })
		ioctl(mMouse, UI_SET_RELBIT, code);

	uinput_setup setup;
	std::memset(&setup, 0, sizeof(setup));
	std::snprintf(setup.name, UINPUT_MAX_NAME_SIZE, "EmulationStation-RE PadToKey Mouse");
	setup.id.bustype = BUS_USB;
	setup.id.vendor = 0x1209;
	setup.id.product = 0x0002;
	setup.id.version = 1;

	if (ioctl(mMouse, UI_DEV_SETUP, &setup) < 0 || ioctl(mMouse, UI_DEV_CREATE) < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot create the virtual mouse: " << std::strerror(errno);
		ioctl(mMouse, UI_DEV_DESTROY);
		close(mMouse);
		mMouse = -1;
		return;
	}

	usleep(100000);
}

void PadToKey::closeMouse()
{
	if (mMouse < 0)
		return;

	for (const auto& [code, ref] : mMouseRefs)
	{
		if (ref > 0)
			emitMouseButton(code, 0);
	}
	mMouseRefs.clear();

	ioctl(mMouse, UI_DEV_DESTROY);
	close(mMouse);
	mMouse = -1;
}

void PadToKey::closeKeyboard()
{
	if (mKeyboard < 0)
		return;

	for (const auto& [code, ref] : mKeyRefs)
	{
		if (ref > 0)
			emit(code, 0);
	}
	mKeyRefs.clear();

	ioctl(mKeyboard, UI_DEV_DESTROY);
	close(mKeyboard);
	mKeyboard = -1;
}

void PadToKey::emit(int code, int value)
{
	if (mKeyboard < 0)
		return;

	input_event event;
	std::memset(&event, 0, sizeof(event));
	event.type = EV_KEY;
	event.code = code;
	event.value = value;
	write(mKeyboard, &event, sizeof(event));

	std::memset(&event, 0, sizeof(event));
	event.type = EV_SYN;
	event.code = SYN_REPORT;
	event.value = 0;
	write(mKeyboard, &event, sizeof(event));
}

void PadToKey::pressKey(int code)
{
	int& refs = mKeyRefs[code];
	if (refs++ == 0)
		emit(code, 1);
}

void PadToKey::releaseKey(int code)
{
	auto it = mKeyRefs.find(code);
	if (it == mKeyRefs.end())
		return;

	if (--it->second <= 0)
	{
		emit(code, 0);
		mKeyRefs.erase(it);
	}
}

void PadToKey::emitMouseButton(int code, int value)
{
	if (mMouse < 0)
		return;

	input_event event;
	std::memset(&event, 0, sizeof(event));
	event.type = EV_KEY;
	event.code = code;
	event.value = value;
	write(mMouse, &event, sizeof(event));

	std::memset(&event, 0, sizeof(event));
	event.type = EV_SYN;
	event.code = SYN_REPORT;
	event.value = 0;
	write(mMouse, &event, sizeof(event));
}

void PadToKey::emitMouseMove(int x, int y)
{
	if (mMouse < 0 || (x == 0 && y == 0))
		return;

	auto send = [this](int code, int value)
	{
		input_event event;
		std::memset(&event, 0, sizeof(event));
		event.type = EV_REL;
		event.code = code;
		event.value = value;
		write(mMouse, &event, sizeof(event));
	};

	if (x != 0)
		send(REL_X, x);
	if (y != 0)
		send(REL_Y, y);

	input_event sync;
	std::memset(&sync, 0, sizeof(sync));
	sync.type = EV_SYN;
	sync.code = SYN_REPORT;
	sync.value = 0;
	write(mMouse, &sync, sizeof(sync));
}

void PadToKey::pressMouseButton(int code)
{
	int& refs = mMouseRefs[code];
	if (refs++ == 0)
		emitMouseButton(code, 1);
}

void PadToKey::releaseMouseButton(int code)
{
	auto it = mMouseRefs.find(code);
	if (it == mMouseRefs.end())
		return;

	if (--it->second <= 0)
	{
		emitMouseButton(code, 0);
		mMouseRefs.erase(it);
	}
}

bool PadToKey::pressed(SDL_Joystick* joystick, const Binding& binding) const
{
	if (!binding.valid || joystick == nullptr)
		return false;

	const InputBinding& input = binding.input;
	switch (input.type)
	{
	case InputBinding::Type::Button:
		return input.id >= 0 && SDL_GetJoystickButton(joystick, input.id);
	case InputBinding::Type::Hat:
		return input.id >= 0 && (SDL_GetJoystickHat(joystick, input.id) & static_cast<unsigned>(input.value)) != 0;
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

void PadToKey::poll()
{
	if (!mEnabled || mStopped)
		return;

	SDL_UpdateJoysticks();

	for (Pad& pad : mPads)
	{
		if (pad.mouse.valid)
			moveMouse(pad);

		for (Action& action : pad.actions)
			setAction(action, actionPressed(pad.joystick, action));
	}
}

void PadToKey::stop()
{
	if (mStopped)
		return;

	mStopped = true;
	mEnabled = false;

	for (Pad& pad : mPads)
	{
		for (Action& action : pad.actions)
			setAction(action, false);

		if (pad.joystick != nullptr)
		{
			SDL_CloseJoystick(pad.joystick);
			pad.joystick = nullptr;
		}
	}

	mPads.clear();
	closeKeyboard();
	closeMouse();

	if (mInitialized)
	{
		SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
		mInitialized = false;
	}
}
