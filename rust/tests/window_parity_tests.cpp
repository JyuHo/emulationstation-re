// Compares the window in Rust (shortcuts, help, frames, battery, power saver) with the C++ code it replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldWindow.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <random>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	template <typename T, size_t N>
	T one(const T (&items)[N])
	{
		return items[below(N)];
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	void inputs()
	{
		const int device = below(10) - 2;
		std::map<int, int> players;
		for (int player = 0; player < 3; ++player)
			if (below(2) == 0)
				players[player] = below(8);
		const int first = players.count(0) == 0 ? -1 : players[0];
		check(OldWindow::isIgnored(device, players) == es_is_other_player(device, first), "pad " + std::to_string(device) + " with " + std::to_string(first));

		static const SDL_Keycode KEYS[] = { SDLK_RETURN, SDLK_RETURN, SDLK_F9, SDLK_F8, SDLK_G, SDLK_T, SDLK_I, SDLK_M, SDLK_A, SDLK_KP_ENTER, SDLK_ESCAPE };
		static const char* const NAMES[] = { "", "", "full screen", "frame rate", "grid", "text", "image", "mouse" };
		const int key = below(20) == 0 ? below(70000) - 300 : static_cast<int>(one(KEYS));
		const int value = below(3) - 1;
		const bool alt = below(2) == 0;
		const bool control = below(2) == 0;
		const EsShortcut shortcut = es_window_shortcut(key, value != 0, alt, control);
		const std::pair<std::string, bool> now = { NAMES[shortcut], shortcut != ES_SHORTCUT_NONE };
		check(OldWindow::keyboardShortcut(key, value, alt, control) == now, "key " + std::to_string(key) + " " + now.first);
	}

	void help()
	{
		static const char* const BUTTONS[] = { "up/down", "left/right", "up/down/left/right", "a", "b", "x", "y", "l", "r", "lr", "start", "select", "F1", "l2", "" };
		static const char* const ACTIONS[] = { "CHOOSE", "SELECT", "BACK", "CHOOSE", "SAVE (HOLD) / STATES", "MENU/HELP", "(X", "", "\xC3\x89TAT" };

		// 16 at most, as the old sort only kept the order of the same ones up to there
		std::vector<OldWindow::HelpPrompt> prompts;
		for (int count = below(17); count > 0; --count)
			prompts.push_back({ one(BUTTONS), one(ACTIONS), prompts.size() });
		std::vector<EsHelpPrompt> list;
		for (const auto& prompt : prompts)
			list.push_back({ view(prompt.first), view(prompt.second) });

		const bool isInverted = below(2) == 0;
		const std::string ok = isInverted ? "b" : "a";
		const std::string back = isInverted ? "a" : "b";
		std::vector<std::pair<size_t, std::string>> now;
		es_window_help({ list.data(), list.size() }, view(ok), view(back), &now, [](void* out, size_t place, EsText button)
		    { static_cast<decltype(now)*>(out)->emplace_back(place, text(button)); });

		std::vector<std::pair<size_t, std::string>> old;
		for (const auto& prompt : OldWindow::helpPrompts(prompts, ok, back))
			old.emplace_back(prompt.place, prompt.first);
		check(old == now, "help of " + std::to_string(prompts.size()) + " prompts");

		const std::string button = one(BUTTONS);
		const std::string action = one(ACTIONS);
		check(OldWindow::iconPath(button) == text(es_help_picture(view(button))), "picture of " + button);
		check(OldWindow::shortText(action) == text(es_help_short(view(action))), "short " + action);
	}

	void frames()
	{
		OldWindow::Frames old;
		EsFrames now = { 0, 0, 10 };
		int oldShown = below(3) - 2;
		int nowShown = oldShown;
		for (int i = 0; i < 40; ++i)
		{
			const int time = below(10) == 0 ? below(3000) : below(40);
			std::string speed;
			EsFrames counted;
			if (es_frames_add(&now, time, &counted))
				es_frames_speed(&counted, &speed, Utils::RustText::append);
			check(old.update(time) == speed && old.mAverageDeltaTime == now.average, "frames " + speed);

			const bool hides = OldWindow::hidesCursor(oldShown, time);
			check(hides == es_pointer_wait(&nowShown, time) && oldShown == nowShown, "pointer " + std::to_string(oldShown));
		}
	}

	void power()
	{
		static const char* const NAMES[] = { "charge", "full", "75", "50", "25", "empty" };
		std::string pictures[6];
		EsText views[6];
		for (int i = 0; i < 6; ++i)
		{
			pictures[i] = below(4) == 0 ? "" : NAMES[i];
			views[i] = view(pictures[i]);
		}
		const int level = below(103) - 1;
		const bool isCharging = below(3) == 0;
		check(OldWindow::batteryPicture(level, isCharging, pictures) == text(es_battery_picture(level, isCharging, views)), "battery " + std::to_string(level));

		static const char* const MODES[] = { "disabled", "instant", "enhanced", "default", "", "Instant" };
		static const char* const BEHAVIORS[] = { "dim", "black", "random video", "slideshow", "suspend", "" };
		static const int TIMES[] = { 0, 1, -1, 200, 3000, 10000, 60000, 300000 };
		const std::string mode = one(MODES);
		const int wait = es_power_mode(view(mode));
		check(OldWindow::powerMode(mode) == wait, "mode " + mode);

		const std::string behavior = one(BEHAVIORS);
		const EsScreensaverTimes times = { view(behavior), one(TIMES), one(TIMES), one(TIMES) };
		const EsPowerTimeouts now = es_power_timeouts(wait, &times);
		check(OldWindow::timeouts(wait, behavior, times.time, times.videoTime, times.imageTime) == std::make_pair(now.start, now.next), "timeouts of " + mode + " " + behavior);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 60000; ++i)
	{
		inputs();
		help();
		frames();
		power();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
