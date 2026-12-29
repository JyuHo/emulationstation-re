// Compares the UI mode controller logic, now in Rust, with the C++ UIModeController it replaced
// (reference/OldUIModeController.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldUIModeController.h"

#include "es_rust_ui_mode.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace
{
	using OldUIModeController::Input;
	using OldUIModeController::World;
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	std::string escaped(const std::string& value)
	{
		std::string out;
		for (unsigned char byte : value)
		{
			if (byte >= 32 && byte < 127 && byte != '\\')
				out.push_back(static_cast<char>(byte));
			else
			{
				char buffer[8];
				snprintf(buffer, sizeof(buffer), "\\x%02x", byte);
				out += buffer;
			}
		}
		return out;
	}

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what.c_str());
	}

	template <typename T>
	T pick(const std::vector<T>& values)
	{
		return values[static_cast<size_t>(below(static_cast<int>(values.size())))];
	}

	struct Side
	{
		World* world = nullptr;
		EsUIModeController* controller = nullptr;
	};

	Side& sideOf(void* context)
	{
		return *static_cast<Side*>(context);
	}

	World& worldOf(void* context)
	{
		return *static_cast<World*>(context);
	}

	void give(const std::string& value, void* out, EsAppend append)
	{
		if (!value.empty())
		{
			const EsText piece = view(value);
			append(out, piece.data, piece.length);
		}
	}

	void addText(const std::string& value, void* out, EsAppend add)
	{
		const EsText piece = view(value);
		add(out, piece.data, piece.length);
	}

	void ffiPassKey(void* context, void* out, EsAppend append)
	{
		give(sideOf(context).world->getString("UIMode_passkey"), out, append);
	}

	void ffiUiMode(void* context, void* out, EsAppend append)
	{
		give(sideOf(context).world->getString("UIMode"), out, append);
	}

	bool ffiDebug(void* context)
	{
		return sideOf(context).world->getBool("Debug");
	}

	bool ffiForceKiosk(void* context)
	{
		return sideOf(context).world->getBool("ForceKiosk");
	}

	bool ffiForceKid(void* context)
	{
		return sideOf(context).world->getBool("ForceKid");
	}

	bool ffiLoadEmptySystems(void* context)
	{
		return sideOf(context).world->loadEmptySystems();
	}

	void ffiSetUIMode(void* context, EsText mode)
	{
		sideOf(context).world->setString("UIMode", text(mode));
	}

	void ffiSaveFile(void* context)
	{
		sideOf(context).world->saveFile();
	}

	void ffiReloadAndGoToStart(void* context)
	{
		sideOf(context).world->reloadAndGoToStart();
	}

	void ffiLogDebug(void* context, EsText message)
	{
		sideOf(context).world->logDebug(text(message));
	}

	EsUIModeHost makeHost(Side* side)
	{
		return { side,
			ffiPassKey,
			ffiUiMode,
			ffiDebug,
			ffiForceKiosk,
			ffiForceKid,
			ffiLoadEmptySystems,
			ffiSetUIMode,
			ffiSaveFile,
			ffiReloadAndGoToStart,
			ffiLogDebug };
	}

	Input toWorldInput(const EsUIModeInput& input)
	{
		Input result;
		result.device = input.device;
		result.type = input.kind;
		result.id = input.id;
		result.value = input.value;
		result.configured = input.configured;
		return result;
	}

	EsUIModeInput toFfiInput(const Input& input)
	{
		return { input.device, input.type, input.id, input.value, input.configured };
	}

	bool ffiIsMappedLike(void* context, EsText name, const EsUIModeInput* input)
	{
		return worldOf(context).isMappedLike(text(name), toWorldInput(*input));
	}

	void ffiMappedTo(void* context, const EsUIModeInput* input, void* out, EsAppend add)
	{
		for (const std::string& name : worldOf(context).getMappedTo(toWorldInput(*input)))
			addText(name, out, add);
	}

	void ffiDeviceName(void* context, void* out, EsAppend append)
	{
		give(worldOf(context).device, out, append);
	}

	void ffiInputText(void* context, const EsUIModeInput* input, void* out, EsAppend append)
	{
		give(worldOf(context).inputString(toWorldInput(*input)), out, append);
	}

	EsUIModeInputHost makeInputHost(World* world)
	{
		return { world, ffiIsMappedLike, ffiMappedTo, ffiDeviceName, ffiInputText };
	}

	const char* const SYMBOLS[8] = { "up", "down", "left", "right", "a", "b", "x", "y" };

	Input button(int id, int value = 1, int device = 0, bool configured = true)
	{
		Input input;
		input.device = device;
		input.type = OldUIModeController::TYPE_BUTTON;
		input.id = id;
		input.value = value;
		input.configured = configured;
		return input;
	}

	Input randomInput()
	{
		Input input;
		input.device = below(5) - 1;
		input.type = below(OldUIModeController::TYPE_COUNT);
		input.id = below(26) - 1;
		static const int VALUES[] = { -1, 0, 1, 2, 3, 4, 8, 15, 99 };
		input.value = VALUES[below(static_cast<int>(sizeof(VALUES) / sizeof(VALUES[0])))];
		input.configured = below(5) != 0;
		return input;
	}

	std::string randomPassKey()
	{
		static const std::vector<std::string> PASSKEYS = {
			"uuddlrlrba",
			"aaaba",
			"",
			"u",
			"a",
			"ua",
			"ba",
			"x",
			"y",
			"z",
			"uz",
			"zu",
			"a?",
			"?",
			std::string("u\0a", 3),
			"U",
			"uA",
			"udlr",
			"abxy",
			"uuddlrlrbaX",
			"\xc3\xa9u",
			"r",
			"d"
		};
		if (yes())
			return pick(PASSKEYS);

		const std::string alphabet("udlrabxy?zU \0\xff", 14);
		std::string passkey;
		for (int i = 0, length = below(12); i < length; ++i)
			passkey.push_back(alphabet[static_cast<size_t>(below(static_cast<int>(alphabet.size())))]);
		return passkey;
	}

	World makeWorld()
	{
		World world;
		static const std::vector<std::string> MODES = { "Full", "Kiosk", "Kid", "Basic", "", "full", "Kid " };
		static const std::vector<std::string> DEVICES = { "pad", "", "USB Gamepad", "pad \xc3\xa9", std::string("pad\0x", 5) };
		world.strings["UIMode"] = pick(MODES);
		world.strings["UIMode_passkey"] = randomPassKey();
		world.bools["Debug"] = yes();
		world.bools["ForceKiosk"] = below(3) == 0;
		world.bools["ForceKid"] = below(3) == 0;
		world.bools["LoadEmptySystems"] = yes();
		world.device = pick(DEVICES);

		for (int i = 0; i < 8; ++i)
			world.mapInput(SYMBOLS[i], button(i));
		world.mapInput("start", button(20));
		world.mapInput("select", Input{ 0, OldUIModeController::TYPE_KEY, 30, 1, true });

		for (int i = 0; i < 8; ++i)
		{
			switch (below(10))
			{
			case 0:
			case 1:
				// The same button for two names
				world.mapInput(SYMBOLS[i], button((i + 1 + below(7)) % 8));
				break;
			case 2:
				world.mapInput(SYMBOLS[i], randomInput());
				break;
			case 3:
			{
				Input hat;
				hat.device = 0;
				hat.type = OldUIModeController::TYPE_HAT;
				hat.id = below(2);
				hat.value = 1 << below(4);
				hat.configured = true;
				world.mapInput(SYMBOLS[i], hat);
				break;
			}
			case 4:
				world.mapInput(SYMBOLS[i], button(i, 1, 0, false));
				break;
			case 5:
				world.mappings.erase(SYMBOLS[i]);
				break;
			default:
				break;
			}
		}

		for (const char* name : { "hotkey", "pageup", "pagedown", "joystick1up" })
			if (yes())
				world.mapInput(name, randomInput());
		return world;
	}

	bool validInput(const World& world, const Input& input)
	{
		return input.type != OldUIModeController::TYPE_HAT && input.value != 0 && !world.getMappedTo(input).empty();
	}

	std::vector<Input> inputPool(const World& world)
	{
		std::vector<Input> pool;
		for (const auto& entry : world.mappings)
			pool.push_back(entry.second);
		for (int id = 0; id < 26; ++id)
		{
			pool.push_back(button(id));
			pool.push_back(button(id, 0));
		}
		for (int id = 0; id < 4; ++id)
		{
			pool.push_back(Input{ 0, OldUIModeController::TYPE_AXIS, id, 1, true });
			pool.push_back(Input{ 0, OldUIModeController::TYPE_AXIS, id, -1, true });
			pool.push_back(Input{ 0, OldUIModeController::TYPE_HAT, id, 1 << below(4), true });
			pool.push_back(Input{ 0, OldUIModeController::TYPE_KEY, 40 + id, 1, true });
			pool.push_back(Input{ -1, OldUIModeController::TYPE_KEY, 50 + id, 1, true });
			pool.push_back(button(60 + id, 1, 1));
		}
		for (int i = 0; i < 12; ++i)
			pool.push_back(randomInput());
		return pool;
	}

	bool inputForLetter(const World& world, char letter, Input& result)
	{
		const char* name = nullptr;
		switch (letter)
		{
		case 'u':
			name = "up";
			break;
		case 'd':
			name = "down";
			break;
		case 'l':
			name = "left";
			break;
		case 'r':
			name = "right";
			break;
		case 'a':
			name = "a";
			break;
		case 'b':
			name = "b";
			break;
		case 'x':
			name = "x";
			break;
		case 'y':
			name = "y";
			break;
		default:
			return false;
		}
		auto found = world.mappings.find(name);
		if (found == world.mappings.end())
			return false;
		const Input candidate = found->second;
		if (!validInput(world, candidate))
			return false;
		result = candidate;
		return true;
	}

	bool matchesLetter(const World& world, const Input& input, char letter)
	{
		for (const char* name : SYMBOLS)
			if (world.isMappedLike(name, input) && name[0] == letter)
				return true;
		return false;
	}

	class Comparison
	{
	  public:
		explicit Comparison(World& base)
		    : oldWorld(base), newWorld(base)
		{
			old = new OldUIModeController::UIModeController(oldWorld);
			newSide.world = &newWorld;
			newHost = makeHost(&newSide);
			newInputHost = makeInputHost(&newWorld);
			newSide.controller = es_ui_mode_controller_new(&newHost);
			EsUIModeHost* host = &newHost;
			Side* side = &newSide;
			newWorld.listener = [side, host](const std::string& name)
			{
				es_ui_mode_controller_on_setting_changed(side->controller, host, view(name));
			};
		}

		~Comparison()
		{
			newWorld.listener = nullptr;
			es_ui_mode_controller_free(newSide.controller);
			delete old;
		}

		World oldWorld;
		World newWorld;
		OldUIModeController::UIModeController* old = nullptr;
		Side newSide;
		EsUIModeHost newHost = {};
		EsUIModeInputHost newInputHost = {};
	};

	void compareState(Comparison& side, const std::string& what)
	{
		OldUIModeController::UIModeController& old = *side.old;
		World& oldWorld = side.oldWorld;
		World& newWorld = side.newWorld;
		EsUIModeController* now = side.newSide.controller;
		const EsUIModeHost& newHost = side.newHost;

		const std::string expectedMode = old.currentUIMode();
		std::string actualMode;
		es_ui_mode_controller_current_mode(now, &actualMode, Utils::RustText::append);
		check(expectedMode == actualMode, what + " current UI mode: old=" + escaped(expectedMode) + " new=" + escaped(actualMode));

		const int expectedCounter = old.passKeyCounter();
		const size_t actualCounter = es_ui_mode_controller_pass_key_counter(now);
		check(expectedCounter == static_cast<int>(actualCounter), what + " pass key counter: old=" + std::to_string(expectedCounter) + " new=" + std::to_string(actualCounter));

		const std::string expectedPassKey = old.getFormattedPassKeyStr();
		std::string actualPassKey;
		es_ui_mode_controller_formatted_pass_key(now, &actualPassKey, Utils::RustText::append);
		check(expectedPassKey == actualPassKey, what + " formatted pass key: old=" + escaped(expectedPassKey) + " new=" + escaped(actualPassKey));

		const std::vector<std::string> expectedModes = old.getUIModes();
		std::vector<std::string> actualModes;
		es_ui_mode_controller_modes(now, &actualModes, Utils::RustText::addItem);
		check(expectedModes == actualModes, what + " UI modes");

		check(old.isUIModeFull() == es_ui_mode_controller_is_full(now, &newHost), what + " isUIModeFull");
		check(old.isUIModeKid() == es_ui_mode_controller_is_kid(now, &newHost), what + " isUIModeKid");
		check(old.isUIModeKiosk() == es_ui_mode_controller_is_kiosk(now, &newHost), what + " isUIModeKiosk");

		check(old.loadEmptySystems() == es_ui_mode_controller_load_empty_systems(now, &newHost), what + " LoadEmptySystems");
		check(oldWorld.loadEmptyCalls == newWorld.loadEmptyCalls, what + " LoadEmptySystems calls");

		check(oldWorld.logs == newWorld.logs, what + " logs");
		check(oldWorld.events == newWorld.events, what + " events");
		check(oldWorld.saves == newWorld.saves, what + " saves");
		check(oldWorld.reloads == newWorld.reloads, what + " reloads");
		check(oldWorld.getString("UIMode") == newWorld.getString("UIMode"), what + " UIMode setting");
		check(oldWorld.getString("UIMode_passkey") == newWorld.getString("UIMode_passkey"), what + " UIMode_passkey setting");

		if (oldWorld.logs != newWorld.logs)
		{
			for (size_t i = 0; i < std::max(oldWorld.logs.size(), newWorld.logs.size()); ++i)
			{
				const std::string oldLine = i < oldWorld.logs.size() ? oldWorld.logs[i] : "(none)";
				const std::string newLine = i < newWorld.logs.size() ? newWorld.logs[i] : "(none)";
				if (oldLine != newLine)
					printf("  log old: %s\n  log new: %s\n", escaped(oldLine).c_str(), escaped(newLine).c_str());
			}
		}
		oldWorld.clearEffects();
		newWorld.clearEffects();
	}

	bool compareListen(Comparison& side, const Input& input, const std::string& what)
	{
		const std::string label = what + " listen(" + std::to_string(input.device) + "," + std::to_string(input.type) + "," + std::to_string(input.id) + "," + std::to_string(input.value) + "," + (input.configured ? "1" : "0") + ")";
		const bool expected = side.old->listen(input);
		const bool actual = es_ui_mode_controller_listen(side.newSide.controller, &side.newHost, &side.newInputHost, toFfiInput(input));
		check(expected == actual, label + " returned old=" + (expected ? "true" : "false") + " new=" + (actual ? "true" : "false"));
		compareState(side, label);
		return expected;
	}

	void compareSetString(Comparison& side, const std::string& name, const std::string& value, const std::string& what)
	{
		const std::string label = what + " setString(" + name + "=" + escaped(value) + ")";
		side.oldWorld.setString(name, value);
		side.newWorld.setString(name, value);
		compareState(side, label);
	}

	void compareSetBool(Comparison& side, const std::string& name, bool value, const std::string& what)
	{
		const std::string label = what + " setBool(" + name + "=" + (value ? "true" : "false") + ")";
		side.oldWorld.setBool(name, value);
		side.newWorld.setBool(name, value);
		compareState(side, label);
	}

	void compareSettingChanged(Comparison& side, const std::string& name, const std::string& what)
	{
		const std::string label = what + " onSettingChanged(" + escaped(name) + ")";
		side.old->onSettingChanged(name);
		es_ui_mode_controller_on_setting_changed(side.newSide.controller, &side.newHost, view(name));
		compareState(side, label);
	}

	void compareMonitor(Comparison& side, const std::string& what)
	{
		side.old->monitorUIMode();
		es_ui_mode_controller_monitor(side.newSide.controller, &side.newHost);
		compareState(side, what + " monitorUIMode");
	}

	// Feeds the rest of the passkey sequence from the current progress of the old controller.
	void typePassKeyRest(Comparison& side, const std::string& passkey, const std::string& what)
	{
		if (passkey.empty())
		{
			const std::vector<Input> pool = inputPool(side.oldWorld);
			for (const Input& input : pool)
			{
				if (validInput(side.oldWorld, input))
				{
					compareListen(side, input, what + " empty pass key");
					return;
				}
			}
			return;
		}
		for (int i = side.old->passKeyCounter(); i < static_cast<int>(passkey.length()); ++i)
		{
			Input input;
			if (!inputForLetter(side.oldWorld, passkey[static_cast<size_t>(i)], input))
				break;
			compareListen(side, input, what + " char " + std::to_string(i));
			if (side.old->passKeyCounter() == 0 && side.oldWorld.getString("UIMode") == "Full")
				break;
		}
	}

	void typeWrongThenRest(Comparison& side, const std::string& passkey, const std::string& what)
	{
		const int counter = side.old->passKeyCounter();
		if (counter >= static_cast<int>(passkey.length()) || passkey.empty())
			return;
		const char expectedChar = passkey[static_cast<size_t>(counter)];
		const std::vector<Input> pool = inputPool(side.oldWorld);
		for (const Input& input : pool)
		{
			if (validInput(side.oldWorld, input) && !matchesLetter(side.oldWorld, input, expectedChar))
			{
				compareListen(side, input, what + " wrong input");
				break;
			}
		}
		typePassKeyRest(side, passkey, what + " after wrong");
	}

	void changeMapping(Comparison& side, const std::string& what)
	{
		std::vector<std::string> names = { SYMBOLS[0], SYMBOLS[1], SYMBOLS[2], SYMBOLS[3], SYMBOLS[4], SYMBOLS[5], SYMBOLS[6], SYMBOLS[7], "start", "select", "hotkey", "pageup" };
		const std::string name = pick(names);
		const Input input = randomInput();
		side.oldWorld.mapInput(name, input);
		side.newWorld.mapInput(name, input);
		compareState(side, what + " mapping " + name + "=" + std::to_string(input.type) + ":" + std::to_string(input.id) + ":" + std::to_string(input.value) + ":" + (input.configured ? "1" : "0"));
	}

	void oneRandomCase()
	{
		World base = makeWorld();
		const std::string passkey = base.getString("UIMode_passkey");
		Comparison side(base);
		compareState(side, "initial");

		for (int step = 0, steps = 12 + below(35); step < steps; ++step)
		{
			switch (below(13))
			{
			case 0:
			case 1:
			case 2:
			case 3:
			case 4:
			case 5:
			{
				const std::vector<Input> pool = inputPool(side.oldWorld);
				compareListen(side, pick(pool), "step " + std::to_string(step));
				break;
			}
			case 6:
				typePassKeyRest(side, passkey, "step " + std::to_string(step) + " passkey");
				break;
			case 7:
				typeWrongThenRest(side, passkey, "step " + std::to_string(step) + " typo");
				break;
			case 8:
			{
				static const std::vector<std::string> MODES = { "Full", "Kiosk", "Kid", "Basic", "", "full" };
				compareSetString(side, "UIMode", yes() ? pick(MODES) : side.oldWorld.getString("UIMode"), "step " + std::to_string(step));
				break;
			}
			case 9:
			{
				static const std::vector<std::string> SETTINGS = { "Debug", "ForceKiosk", "ForceKid", "LoadEmptySystems" };
				compareSetBool(side, pick(SETTINGS), yes(), "step " + std::to_string(step));
				break;
			}
			case 10:
			{
				static const std::vector<std::string> NAMES = { "UIMode", "UIMode_passkey", "Debug", "ForceKiosk", "Other", "" };
				compareSettingChanged(side, pick(NAMES), "step " + std::to_string(step));
				break;
			}
			case 11:
				compareSetString(side, "UIMode_passkey", randomPassKey(), "step " + std::to_string(step));
				break;
			default:
				if (yes())
					compareMonitor(side, "step " + std::to_string(step));
				else
					changeMapping(side, "step " + std::to_string(step));
				break;
			}
		}
		compareState(side, "final");
	}

	void edgeCases()
	{
		// Every mode with every ForceKiosk / ForceKid pair, including unknown modes, and LoadEmptySystems
		static const std::vector<std::string> MODES = { "Full", "Kiosk", "Kid", "Basic", "", "Kid " };
		for (const std::string& mode : MODES)
		{
			for (int force = 0; force < 4; ++force)
			{
				World base;
				base.strings["UIMode"] = mode;
				base.strings["UIMode_passkey"] = "aa";
				base.bools["ForceKiosk"] = (force & 1) != 0;
				base.bools["ForceKid"] = (force & 2) != 0;
				base.bools["LoadEmptySystems"] = yes();
				base.mapInput("up", button(0));
				base.mapInput("a", button(1));
				Comparison side(base);
				compareState(side, "force matrix " + escaped(mode) + " " + std::to_string(force));
				compareSetString(side, "UIMode", pick(MODES), "force matrix transition");
				compareSetBool(side, "ForceKiosk", !base.getBool("ForceKiosk"), "force matrix toggle");
				compareSetBool(side, "LoadEmptySystems", !base.getBool("LoadEmptySystems"), "empty toggle");
			}
		}

		// Every passkey shape: complete, empty, unknown letters, null and UTF-8 bytes
		static const std::vector<std::string> PASSKEYS = {
			"",
			"u",
			"a",
			"ua",
			"aa",
			"uuddlrlrba",
			"aaaba",
			"uz",
			"zu",
			std::string("u\0a", 3),
			"\xc3\xa9u",
			"U",
			"uA",
			"abxy",
			"udlr??ab"
		};
		for (const std::string& passkey : PASSKEYS)
		{
			for (bool debug : { false, true })
			{
				World base;
				base.strings["UIMode"] = "Kid";
				base.strings["UIMode_passkey"] = passkey;
				base.bools["Debug"] = debug;
				base.device = "pad \xc3\xa9";
				for (int i = 0; i < 8; ++i)
					base.mapInput(SYMBOLS[i], button(i));
				base.mapInput("start", button(20));
				Comparison side(base);
				compareState(side, "passkey " + escaped(passkey) + " debug " + (debug ? "1" : "0"));
				typePassKeyRest(side, passkey, "passkey " + escaped(passkey));
				typePassKeyRest(side, passkey, "passkey again " + escaped(passkey));
				compareSetString(side, "UIMode", "Kid", "passkey reset mode");
				typeWrongThenRest(side, passkey, "passkey typo " + escaped(passkey));
			}
		}

		// Setting changes and listeners
		{
			World base;
			base.strings["UIMode"] = "Kid";
			base.strings["UIMode_passkey"] = "ab";
			base.mapInput("a", button(0));
			base.mapInput("b", button(1));
			Comparison side(base);
			compareState(side, "monitor initial");
			compareMonitor(side, "monitor idle");
			compareSettingChanged(side, "Debug", "monitor other name");
			compareSetString(side, "UIMode", "Kiosk", "monitor change to kiosk");
			compareSettingChanged(side, "UIMode", "monitor same setting");
			compareSetString(side, "UIMode", "Kiosk", "monitor unchanged setting");
			compareSetString(side, "UIMode", "Full", "monitor change to full");
			compareListen(side, button(0), "monitor listen full");
			compareListen(side, button(1), "monitor listen full b");
		}
	}
}   // namespace

int main()
{
	edgeCases();
	for (int i = 0; i < 800; ++i)
		oneRandomCase();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
