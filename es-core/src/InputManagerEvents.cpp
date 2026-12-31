#include "InputManager.h"

#include "es_rust.h"
#include "es_rust_core_input.h"
#include "utils/RustText.h"

#include "utils/FileSystemUtil.h"
#include "CECInput.h"
#include "Log.h"
#include "utils/Platform.h"
#include "Scripting.h"
#include "Window.h"
#include <SDL3/SDL.h>
#include <iostream>
#include <assert.h>
#include "Settings.h"
#include <algorithm>
#include <mutex>
#include "utils/StringUtil.h"
#include "LocaleES.h"
#include "Paths.h"
#include <es-launcher/EvdevLayout.h>
#include "GunManager.h"
#include "renderers/Renderer.h"
#include <fstream>
#include <set>

#ifdef HAVE_UDEV
#include <libudev.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/input.h>
#include <unistd.h>
#endif

#define KEYBOARD_GUID_STRING "-1"
#define CEC_GUID_STRING "-2"
#define GUN_GUID_STRING "-4"

#include "InputManagerInternal.h"

// Keypad Enter acts as Return, unless the keyboard config maps it itself
static SDL_Keycode keyboardKeyId(InputConfig* config, const SDL_KeyboardEvent& event)
{
	struct KeyboardContext
	{
		InputConfig* config;
		const SDL_KeyboardEvent* event;
	};
	const auto isUsed = [](void* out, int32_t key) noexcept
	{
		auto* context = static_cast<KeyboardContext*>(out);
		return context->config != nullptr && !context->config->getMappedTo(Input(DEVICE_KEYBOARD, TYPE_KEY, key, 1, true)).empty();
	};
	// SDL gives 6 for the key - of a French keyboard, and the same for all this row
	const auto written = [](void* out) noexcept
	{ return static_cast<int32_t>(SDL_GetKeyFromScancode(static_cast<KeyboardContext*>(out)->event->scancode, SDL_KMOD_NONE, false)); };

	KeyboardContext context{ config, &event };
	return static_cast<SDL_Keycode>(es_core_keyboard_key_id(config != nullptr, static_cast<int32_t>(event.key), event.key == SDLK_KP_ENTER, &context, isUsed, written));
}

