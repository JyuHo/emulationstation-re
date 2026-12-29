// Reads the pads, and gives to the virtual devices what they press.
#include "PadToKey.h"

#include "GamePads.h"

#include <SDL3/SDL.h>

void PadToKey::poll()
{
	if (!mEnabled || mStopped)
		return;

	SDL_UpdateJoysticks();
	es_pad_keys_poll(mKeys.get(), this, [](void* self, size_t pad, int32_t kind, int32_t id) noexcept
	    { return static_cast<int32_t>(GamePads::state(static_cast<PadToKey*>(self)->mPads[pad], kind, id)); }, sendEvent);
}

void PadToKey::stop()
{
	if (mStopped)
		return;

	mStopped = true;
	mEnabled = false;

	es_pad_keys_stop(mKeys.get(), this, sendEvent);
	for (SDL_Joystick* joystick : mPads)
		SDL_CloseJoystick(joystick);

	mPads.clear();
	closeKeyboard();
	closeMouse();

	if (mInitialized)
	{
		SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
		mInitialized = false;
	}
}
