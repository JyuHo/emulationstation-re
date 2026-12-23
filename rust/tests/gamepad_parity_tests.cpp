// Compares the controls of made-up pads, and the environment given to the emulators, in Rust with the C++ code it
// replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldGamepad.h"
#include "util/Gamepad.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <random>
#include <string>

namespace
{
	using es::launcher::Command;
	using es::launcher::Controller;
	using es::launcher::InputBinding;
	namespace util = es::launcher::util;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& what)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, what.c_str());
	}

#define CHECK(x, what) check((x), #x, __LINE__, (what))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	int number(int first, int last)
	{
		return first + static_cast<int>(generator() % static_cast<unsigned>(last - first + 1));
	}

	const char* pick(std::initializer_list<const char*> texts)
	{
		return texts.begin()[generator() % texts.size()];
	}

	const char* const names[] = { "a", "b", "x", "y", "l2", "r2", "l3", "r3", "pageup", "pagedown", "start", "select", "up", "down", "left", "right",
		"joystick1up", "joystick1left", "joystick2up", "joystick2left", "joystick1down", "hotkey", "l1", "", "A", "unknown" };

	Controller randomPad()
	{
		Controller pad;
		pad.guid = pick({ "0300ABCD5e0400008e02000014010000", "03000000de280000ff11000001000000", "", "abc", "05000000C82D" });
		pad.name = pick({ "Xbox 360", "Pad, with, commas", "", "Man\xc3\xa9tte", "8BitDo\nPro" });
		// few numbers, so that the hotkey is often shared
		for (const char* name : names)
			if (generator() % 4 != 0)
				pad.inputs[name] = InputBinding{ static_cast<InputBinding::Type>(generator() % 4), number(-1, 12), number(-1, 8) };
		return pad;
	}

	void comparePads()
	{
		std::vector<Controller> pads;
		for (int count = number(0, 4); count > 0; --count)
			pads.push_back(randomPad());

		const std::string config = util::gameControllerConfig(pads);
		CHECK(config == util::reference::gameControllerConfig(pads), config);
		for (const Controller& pad : pads)
			CHECK(util::hotkeyControl(pad) == util::reference::hotkeyControl(pad), config);
	}

	void compareGuids()
	{
		std::string guid;
		for (int length = generator() % 2 == 0 ? 32 : number(0, 40); length > 0; --length)
			guid += static_cast<char>(generator() % 4 == 0 ? number(1, 127) : pick({ "0", "a", "F", "9" })[0]);
		CHECK(util::guidWithoutCrc(guid) == util::reference::guidWithoutCrc(guid), guid);
	}

	// The variables that the player may have set
	void compareEnvironment()
	{
		for (const char* name : { "SDL_JOYSTICK_HIDAPI", "SDL_JOYSTICK_HIDAPI_PS4", "SDL_JOYSTICK_HIDAPI_ZUIKI", "SDL_JOYSTICK_LINUX_DIGITAL_HATS" })
		{
			const std::string value = pick({ "unset", "", "0", "1", "FALSE", "false", "true" });
			if (value == "unset")
				unsetenv(name);
			else
				setenv(name, value.c_str(), 1);
		}

		Command command;
		command.env["SDL_JOYSTICK_HIDAPI_PS4"] = "kept or replaced";
		Command old = command;
		const std::vector<Controller> pads{ randomPad() };
		util::setPadEnvironment(command, pads);
		util::reference::setPadEnvironment(old, pads);
		CHECK(command.env == old.env, "environment");
	}
}   // namespace

int main()
{
	for (const char* name : names)
		CHECK(util::padControl(name) == util::reference::padControl(name), name);
	for (int i = 0; i < 20000; ++i)
	{
		comparePads();
		compareGuids();
		compareEnvironment();
	}
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
