#include "HotkeyExitWatcher.h"

#include "GamePads.h"
#include "Log.h"
#include "es_rust_control_center.h"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <string>

using es::launcher::Controller;
using es::launcher::InputBinding;

HotkeyExitWatcher::HotkeyExitWatcher(const std::vector<Controller>& controllers)
{
	// the emulator has the focus, not ES
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK))
	{
		LOG(LogWarning) << "Hotkey exit: cannot open the pads: " << SDL_GetError();
		return;
	}
	mInitialized = true;

	int count = 0;
	SDL_JoystickID* ids = SDL_GetJoysticks(&count);

	for (const Controller& pad : controllers)
	{
		const InputBinding* hotkey = pad.find("hotkey");
		const InputBinding* start = pad.find("start");
		if (hotkey == nullptr || start == nullptr || GamePads::isSame(*hotkey, *start))
			continue;
		if (hotkey->type == InputBinding::Type::Key || start->type == InputBinding::Type::Key)
			continue;

		SDL_JoystickID id = GamePads::find(pad, ids, count);
		SDL_Joystick* joystick = id != 0 ? SDL_OpenJoystick(id) : nullptr;
		if (joystick == nullptr)
			continue;

		mPads.push_back({ joystick, *hotkey, *start });
	}

	SDL_free(ids);
	LOG(LogInfo) << "Hotkey exit: watching " << mPads.size() << " pad(s)";
}

HotkeyExitWatcher::~HotkeyExitWatcher()
{
	for (const Pad& pad : mPads)
		SDL_CloseJoystick(pad.joystick);

	if (mInitialized)
		SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
}

bool HotkeyExitWatcher::exitRequested()
{
	if (mPads.empty())
		return false;

	SDL_UpdateJoysticks();

	bool pressed = false;
	for (const Pad& pad : mPads)
		pressed = pressed || (GamePads::isPressed(pad.joystick, pad.hotkey) && GamePads::isPressed(pad.joystick, pad.start));

	// two polls in a row: a glitch in one reading does not close the game
	mPressedPolls = es_control_center_pressed_polls(mPressedPolls, pressed);
	return mPressedPolls >= 2;
}
