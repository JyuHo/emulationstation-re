// Compares the inputs of the pads in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldInputs.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <random>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	template <size_t N>
	std::string one(const char* const (&items)[N])
	{
		return items[below(N)];
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	void matches()
	{
		const OldInputs::Input mapped = { static_cast<OldInputs::InputType>(below(6)), below(3), below(12) - 2, true };
		const OldInputs::Input used = { static_cast<OldInputs::InputType>(below(6)), below(3), below(12) - 2, false };
		const EsInput first = { mapped.type, mapped.id, mapped.value };
		const EsInput second = { used.type, used.id, used.value };
		check(OldInputs::isMappedTo(mapped, used) == es_input_is(&first, &second), "input " + std::to_string(mapped.type) + " " + std::to_string(mapped.value) + " " + std::to_string(used.value));
	}

	struct Inputs
	{
		std::vector<std::pair<std::string, OldInputs::Input>> known;
		std::vector<std::string> unknown;
	};

	void mappings()
	{
		static const char* const KEYS[] = { "a", "b", "x", "y", "back", "start", "leftshoulder", "rightshoulder", "dpup", "dpright", "dpdown", "dpleft", "leftx", "lefty", "rightx", "righty",
			"lefttrigger", "righttrigger", "leftstick", "rightstick", "guide", "platform", "crc", "hint", "sdk", "touchpad", "paddle1", "paddle4", "misc1", "misc6", "misc7", "+leftx", "-lefty", "A", "", " a" };
		// Not the axes that go the other way, as a2~: the old code read them all as the axis 0
		static const char* const VALUES[] = { "a", "b", "h", "h0.", "h0..", "h.", "-a", "+a", "-b", "+h0.", "", "-", "c", "a ", "b-" };
		static const char* const ENDS[] = { "", "", "", "0", "1", "2", "4", "8", "15", "x", ":1", ".5" };

		std::string mapping = below(2) == 0 ? "030000005e0400008e02000014010000,Xbox 360 Controller," : "";
		for (int count = below(24); count > 0; --count)
		{
			mapping += one(KEYS);
			mapping += below(20) == 0 ? "" : ":";
			mapping += one(VALUES);
			mapping += one(ENDS);
			mapping += below(20) == 0 ? ",," : ",";
		}

		const bool isASouth = below(2) == 0;
		Inputs old;
		OldInputs::loadFromSdlMapping(mapping, isASouth, old.known, old.unknown);
		Inputs now;
		es_inputs_read_sdl(
		    view(mapping), isASouth, &now, [](void* out, EsText name, EsInput input)
		    { static_cast<Inputs*>(out)->known.push_back({ text(name), { static_cast<OldInputs::InputType>(input.kind), input.id, input.value, true } }); },
		    [](void* out, const uint8_t* name, size_t length)
		    { static_cast<Inputs*>(out)->unknown.push_back(text({ name, length })); });

		const auto same = [](const auto& a, const auto& b)
		{ return a.first == b.first && a.second.type == b.second.type && a.second.id == b.second.id && a.second.value == b.second.value; };
		check(std::equal(old.known.begin(), old.known.end(), now.known.begin(), now.known.end(), same), "mapping " + mapping);
		check(old.unknown == now.unknown, "unknown names of " + mapping);
	}

	void axes()
	{
		static const int VALUES[] = { 0, 22999, 23000, 23001, -23000, -23001, 32767, -32768 };
		const int start = below(2) == 0 ? 0 : VALUES[below(8)];
		int oldPrevious = 0;
		int nowPrevious = 0;
		for (int i = 0; i < 20; ++i)
		{
			const int value = below(3) == 0 ? VALUES[below(8)] : below(65536) - 32768;
			const int old = OldInputs::axis(value, start, oldPrevious);
			const int now = es_input_axis(value, start, &nowPrevious);
			check(old == now && oldPrevious == nowPrevious, "axis " + std::to_string(value) + " from " + std::to_string(start) + ": " + std::to_string(old) + " " + std::to_string(now));
		}
	}

	void players()
	{
		static const char* const PATHS[] = { "", "/dev/input/event3", "/dev/input/event4", "/dev/input/event5", "/sys/usb1", "/sys/\xC3\xA9", "/sys/usb2", "/sys/usb3" };
		static const char* const NAMES[] = { "", "Xbox 360 Controller", "Sony", "8BitDo", "8bitdo" };
		static const char* const GUIDS[] = { "", "03000000", "05000000" };
		const auto pad = [](int index)
		{ return OldInputs::InputConfig{ one(PATHS), one(NAMES), one(GUIDS), index }; };
		const auto toRust = [](const OldInputs::InputConfig& config)
		{ return EsPlayerPad{ view(config.path), view(config.name), view(config.guid), config.index }; };

		std::vector<OldInputs::InputConfig> configs;
		for (int count = below(11), i = 0; i < count; ++i)
			configs.push_back(pad(i));
		std::shuffle(configs.begin(), configs.end(), generator);

		std::vector<OldInputs::InputConfig*> pointers;
		std::vector<EsPlayerPad> pads;
		for (auto& config : configs)
		{
			pointers.push_back(&config);
			pads.push_back(toRust(config));
		}

		std::array<OldInputs::InputConfig, OldInputs::MAX_PLAYERS> settings;
		std::vector<EsPlayerPad> choices;
		for (auto& setting : settings)
		{
			if (below(2) == 0)
				setting = pad(0);
			choices.push_back(toRust(setting));
		}

		auto old = OldInputs::computePlayersConfigs(pointers, settings);
		std::array<int32_t, OldInputs::MAX_PLAYERS> now;
		es_inputs_assign({ pads.data(), pads.size() }, { choices.data(), choices.size() }, now.data());
		for (int player = 0; player < OldInputs::MAX_PLAYERS; ++player)
			check(old[player] == (now[player] < 0 ? nullptr : &configs[now[player]]), "player " + std::to_string(player + 1) + " with " + std::to_string(configs.size()) + " pads");
	}

	void names()
	{
		static const char* const NAMES[] = { "a", "b", "x", "y", "A", "", "left", "right", "up", "down", "Up", "start", "l2", "axis", "button", "hat", "key", "cec-button", "Axis", "error", "hats" };
		const std::string name = one(NAMES);
		const bool isASouth = below(2) == 0;

		check(OldInputs::buttonLabel(name, isASouth) == text(es_button_sign(view(name), ES_BUTTON_LABEL, isASouth)), "label of " + name);
		check(OldInputs::buttonDisplayName(name, isASouth) == text(es_button_sign(view(name), ES_BUTTON_PLACE, isASouth)), "place of " + name);
		check(OldInputs::buttonImage(name, isASouth) == text(es_button_sign(view(name), ES_BUTTON_PICTURE, isASouth)), "picture of " + name);

		bool isReversed = true;
		const std::string stick = text(es_input_stick(view(name), &isReversed));
		check(OldInputs::stick(name) == std::make_pair(stick, isReversed), "stick for " + name);

		const int kind = below(9) - 2;
		check(OldInputs::stringToInputType(name) == static_cast<int>(es_input_kind_number(view(name))), "number of " + name);
		check(OldInputs::inputTypeToString(static_cast<OldInputs::InputType>(kind)) == text(es_input_kind_name(kind)), "name of " + std::to_string(kind));
	}

	void presses()
	{
		OldInputs::MultiStateInput old;
		EsHeldButton now = { 0, false };
		for (int i = 0; i < 30; ++i)
		{
			const bool isInput = below(3) == 0;
			const bool isMapped = below(5) != 0;
			const int value = below(3) - 1;
			const int time = below(4) == 0 ? 500 - below(3) : below(200);
			const bool before = isInput ? old.isShortPressed(isMapped, value) : old.isLongPressed(time);
			const bool after = isInput ? es_held_button_input(&now, isMapped, value != 0) : es_held_button_wait(&now, time);
			check(before == after, "press " + std::to_string(i));
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 100000; ++i)
	{
		matches();
		mappings();
		axes();
		players();
		names();
		presses();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
