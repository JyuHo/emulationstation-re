#include "PadToKey.h"
#include "PadToKeyInternal.h"

#include "Log.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <utility>

using es::launcher::Controller;

// Opens the SDL joysticks that match the profile's players and prepares one
// virtual input device for their actions.
PadToKey::PadToKey(const KeyMappingFile& mapping, const std::vector<Controller>& controllers)
{
	// The emulator window may not have focus while it runs.
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK))
	{
		LOG(LogWarning) << "PadToKey: cannot open the pads: " << SDL_GetError();
		return;
	}
	mInitialized = true;

	// Resolve each profile player against the controllers ES passed to the
	// emulator, then match them to the currently connected SDL joysticks.
	int count = 0;
	SDL_JoystickID* ids = SDL_GetJoysticks(&count);

	for (size_t player = 0; player < mapping.players.size(); ++player)
	{
		const KeyMappingFile::PlayerMapping& playerMapping = mapping.players[player];
		if (playerMapping.mappings.empty())
			continue;

		const Controller* controller = PadToKeyDetail::playerController(controllers, static_cast<int>(player) + 1);
		if (controller == nullptr)
			continue;

		SDL_JoystickID id = ids != nullptr ? PadToKeyDetail::findJoystick(*controller, ids, count) : 0;
		SDL_Joystick* joystick = id != 0 ? SDL_OpenJoystick(id) : nullptr;
		if (joystick == nullptr)
		{
			LOG(LogWarning) << "PadToKey: cannot open the joystick of player " << (player + 1);
			continue;
		}

		Pad pad;
		pad.joystick = joystick;

		buildPad(playerMapping, *controller, pad);
		if (pad.actions.empty() && !pad.mouse.valid)
		{
			SDL_CloseJoystick(joystick);
			continue;
		}

		mPads.push_back(std::move(pad));
	}

	SDL_free(ids);

	// A mapping is only usable when at least one virtual device exists and at
	// least one pad was configured.
	openKeyboard();
	openMouse();
	mEnabled = (mKeyboard >= 0 || mMouse >= 0) && !mPads.empty();

	// Log a short summary so a failed profile can be diagnosed from the log.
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
