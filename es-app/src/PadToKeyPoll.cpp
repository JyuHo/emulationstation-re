#include "PadToKey.h"

#include <SDL3/SDL.h>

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
