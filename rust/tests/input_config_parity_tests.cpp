// Compares the rules of the controller configuration dialog in Rust with the C++ code it replaced
// (reference/OldInputConfig.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldInputConfig.h"

#include "es_rust_input_config.h"
#include "utils/RustText.h"

#include <cstdio>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261230);   // always the same data, so a failure can be reproduced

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

	OldInputConfig::Input fromRust(const EsInputConfigInput& input)
	{
		return OldInputConfig::Input(input.device, input.kind, input.id, input.value, input.configured);
	}

	EsInputConfigInput toRust(const OldInputConfig::Input& input)
	{
		return { input.device, input.type, input.id, input.value, input.configured };
	}

	struct Harness
	{
		OldInputConfig::Config config;
		int cursor = 0;
		int stopCount = 0;
		std::vector<std::string> texts;
		std::vector<unsigned int> colors;
	};

	Harness* harnessOf(void* context)
	{
		return static_cast<Harness*>(context);
	}

	bool hostMappedAny(void* context, const EsInputConfigInput* input) noexcept
	{
		return static_cast<Harness*>(context)->config.getMappedTo(fromRust(*input)).size() > 0;
	}

	bool hostIsMappedTo(void* context, EsText name, const EsInputConfigInput* input) noexcept
	{
		return static_cast<Harness*>(context)->config.isMappedTo(Utils::RustText::text(name), fromRust(*input));
	}

	void hostMapInput(void* context, EsText name, const EsInputConfigInput* input) noexcept
	{
		static_cast<Harness*>(context)->config.mapInput(Utils::RustText::text(name), fromRust(*input));
	}

	void hostUnmapInput(void* context, EsText name) noexcept
	{
		static_cast<Harness*>(context)->config.unmapInput(Utils::RustText::text(name));
	}

	bool hostGetInput(void* context, EsText name, EsInputConfigInput* input) noexcept
	{
		OldInputConfig::Input mapped;
		if (!static_cast<Harness*>(context)->config.getInputByName(Utils::RustText::text(name), &mapped))
			return false;
		*input = toRust(mapped);
		return true;
	}

	void hostClear(void* context) noexcept
	{
		static_cast<Harness*>(context)->config.clear();
	}

	void sayInputConfig(void*, EsInputConfigText text, int32_t seconds, const EsInputConfigInput* input, void* out, EsAppend append) noexcept
	{
		std::string words;
		switch (text)
		{
		case EsInputConfigText::Press:
			words = "PRESS ANYTHING";
			break;
		case EsInputConfigText::NotDefined:
			words = "-NOT DEFINED-";
			break;
		case EsInputConfigText::AlreadyTaken:
			words = "ALREADY TAKEN";
			break;
		case EsInputConfigText::Assigned:
			words = Utils::String::toUpper(input != nullptr ? fromRust(*input).string() : OldInputConfig::Input().string());
			break;
		case EsInputConfigText::HoldFor:
			words = "HOLD FOR " + std::to_string(seconds) + "S TO SKIP";
			break;
		}
		append(out, reinterpret_cast<const uint8_t*>(words.data()), words.size());
	}

	void stopScrolling(void* context) noexcept
	{
		harnessOf(context)->stopCount++;
	}

	int32_t moveCursor(void* context) noexcept
	{
		auto* harness = harnessOf(context);
		if (harness->cursor + 1 >= 21)
			return -1;
		harness->cursor++;
		return harness->cursor;
	}

	void addChange(void* context, const EsInputConfigRowChange* change) noexcept
	{
		auto* harness = harnessOf(context);
		if (change->row < harness->texts.size())
		{
			harness->texts[change->row] = Utils::RustText::text(change->text);
			harness->colors[change->row] = change->color;
		}
	}

	struct RowSink
	{
		std::vector<OldInputConfig::Row> rows;
	};

	void addRow(void* out, const EsInputConfigRow* row) noexcept
	{
		static_cast<RowSink*>(out)->rows.push_back({ Utils::RustText::text(row->name), row->skippable, Utils::RustText::text(row->display), Utils::RustText::text(row->icon) });
	}

	EsInputConfigHost makeHost(Harness* harness)
	{
		return { harness, hostMappedAny, hostIsMappedTo, hostMapInput, hostUnmapInput, hostGetInput, hostClear };
	}

	struct Dialog
	{
		Harness harness;
		OldInputConfig::Config oldConfig;
		OldInputConfig::Dialog old;
		std::unique_ptr<EsInputConfig, decltype(&es_input_config_free)> now;
		EsInputConfigHost host;
		EsInputConfigList list;
		EsInputConfigTexts texts;
		EsInputConfigChanges changes;
		EsInputConfigCallbacks callbacks;

		Dialog(const OldInputConfig::Device& device, bool inverted, const std::string& okButton, bool reconfigureAll, const OldInputConfig::Config& seed)
		    : oldConfig(seed),
		      old(device, inverted, okButton, reconfigureAll, &oldConfig),
		      now(nullptr, es_input_config_free),
		      host(makeHost(&harness)),
		      list({ &harness, stopScrolling, moveCursor }),
		      texts({ nullptr, sayInputConfig }),
		      changes({ &harness, addChange }),
		      callbacks({ &host, &list, &texts, &changes })
		{
			harness.config = seed;
			harness.texts.assign(21, "");
			harness.colors.assign(21, 0);
			now.reset(es_input_config_new({ device.id, device.buttons, device.axes, device.hats }, inverted, Utils::RustText::view(okButton), reconfigureAll, &host));
			es_input_config_initial(now.get(), 0x112233FF, &texts, &changes);
		}

		void compareDisplay(const std::string& what)
		{
			check(harness.texts == old.texts, what + " texts");
			check(harness.colors == old.colors, what + " colors");
			check(harness.cursor == old.cursor, what + " cursor");
			const EsInputConfigStatus status = es_input_config_status(now.get());
			const OldInputConfig::Status expected = old.status();
			check(status.configuringRow == expected.configuringRow, what + " configuring row");
			check(status.configuringAll == expected.configuringAll, what + " configuring all");
			check(status.holdingInput == expected.holdingInput, what + " holding");
			check(status.heldTime == expected.heldTime, what + " held time");
			check(status.heldInputId == static_cast<size_t>(expected.heldInputId), what + " held row");
			check(status.allInputsCount == static_cast<size_t>(expected.allInputsCount), what + " all inputs");
			const OldInputConfig::Input held = fromRust(status.heldInput);
			check(held == expected.heldInput, what + " held input");
		}

		void compareConfig(const std::string& what)
		{
			check(harness.config.names.size() == oldConfig.names.size(), what + " config size");
			for (const auto& [name, input] : oldConfig.names)
			{
				auto found = harness.config.names.find(name);
				check(found != harness.config.names.end() && found->second == input, what + " config mapping " + name);
			}
		}

		void input(int row, bool fromTarget, const OldInputConfig::Input& input)
		{
			harness.stopCount = 0;
			const OldInputConfig::Outcome expected = old.input(row, fromTarget, input);
			const EsInputConfigInput ffiInput = toRust(input);
			const EsInputConfigInputResult actual = es_input_config_input(now.get(), static_cast<size_t>(row), fromTarget, &ffiInput, &callbacks);
			check(expected.handled == actual.handled, "handled");
			check(expected.stopScrolling == actual.stopScrolling, "stop scrolling");
			check(expected.moveGridCursor == actual.moveGridCursor, "move grid cursor");
			check((harness.stopCount != 0) == expected.stopScrolling, "stop scrolling callback");
			check(expected.hasAssigned == actual.hasAssigned, "has assigned");
			if (expected.hasAssigned)
			{
				check(static_cast<size_t>(expected.assignedRow) == actual.assignedRow, "assigned row");
				check(fromRust(actual.assignedInput) == expected.assignedInput, "assigned input");
			}
			compareDisplay("after input");
			compareConfig("after input");
		}

		void update(int delta, unsigned int themeColor)
		{
			const bool expected = old.update(delta, themeColor);
			const EsInputConfigUpdateResult actual = es_input_config_update(now.get(), delta, themeColor, &callbacks);
			check(expected == actual.moveGridCursor, "update grid cursor");
			compareDisplay("after update");
			compareConfig("after update");
		}

		void hotkey()
		{
			const bool expected = old.ok();
			const EsInputConfigOk actual = es_input_config_ok(now.get(), &host);
			check(expected == (actual == EsInputConfigOk::Save), "ok");
			if (below(2) == 0)
			{
				old.useSelectAsHotkey();
				es_input_config_use_select(now.get(), &host);
			}
			else
			{
				old.disableHotkey();
				es_input_config_disable_hotkey(now.get(), &host);
			}
			compareConfig("after hotkey");
		}
	};
}   // namespace

