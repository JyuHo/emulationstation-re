#include "CustomFeatures.h"
#include "utils/StringUtil.h"

#include <map>

EmulatorFeatures::Features operator|(EmulatorFeatures::Features a, EmulatorFeatures::Features b)
{
	return static_cast<EmulatorFeatures::Features>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}

EmulatorFeatures::Features operator&(EmulatorFeatures::Features a, EmulatorFeatures::Features b)
{
	return static_cast<EmulatorFeatures::Features>(static_cast<unsigned>(a) & static_cast<unsigned>(b));
}

EmulatorFeatures::Features EmulatorFeatures::parseFeatures(const std::string& features)
{
	EmulatorFeatures::Features ret = EmulatorFeatures::Features::none;

	for (const auto& name : Utils::String::split(features, ','))
	{
		std::string trim = Utils::String::trim(name);

		// Emulator-level capabilities are always read, even when a shared
		// feature happens to use the same value.
		static const std::map<std::string, EmulatorFeatures::Features> alwaysFlags = {
			{ "autosave", EmulatorFeatures::Features::autosave },
			{ "netplay", EmulatorFeatures::Features::netplay },
			{ "cheevos", EmulatorFeatures::Features::cheevos },
			{ "padtokeyboard", EmulatorFeatures::Features::padTokeyboard },
			{ "joystick2pad", EmulatorFeatures::Features::padTokeyboard }
		};

		auto always = alwaysFlags.find(trim);
		if (always != alwaysFlags.end())
		{
			ret = ret | always->second;
			continue;
		}

		// A shared feature with the same value overrides the generic options;
		// the shared declaration carries its own set of choices.
		if (CustomFeatures::SharedFeatures.any([trim](const auto& x)
		        { return x.value == trim; }))
			continue;

		static const std::map<std::string, EmulatorFeatures::Features> optionFlags = {
			{ "ratio", EmulatorFeatures::Features::ratio },
			{ "rewind", EmulatorFeatures::Features::rewind },
			{ "smooth", EmulatorFeatures::Features::smooth },
			{ "shaders", EmulatorFeatures::Features::shaders },
			{ "videofilters", EmulatorFeatures::Features::videofilters },
			{ "pixel_perfect", EmulatorFeatures::Features::pixel_perfect },
			{ "decoration", EmulatorFeatures::Features::decoration },
			{ "latency_reduction", EmulatorFeatures::Features::latency_reduction },
			{ "game_translation", EmulatorFeatures::Features::game_translation },
			{ "fullboot", EmulatorFeatures::Features::fullboot },
			{ "emulated_wiimotes", EmulatorFeatures::Features::emulated_wiimotes },
			{ "screen_layout", EmulatorFeatures::Features::screen_layout },
			{ "internal_resolution", EmulatorFeatures::Features::internal_resolution },
			{ "videomode", EmulatorFeatures::Features::videomode },
			{ "colorization", EmulatorFeatures::Features::colorization },
			{ "autocontrollers", EmulatorFeatures::Features::autocontrollers }
		};

		auto option = optionFlags.find(trim);
		if (option != optionFlags.end())
			ret = ret | option->second;
	}

	return ret;
}
