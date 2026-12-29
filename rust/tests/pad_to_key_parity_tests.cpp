// Plays the same pads with the Rust code and with the C++ code that it replaced (reference/OldPadToKey.h), then compares
// the keys and the moves of the mouse. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_game_pads.h"
#include "reference/OldPadToKey.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstdlib>
#include <list>
#include <random>
#include <string>
#include <vector>

namespace
{
	using Utils::RustText::view;

	std::mt19937_64 generator(20261233);   // always the same data, so a failure can be reproduced
	size_t failures = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	std::string pick(const std::vector<std::string>& from)
	{
		return from[below(from.size())];
	}

	void check(bool isSame, const char* what)
	{
		if (!isSame && ++failures <= 10)
			printf("%s: not the same\n", what);
	}

	const std::vector<std::string> INPUTS = { "a", "b", "start", "hotkey", "up", "joystick1left", "joystick1up", "joystick2left", "joystick2up", "joystick1down", "joystick1right" };
	const std::vector<std::string> TRIGGERS = { "a", "b", "start", "hotkey", "up", "joystick1left", "joystick1up", "joystick1down", "joystick1right", "joystick2down", "joystick2right", "l3" };

	std::vector<std::string> allKeys()
	{
		std::vector<std::string> keys = { "KEY_NONE", "key_a", "" };
		for (const auto& [name, code] : old_pads::keyCodes)
			keys.emplace_back(name);
		return keys;
	}

	old_pads::Controller randomPad()
	{
		old_pads::Controller pad = { static_cast<int>(below(4)) - 1, pick({ "x", "y", "z" }), pick({ "", "/1", "/2" }), {} };
		for (const auto& name : INPUTS)
		{
			const auto type = name.starts_with("joystick") && below(8) != 0 ? old_pads::Type::Axis : static_cast<old_pads::Type>(below(8) == 0 ? 3 : below(3));
			if (below(5) != 0)
				pad.inputs[name] = { type, static_cast<int>(below(6)) - (below(20) == 0 ? 1 : 0), type == old_pads::Type::Axis ? (below(2) == 0 ? -1 : 1) : static_cast<int>(1 << below(4)) };
		}
		return pad;
	}

	std::set<std::string> some(const std::vector<std::string>& from, size_t count)
	{
		std::set<std::string> names;
		while (count-- > 0)
			names.insert(pick(from));
		return names;
	}

	std::vector<old_pads::KeyMapping> randomMappings()
	{
		static const std::vector<std::string> KEYS = allKeys();
		static const std::vector<std::string> FEW = { "KEY_LEFTCTRL", "KEY_Q", "BTN_LEFT", "KEY_RIGHTSHIFT", "KEY_1", "BTN_RIGHT" };
		std::vector<old_pads::KeyMapping> mappings;
		for (size_t count = below(6); count > 0; count--)
		{
			const bool isMouse = below(4) == 0;
			mappings.push_back({ some(isMouse ? std::vector<std::string>{ "joystick1", "joystick2", "a" } : TRIGGERS, below(4)),
			    isMouse ? "mouse" : pick({ "key", "key", "key", "", "exec" }), pick({ "", "all", "any", "sequence" }), some(below(2) == 0 ? KEYS : FEW, below(5)) });
		}
		return mappings;
	}

	// The mappings as Rust reads them
	struct Views
	{
		std::list<std::vector<EsText>> names;
		std::vector<EsKeyMapping> mappings;

		EsTexts list(const std::set<std::string>& texts)
		{
			auto& views = names.emplace_back();
			for (const auto& text : texts)
				views.push_back(view(text));
			return { views.data(), views.size() };
		}
	};

	struct Play
	{
		std::vector<int> states;   // of all the pads
		std::vector<std::string> events;

		int state(size_t pad, int kind, int id) const
		{
			return id < 0 ? 0 : states[pad * 32 + static_cast<size_t>(kind) * 8 + static_cast<size_t>(id)];
		}
	};

	void send(void* play, const EsPadEvent* event) noexcept
	{
		static const char* const NAMES[] = { "key", "button", "move" };
		static_cast<Play*>(play)->events.push_back(std::string(NAMES[event->kind]) + " " + std::to_string(event->x) + " " + std::to_string(event->y));
	}