bool InputManager::parseEvent(const SDL_Event& ev, Window* window)
{
	bool causedEvent = false;

	switch (ev.type)
	{

	case SDL_EVENT_JOYSTICK_AXIS_MOTION:
	{
		// some axes are "full" : from -32000 to +32000
		// in this case, their unpressed state is not 0
		// SDL provides a function to get this value
		// in es, the trick is to minus this value to the value to do as if it started at 0
		int initialValue = 0;
		Sint16 x;

		// SDL_GetJoystickAxisInitialState doesn't work with 8bitdo start+b
		// required for several pads like xbox and 8bitdo

		auto inputConfig = mInputConfigs.find(ev.jaxis.which);
		if (inputConfig != mInputConfigs.cend() && inputConfig->second != nullptr)
		{
			std::string guid;
			es_core_axis_initial_key(ev.jaxis.axis, Utils::RustText::view(inputConfig->second->getDeviceGUIDString()), &guid, Utils::RustText::append);

			auto it = mJoysticksInitialValues.find(guid);
			if (it != mJoysticksInitialValues.cend())
				initialValue = it->second;
			else
			{
				// Do not use operator[] here : it would insert a null SDL_Joystick*
				// for a removed instance id, which clearJoysticks() would then pass
				// to SDL_CloseJoystick().
				auto joy = mJoysticks.find(ev.jaxis.which);
				if (joy != mJoysticks.cend() && joy->second != nullptr && SDL_GetJoystickAxisInitialState(joy->second, ev.jaxis.axis, &x))
				{
					mJoysticksInitialValues[guid] = x;
					initialValue = x;
				}
			}
		}

		auto prevAxis = mPrevAxisValues.find(ev.jaxis.which);
		if (prevAxis != mPrevAxisValues.cend() && (size_t)ev.jaxis.axis < prevAxis->second.size())
		{
			const int direction = es_input_axis(ev.jaxis.value, initialValue, &prevAxis->second[ev.jaxis.axis]);
			if (direction != 2)   // if it switched boundaries
			{
				window->input(getInputConfigByDevice(ev.jaxis.which), Input(ev.jaxis.which, TYPE_AXIS, ev.jaxis.axis, direction, false));
				causedEvent = true;
			}
		}

		return causedEvent;
	}
	case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
	case SDL_EVENT_JOYSTICK_BUTTON_UP:
		window->input(getInputConfigByDevice(ev.jbutton.which), Input(ev.jbutton.which, TYPE_BUTTON, ev.jbutton.button, ev.jbutton.down, false));
		return true;

	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (!getGunManager()->isReplacingMouse())
			if (!window->processMouseButton(ev.button.button, ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN, ev.button.x, ev.button.y))
				window->input(getInputConfigByDevice(DEVICE_MOUSE), Input(DEVICE_MOUSE, TYPE_BUTTON, ev.button.button, ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN, false));

		return true;

	case SDL_EVENT_MOUSE_MOTION:
		if ((!Utils::Platform::isBuildroot() || ev.motion.which == SDL_TOUCH_MOUSEID) && !getGunManager()->isReplacingMouse())
			window->processMouseMove(ev.motion.x, ev.motion.y, ev.motion.which == SDL_TOUCH_MOUSEID);

		return true;

	case SDL_EVENT_MOUSE_WHEEL:
		if (ev.wheel.which != SDL_TOUCH_MOUSEID)
			window->processMouseWheel(ev.wheel.y);

		return true;

	case SDL_EVENT_JOYSTICK_HAT_MOTION:
		window->input(getInputConfigByDevice(ev.jhat.which), Input(ev.jhat.which, TYPE_HAT, ev.jhat.hat, ev.jhat.value, false));
		return true;

	case SDL_EVENT_KEY_DOWN:
		if (ev.key.key == SDLK_BACKSPACE && SDL_TextInputActive(SDL_GetKeyboardFocus()))
			window->textInput("\b");

		if (ev.key.repeat)
			return false;

		if (ev.key.key == SDLK_F4)
		{
			SDL_Event quit = {};
			quit.type = SDL_EVENT_QUIT;
			SDL_PushEvent(&quit);
			return false;
		}

		if (ev.key.key == SDLK_F12)
		{
			window->requestScreenshot();
			return false;
		}

		{
			InputConfig* keyboard = getInputConfigByDevice(DEVICE_KEYBOARD);
			window->input(keyboard, Input(DEVICE_KEYBOARD, TYPE_KEY, keyboardKeyId(keyboard, ev.key), 1, false));
		}
		return true;

	case SDL_EVENT_KEY_UP:
	{
		InputConfig* keyboard = getInputConfigByDevice(DEVICE_KEYBOARD);
		window->input(keyboard, Input(DEVICE_KEYBOARD, TYPE_KEY, keyboardKeyId(keyboard, ev.key), 0, false));
	}
		return true;

	case SDL_EVENT_TEXT_INPUT:
		window->textInput(ev.text.text);
		break;

	case SDL_EVENT_JOYSTICK_ADDED:
	{
		std::string addedDeviceName;
		bool isWheel = false;
		// SDL3 : the event carries the joystick instance id, not a device index
		SDL_JoystickID id = ev.jdevice.which;
		if (id == 0)
		{
			LOG(LogWarning) << "SDL_EVENT_JOYSTICK_ADDED : no instance id, event ignored";
			return false;
		}

		auto it = std::find_if(mInputConfigs.cbegin(), mInputConfigs.cend(), [id](const std::pair<SDL_JoystickID, InputConfig*>& t)
		    { return t.second != nullptr && t.second->getDeviceId() == (int)id; });
		if (it == mInputConfigs.cend())
		{
			const char* addedName = SDL_GetJoystickNameForID(id);
			if (addedName != nullptr)
				addedDeviceName = addedName;
		}

#ifdef HAVE_UDEV
		if (const char* addedPath = SDL_GetJoystickPathForID(id))
			isWheel = InputConfig::isWheel(addedPath);
#endif
		rebuildAllJoysticks();
		if (Settings::getInstance()->getBool("ShowControllerNotifications") && !addedDeviceName.empty())
		{
			if (isWheel)
			{
				window->displayNotificationMessage(_U("\uF1B9 ") + Utils::String::format(_("%s connected").c_str(), Utils::String::trim(addedDeviceName).c_str()));
			}
			else
			{
				window->displayNotificationMessage(_U("\uF11B ") + Utils::String::format(_("%s connected").c_str(), Utils::String::trim(addedDeviceName).c_str()));
			}
		}
	}
		return true;

	case SDL_EVENT_JOYSTICK_REMOVED:
	{
		auto it = mInputConfigs.find(ev.jdevice.which);
		if (Settings::getInstance()->getBool("ShowControllerNotifications") && it != mInputConfigs.cend() && it->second != nullptr)
		{
			if (it->second->isWheel())
			{
				window->displayNotificationMessage(_U("\uF1B9 ") + Utils::String::format(_("%s disconnected").c_str(), Utils::String::trim(it->second->getDeviceName()).c_str()));
			}
			else
			{
				window->displayNotificationMessage(_U("\uF11B ") + Utils::String::format(_("%s disconnected").c_str(), Utils::String::trim(it->second->getDeviceName()).c_str()));
			}
		}

		rebuildAllJoysticks();
	}
		return false;
	}

	if (mCECInputConfig && (ev.type == (unsigned int)SDL_USER_CECBUTTONDOWN || ev.type == (unsigned int)SDL_USER_CECBUTTONUP))
	{
		window->input(getInputConfigByDevice(DEVICE_CEC), Input(DEVICE_CEC, TYPE_CEC_BUTTON, ev.user.code, ev.type == (unsigned int)SDL_USER_CECBUTTONDOWN, false));
		return true;
	}

	return false;
}
