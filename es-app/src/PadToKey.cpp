#include "PadToKey.h"

#include "Log.h"

#include <SDL3/SDL.h>

using es::launcher::Controller;

// Opens the SDL joysticks that match the profile's players and prepares one
// virtual input device for their actions.
PadToKey::PadToKey(const KeyMappingFile& mapping, const std::vector<Controller>& controllers)
    : mKeys(es_pad_keys_new(), es_pad_keys_close)
{
	// The emulator window may not have focus while it runs.
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK))
	{
		LOG(LogWarning) << "PadToKey: cannot open the pads: " << SDL_GetError();
		return;
	}
	mInitialized = true;

	openPads(mapping, controllers);

	// A mapping is only usable when at least one virtual device exists and at
	// least one pad was configured.
	std::vector<int> keys;
	const bool hasMouse = es_pad_keys_used(mKeys.get(), &keys, [](void* out, int32_t code) noexcept
	    { static_cast<std::vector<int>*>(out)->push_back(code); });
	if (!keys.empty())
		openKeyboard(keys);
	if (hasMouse)
		openMouse();
	mEnabled = es_pad_keys_enabled(mKeyboard >= 0, mMouse >= 0, !mPads.empty());

	// Log a short summary so a failed profile can be diagnosed from the log.
	if (mEnabled)
	{
		size_t mice = 0;
		const size_t actions = es_pad_keys_count(mKeys.get(), &mice);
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

// Gives a key or a move of the mouse to the virtual device it is for.
void PadToKey::sendEvent(void* padToKey, const EsPadEvent* event) noexcept
{
	auto& self = *static_cast<PadToKey*>(padToKey);
	switch (event->kind)
	{
	case ES_PAD_KEY:
		self.emit(event->x, event->y);
		break;
	case ES_PAD_MOUSE_BUTTON:
		self.emitMouseButton(event->x, event->y);
		break;
	case ES_PAD_MOUSE_MOVE:
		self.emitMouseMove(event->x, event->y);
		break;
	}
}