	void randomStates(std::vector<int>& states)
	{
		for (size_t i = 0; i < states.size(); i++)
			if (below(3) == 0)
			{
				static const int PLACES[] = { 0, 16000, 16001, -16000, -16001, 32767, -32768, 6000, 6001 };
				const size_t kind = i / 8 % 4;
				states[i] = kind == 0 ? static_cast<int>(below(2)) : kind == 1 ? (below(2) == 0 ? PLACES[below(9)] : static_cast<int>(below(65536)) - 32768)
				                                                               : static_cast<int>(below(16));
			}
	}

	void comparePlay()
	{
		EsPadKeys* keys = es_pad_keys_new();
		old_pads::PadToKey old;
		size_t pads = 0;
		for (size_t player = below(4); player > 0; player--)
		{
			const auto pad = randomPad();
			const auto mappings = randomMappings();
			Views views;
			for (const auto& mapping : mappings)
				views.mappings.push_back({ 0, views.list(mapping.triggers), view(mapping.type), view(mapping.mode), views.list(mapping.targets), {} });
			std::vector<EsPadInput> inputs;
			for (const auto& [name, input] : pad.inputs)
				inputs.push_back({ view(name), static_cast<int32_t>(input.type), input.id, input.value });

			const bool isUseful = es_pad_keys_add(keys, { views.mappings.data(), views.mappings.size() }, { inputs.data(), inputs.size() });
			check(isUseful == old.add(mappings, pad), "pads");
			pads += isUseful ? 1 : 0;
		}

		std::set<int> used;
		const bool hasMouse = es_pad_keys_used(keys, &used, [](void* out, int32_t code) noexcept
		    { static_cast<std::set<int>*>(out)->insert(code); });
		size_t sticks = 0;
		const size_t actions = es_pad_keys_count(keys, &sticks);
		check(used == old.keys() && hasMouse == old.needsMouse() && std::pair(actions, sticks) == old.counts(), "what is used");

		Play play = { std::vector<int>((pads + 1) * 32), {} };
		for (int i = 0; i < 30; i++)
		{
			randomStates(play.states);
			es_pad_keys_poll(keys, &play, [](void* of, size_t pad, int32_t kind, int32_t id) noexcept
			    { return static_cast<int32_t>(static_cast<Play*>(of)->state(pad, kind, id)); }, send);
			old.poll([&play](size_t pad, int kind, int id)
			    { return play.state(pad, kind, id); });
		}
		es_pad_keys_stop(keys, &play, send);
		old.stop();
		check(play.events == old.events, "events");
		es_pad_keys_close(keys);
	}

	void compareSearch()
	{
		std::vector<old_pads::Joystick> joysticks;
		for (size_t count = below(5); count > 0; count--)
			joysticks.push_back({ pick({ "", "/1", "/2", "/3" }), pick({ "x", "y", "z" }) });

		std::vector<EsGamePad> connected;
		for (const auto& joystick : joysticks)
			connected.push_back({ view(joystick.path), view(joystick.guid) });

		const auto pad = randomPad();
		const EsGamePad wanted = { view(pad.devicePath), view(pad.guid) };
		for (const bool inAnyPlace : { false, true })
			check(es_game_pad_find(&wanted, pad.deviceIndex, { connected.data(), connected.size() }, inAnyPlace) == old_pads::findJoystick(pad, joysticks, inAnyPlace), "search");

		for (const auto& [name, input] : pad.inputs)
		{
			std::vector<int> states(32);
			randomStates(states);
			const int state = input.id < 0 ? 0 : states[static_cast<size_t>(input.type) * 8 + static_cast<size_t>(input.id)];
			check(es_game_pad_is_pressed(static_cast<int>(input.type), input.value, state) == old_pads::isPressed([state](int, int)
			                                                                                     { return state; }, input),
			    "pressed");
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 20000; i++)
	{
		comparePlay();
		compareSearch();
	}

	printf("20000 games of 30 readings, 40000 searches of a pad, %zu different\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
