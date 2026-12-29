#include "GamePads.h"

#include "es_rust_game_pads.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

using es::launcher::Controller;
using es::launcher::InputBinding;
using Utils::RustText::view;

namespace GamePads
{
	SDL_JoystickID find(const Controller& pad, const SDL_JoystickID* ids, int count, bool inAnyPlace)
	{
		if (ids == nullptr || count <= 0)
			return 0;

		std::vector<std::string> texts;   // two for each joystick
		for (int i = 0; i < count; ++i)
		{
			const char* path = SDL_GetJoystickPathForID(ids[i]);
			char guid[40];
			SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[i]), guid, sizeof(guid));
			texts.emplace_back(path != nullptr ? path : "");
			texts.emplace_back(guid);
		}

		std::vector<EsGamePad> connected;
		for (size_t i = 0; i < texts.size(); i += 2)
			connected.push_back({ view(texts[i]), view(texts[i + 1]) });

		const EsGamePad wanted = { view(pad.devicePath), view(pad.guid) };
		const int found = es_game_pad_find(&wanted, pad.deviceIndex, { connected.data(), connected.size() }, inAnyPlace);
		return found >= 0 ? ids[found] : 0;
	}

	std::string mapping(SDL_JoystickID id)
	{
		char* found = SDL_IsGamepad(id) ? SDL_GetGamepadMappingForID(id) : nullptr;
		const std::string text = found != nullptr ? found : "";
		SDL_free(found);
		return text;
	}

	int state(SDL_Joystick* joystick, int kind, int id)
	{
		switch (static_cast<InputBinding::Type>(kind))
		{
		case InputBinding::Type::Button:
			return SDL_GetJoystickButton(joystick, id) ? 1 : 0;
		case InputBinding::Type::Hat:
			return SDL_GetJoystickHat(joystick, id);
		case InputBinding::Type::Axis:
			return SDL_GetJoystickAxis(joystick, id);
		case InputBinding::Type::Key:
			break;
		}
		return 0;
	}

	bool isPressed(SDL_Joystick* joystick, const InputBinding& input)
	{
		const int kind = static_cast<int>(input.type);
		return es_game_pad_is_pressed(kind, input.value, state(joystick, kind, input.id));
	}

	bool isSame(const InputBinding& a, const InputBinding& b)
	{
		return a.type == b.type && a.id == b.id && a.value == b.value;
	}
}   // namespace GamePads
