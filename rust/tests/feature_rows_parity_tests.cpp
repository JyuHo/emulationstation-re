// Compares the options of the emulators in Rust with the C++ code they replaced: GuiMenuFeatures*.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <iterator>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced
	std::map<std::string, std::string> settings;

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	template <size_t Count>
	const std::string& one(const std::string (&list)[Count])
	{
		return list[below(Count)];
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	bool startsWith(const std::string& string, const std::string& start)
	{
		return string.rfind(start, 0) == 0;
	}

	std::string setting(const std::string& name)
	{
		const auto it = settings.find(name);
		return it == settings.cend() ? "" : it->second;
	}

	std::vector<std::string> split(const std::string& string, char separator)
	{
		std::vector<std::string> parts;
		if (string.empty())
			return parts;
		size_t start = 0;
		for (size_t end = string.find(separator); end != std::string::npos; end = string.find(separator, start))
		{
			parts.push_back(string.substr(start, end - start));
			start = end + 1;
		}
		parts.push_back(string.substr(start));
		return parts;
	}

	const std::pair<std::string, EsFeatureControl> presets[] = {
		{ "hidden", EsFeatureControl::Hidden },
		{ "input", EsFeatureControl::Text },
		{ "password", EsFeatureControl::Password },
		{ "image", EsFeatureControl::Image },
		{ "video", EsFeatureControl::Video },
		{ "folder", EsFeatureControl::Folder },
		{ "document", EsFeatureControl::Document },
		{ "files", EsFeatureControl::File },
		{ "switch", EsFeatureControl::Switch },
		{ "switch_default_off", EsFeatureControl::Switch },
		{ "switchauto", EsFeatureControl::SwitchAuto },
		{ "switchon", EsFeatureControl::SwitchOn },
		{ "switch_default_on", EsFeatureControl::SwitchOn },
		{ "switchoff", EsFeatureControl::SwitchReversed },
		{ "switch_default_off_reverse_value", EsFeatureControl::SwitchReversed },
		{ "slider", EsFeatureControl::Slider },
		{ "sliderauto", EsFeatureControl::SliderAuto },
		{ "shaders", EsFeatureControl::Shaders },
		{ "shaderset", EsFeatureControl::Shaders },
		{ "videofilters", EsFeatureControl::VideoFilters },
		{ "decorations", EsFeatureControl::Decorations },
		{ "bezel", EsFeatureControl::Decorations },
		{ "videomodes", EsFeatureControl::VideoModes },
		{ "videomode", EsFeatureControl::VideoModes },
		{ "runners", EsFeatureControl::Runners },
		{ "", EsFeatureControl::Choice },
		{ "switches", EsFeatureControl::Choice },
		{ "Input", EsFeatureControl::Choice },
	};

	bool oldIsOn(const std::string& preset, const std::string& storedValue)
	{
		if (preset == "switchon" || preset == "switch_default_on")
			return storedValue != "0";
		if (preset == "switchoff" || preset == "switch_default_off_reverse_value")
			return storedValue != "1";
		return storedValue == "1";
	}

	std::string oldSwitchValue(const std::string& preset, bool state, bool autoState)
	{
		if (preset == "switchauto")
			return autoState ? "" : (state ? "1" : "0");
		if (preset == "switchon" || preset == "switch_default_on")
			return state ? "" : "0";
		if (preset == "switchoff" || preset == "switch_default_off_reverse_value")
			return state ? "" : "1";
		return state ? "1" : "";
	}

	// getFeatureMenuDescription
	std::string oldShown(const std::string& preset, std::string storedValue)
	{
		if (preset == "switchoff" || preset == "switch_default_off_reverse_value")
		{
			if (storedValue == "0")
				storedValue = "ON";
			else if (storedValue == "1")
				storedValue = "OFF";
		}
		else if (startsWith(preset, "switch"))
		{
			if (storedValue == "0")
				storedValue = "OFF";
			else if (storedValue == "1")
				storedValue = "ON";
		}
		return storedValue;
	}

	void checkPresets()
	{
		for (const auto& [preset, expected] : presets)
		{
			const EsFeatureControl control = es_feature_control(view(preset));
			check(control == expected, "control of " + preset);
			for (const std::string value : { "", "0", "1", "2", "on" })
			{
				const int shownAs = es_feature_shown_as(view(preset), view(value));
				check((shownAs < 0 ? value : shownAs == 1 ? "ON"
				                                          : "OFF") == oldShown(preset, value),
				    "shown value of " + preset);
				if (expected >= EsFeatureControl::Switch && expected <= EsFeatureControl::SwitchReversed)
					check(es_feature_is_on(control, view(value)) == oldIsOn(preset, value), "state of " + preset);
			}
			if (expected >= EsFeatureControl::Switch && expected <= EsFeatureControl::SwitchReversed)
				for (int state = 0; state < 4; ++state)
					check(text(es_feature_switch_value(control, (state & 1) != 0, (state & 2) != 0)) == oldSwitchValue(preset, (state & 1) != 0, (state & 2) != 0), "value of " + preset);
		}
	}

	std::string joined(const std::string& separator, int most)
	{
		static const std::string pieces[] = { "0", "100", "0.5", "-3", "%", "px", "", "auto", "1920x1080" };
		std::string result;
		for (int count = below(most); count > 0; --count)
			result += one(pieces) + (count > 1 || below(4) == 0 ? separator : "");
		return result;
	}

	void checkSlider()
	{
		const std::string parameters = joined(" ", 7);
		const std::vector<std::string> tokens = split(parameters, ' ');
		const auto number = [&tokens](size_t index, float usual)
		{ return tokens.size() > index ? es_text_to_float(view(tokens[index])) : usual; };
		for (const bool hasAuto : { false, true })
		{
			const EsFeatureSlider slider = es_feature_slider(view(parameters), hasAuto);
			const size_t suffix = hasAuto ? 3 : 4;
			check(slider.from == number(0, 0.0f) && slider.to == number(1, 100.0f) && slider.step == number(2, 1.0f), "slider " + parameters);
			check(hasAuto || slider.usual == number(3, 0.0f), "usual value of the slider " + parameters);
			check(text(slider.suffix) == (tokens.size() > suffix ? tokens[suffix] : ""), "suffix of the slider " + parameters);
		}
	}

	void checkVideoMode()
	{
		const std::string mode = joined(":", 6);
		const std::vector<std::string> tokens = split(mode, ':');
		EsText id = {};
		EsText name = {};
		const bool found = es_feature_video_mode(view(mode), &id, &name);
		check(found == !tokens.empty(), "video mode " + mode);
		if (tokens.empty() || !found)
			return;
		std::string expected;
		for (size_t i = 1; i < tokens.size(); i++)
		{
			if (i > 1)
				expected += ':';
			expected += tokens[i];
		}
		check(text(id) == tokens[0] && text(name) == expected, "parts of the video mode " + mode);
	}

	// getInheritedFeatureValue
	std::string oldInherited(const std::string& storageName, const std::string& storedValue)
	{
		std::string inheritedValue;
		if (startsWith(storageName, "global."))
			return inheritedValue;
		std::string systemSetting = storageName;
		bool querySystemSetting = false;
		const auto gameInfoStart = storageName.find("[\"");
		if (gameInfoStart != std::string::npos)
		{
			const auto gameInfoEnd = storageName.find("\"]");
			if (gameInfoEnd != std::string::npos)
			{
				systemSetting = storageName.substr(0, gameInfoStart) + storageName.substr(gameInfoEnd + 2);
				querySystemSetting = true;
			}
		}
		const auto dotPos = systemSetting.find('.');
		if (dotPos != std::string::npos)
		{
			const std::string globalStoredValue = setting("global." + systemSetting.substr(dotPos + 1));
			if (!globalStoredValue.empty() && globalStoredValue != "auto" && globalStoredValue != storedValue)
				inheritedValue = globalStoredValue;
		}
		if (querySystemSetting)
		{
			const std::string systemStoredValue = setting(systemSetting);
			if (!systemStoredValue.empty() && systemStoredValue != "auto" && systemStoredValue != storedValue)
				inheritedValue = systemStoredValue;
		}
		return inheritedValue;
	}

	void checkInherited()
	{
		static const std::string configs[] = { "global", "snes", "snes[\"a.zip\"]", "nes[\"b\"]", "nes[\"b", "nes\"]b[\"", "[\"\"]", "" };
		static const std::string options[] = { "ratio", "global.ratio", "shaders", "a.b", "" };
		static const std::string values[] = { "", "auto", "4/3", "16/9", "1" };
		settings.clear();
		for (const std::string config : { "global", "snes", "nes", "" })
			for (const auto& option : options)
				settings[config + "." + option] = one(values);

		const std::string& config = one(configs);
		const std::string& option = one(options);
		std::string expected = config + "." + option;
		if (config == "global" && startsWith(option, config + "."))
			expected = option;
		std::string name;
		es_feature_setting(view(config), view(option), &name, Utils::RustText::append);
		check(name == expected, "setting " + expected);

		const std::string& value = one(values);
		const auto get = [](EsText wanted, void* out, EsAppend append)
		{
			const std::string found = setting(text(wanted));
			append(out, view(found).data, found.size());
		};
		std::string inherited;
		es_feature_inherited(view(name), view(value), get, &inherited, Utils::RustText::append);
		check(inherited == oldInherited(name, value), "inherited value of " + name);
	}
}   // namespace

int main()
{
	checkPresets();
	for (int i = 0; i < 300000; ++i)
	{
		checkSlider();
		checkVideoMode();
		checkInherited();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