int main()
{
	// The table, the title and the rules of the skippable rows.
	for (int i = 0; i < 3000; ++i)
	{
		const OldInputConfig::Device device = { below(8) - 4, below(14), below(8), below(4) };
		const bool inverted = yes();
		const OldInputConfig::DeviceTitle title = OldInputConfig::deviceTitle(device.id);
		const EsInputConfigDeviceTitle rustTitle = es_input_config_device_title(device.id);
		check(static_cast<int>(rustTitle.kind) == title.kind && rustTitle.number == title.number, "device title");

		Harness harness;
		EsInputConfigHost host = makeHost(&harness);
		std::unique_ptr<EsInputConfig, decltype(&es_input_config_free)> state(es_input_config_new({ device.id, device.buttons, device.axes, device.hats }, inverted, Utils::RustText::view("a"), false, &host), es_input_config_free);
		RowSink sink;
		es_input_config_rows(state.get(), &sink, addRow);
		check(sink.rows == OldInputConfig::makeRows(device, inverted), "rows");
	}

	// The callback gives every text of a row: the dialog itself has no words.
	{
		Harness harness;
		EsInputConfigHost host = makeHost(&harness);
		std::unique_ptr<EsInputConfig, decltype(&es_input_config_free)> state(es_input_config_new({ 0, 10, 4, 0 }, false, Utils::RustText::view("a"), true, &host), es_input_config_free);
		const EsInputConfigList list = { &harness, stopScrolling, moveCursor };
		const EsInputConfigTexts texts = { nullptr, [](void*, EsInputConfigText text, int32_t seconds, const EsInputConfigInput*, void* out, EsAppend append) noexcept
			{
			    std::string words = "fr:";
			    switch (text)
			    {
			    case EsInputConfigText::Press:
				    words += "PRESS ANYTHING";
				    break;
			    case EsInputConfigText::NotDefined:
				    words += "-NOT DEFINED-";
				    break;
			    case EsInputConfigText::AlreadyTaken:
				    words += "ALREADY TAKEN";
				    break;
			    case EsInputConfigText::Assigned:
				    words += "ASSIGNED";
				    break;
			    case EsInputConfigText::HoldFor:
				    words += "HOLD FOR " + std::to_string(seconds) + "S TO SKIP";
				    break;
			    }
			    append(out, reinterpret_cast<const uint8_t*>(words.data()), words.size());
			} };
		const EsInputConfigChanges changes = { &harness, addChange };
		const EsInputConfigCallbacks callbacks = { &host, &list, &texts, &changes };
		harness.texts.assign(21, "");
		harness.colors.assign(21, 0);
		es_input_config_initial(state.get(), 0x112233FF, &texts, &changes);
		check(harness.texts[0] == "fr:PRESS ANYTHING", "localized initial");
		check(harness.texts[1] == "fr:-NOT DEFINED-", "localized other row");
		const EsInputConfigInput down = { 0, 1, 8, 1, false };
		const EsInputConfigInput up = { 0, 1, 8, 0, false };
		es_input_config_input(state.get(), 0, true, &down, &callbacks);
		es_input_config_input(state.get(), 0, true, &up, &callbacks);
		check(harness.texts[0] == "fr:ASSIGNED", "localized assignment");
		check(harness.colors[0] == 0x777777FF, "assignment color");
	}

	// A skippable row, the negative time of the old hold text, and the hotkey choice.
	{
		OldInputConfig::Config seed;
		seed.mapInput("a", OldInputConfig::Input(0, 1, 9, 1, true));
		seed.mapInput("x", OldInputConfig::Input(0, 1, 1, 1, true));
		const OldInputConfig::Device device = { 0, 10, 4, 0 };
		Dialog dialog(device, false, "a", false, seed);
		dialog.old.cursor = dialog.harness.cursor = 2;
		dialog.input(2, true, OldInputConfig::Input(0, 1, 9, 1, false));
		check(dialog.old.configuringRow && dialog.harness.texts[2] == "PRESS ANYTHING", "start a row");
		dialog.input(2, true, OldInputConfig::Input(0, 1, 9, 0, false));
		dialog.input(2, true, OldInputConfig::Input(0, 1, 1, 1, false));
		dialog.update(-2000, 0x112233FF);
		check(dialog.harness.texts[2] == "HOLD FOR 3S TO SKIP", "hold text");
		check(dialog.harness.colors[2] == 0x112233FF, "hold color");
		dialog.update(3000, 0x112233FF);
		check(dialog.harness.texts[2] == "-NOT DEFINED-", "skipped row");
		check(dialog.harness.config.names.count("x") == 0, "skipped mapping removed");
		dialog.hotkey();
		check(dialog.harness.config.names.count("hotkey") != 0, "hotkey assigned");
	}

	// Random sequences of the dialog.
	for (int i = 0; i < 4000; ++i)
	{
		static const char* const OK_BUTTONS[] = { "a", "b" };
		const OldInputConfig::Device device = { below(6) - 3, below(12), below(6), below(3) };
		const bool inverted = yes();
		const std::string okButton = OK_BUTTONS[below(2)];
		const bool reconfigureAll = yes();

		// Pre-existing mappings, made before the dialog exists.
		OldInputConfig::Config seed;
		static const char* const NAMES[] = { "a", "b", "x", "y", "start", "select", "up", "down", "left", "right", "pageup", "l2", "r2", "hotkey" };
		static const int TYPES[] = { 0, 1, 1, 3, 4 };
		for (int count = below(7); count > 0; --count)
			seed.mapInput(NAMES[below(std::size(NAMES))], OldInputConfig::Input(below(4) - 1, TYPES[below(std::size(TYPES))], below(8), below(3) - 1, yes()));
		if (below(2) == 0)
			seed.mapInput(okButton, OldInputConfig::Input(0, 1, below(6), 1, true));

		// Build the two dialogs with the same seed.
		Dialog dialog(device, inverted, okButton, reconfigureAll, seed);
		if (reconfigureAll)
			check(dialog.oldConfig.names.empty() && dialog.harness.config.names.empty(), "clear");
		dialog.compareDisplay("initial");
		dialog.compareConfig("initial");
		check(dialog.harness.texts[0] == (reconfigureAll ? "PRESS ANYTHING" : "-NOT DEFINED-"), "initial first row");

		for (int step = 0, steps = 1 + below(45); step < steps; ++step)
		{
			const int action = below(100);
			if (action < 52)
			{
				static const int DEVICES[] = { -3, -1, 0, 1 };
				static const int TYPES[] = { 0, 1, 1, 2, 3, 4, 5 };
				static const int IDS[] = { -1, 0, 1, 2, 3, 4 };
				static const int VALUES[] = { -1, 0, 1 };
				const OldInputConfig::Input input(DEVICES[below(std::size(DEVICES))], TYPES[below(std::size(TYPES))], IDS[below(std::size(IDS))], VALUES[below(std::size(VALUES))], yes());
				dialog.input(dialog.old.cursor, below(8) != 0, input);
			}
			else if (action < 78)
			{
				static const int DELTAS[] = { -2500, -1000, -500, -1, 0, 1, 16, 500, 999, 1000, 1500, 2500 };
				dialog.update(DELTAS[below(std::size(DELTAS))], 0x443322FF);
			}
			else if (action < 88)
			{
				// The cursor of the list moves by itself; both sides stay in step.
				if (dialog.old.cursor + 1 < 21 && below(2) == 0)
				{
					dialog.old.cursor++;
					dialog.harness.cursor++;
				}
				else if (dialog.old.cursor > 0)
				{
					dialog.old.cursor--;
					dialog.harness.cursor--;
				}
				check(dialog.old.cursor == dialog.harness.cursor, "cursor");
			}
			else
			{
				dialog.hotkey();
			}
			dialog.compareDisplay("step");
			dialog.compareConfig("step");
		}
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
