#include "PadToKey.h"

#include "GamePads.h"
#include "KeyboardMappingViews.h"
#include "Log.h"
#include "utils/RustText.h"

#include <SDL3/SDL.h>

#include <algorithm>

using es::launcher::Controller;

// Resolves each profile player against the controllers ES passed to the
// emulator, then matches them to the currently connected SDL joysticks.
void PadToKey::openPads(const KeyMappingFile& mapping, const std::vector<Controller>& controllers)
{
	int count = 0;
	SDL_JoystickID* ids = SDL_GetJoysticks(&count);

	for (size_t player = 0; player < mapping.players.size(); ++player)
	{
		if (mapping.players[player].mappings.empty())
			continue;

		const auto controller = std::ranges::find(controllers, static_cast<int>(player) + 1, &Controller::player);
		if (controller == controllers.cend())
			continue;

		const SDL_JoystickID id = GamePads::find(*controller, ids, count, true);
		SDL_Joystick* joystick = id != 0 ? SDL_OpenJoystick(id) : nullptr;
		if (joystick == nullptr)
		{
			LOG(LogWarning) << "PadToKey: cannot open the joystick of player " << (player + 1);
			continue;
		}

		KeyMappingViews mappings;
		mappings.add(0, mapping.players[player]);
		std::vector<EsPadInput> inputs;
		for (const auto& [name, input] : controller->inputs)
			inputs.push_back({ Utils::RustText::view(name), static_cast<int32_t>(input.type), input.id, input.value });

		if (es_pad_keys_add(mKeys.get(), mappings.get(), { inputs.data(), inputs.size() }))
			mPads.push_back(joystick);
		else
			SDL_CloseJoystick(joystick);
	}

	SDL_free(ids);
}
