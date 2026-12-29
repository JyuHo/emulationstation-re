// Compares the detection of a controller in Rust with the C++ code it replaced
// (reference/OldDetectDevice.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldDetectDevice.h"

#include "es_rust_detect_device.h"
#include "utils/RustText.h"

#include <cstdio>
#include <memory>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	template <size_t N>
	const char* pick(const char* const (&values)[N])
	{
		return values[below(static_cast<int>(N))];
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what.c_str());
	}

	std::string translated(EsDetectText text, int count)
	{
		switch (text)
		{
		case EsDetectText::Welcome:
			return "<WELCOME>";
		case EsDetectText::ConfigureInput:
			return "<CONFIGURE INPUT>";
		case EsDetectText::NoGamepads:
			return "<NO GAMEPADS DETECTED>";
		case EsDetectText::GamepadCount:
			return "<" + std::to_string(count) + (count == 1 ? " GAMEPAD DETECTED>" : " GAMEPADS DETECTED>");
		case EsDetectText::HoldButton:
			return "<HOLD A BUTTON ON YOUR DEVICE TO CONFIGURE IT.>";
		case EsDetectText::PressEscape:
			return "<PRESS ESC TO CANCEL.>";
		case EsDetectText::PressEscapeOrHotkey:
			return "<PRESS ESC OR A HOTKEY TO CANCEL.>";
		}
		return "<?>";
	}

	void sayText(void*, EsDetectText text, int32_t count, void* out, EsAppend append) noexcept
	{
		const std::string words = translated(text, count);
		append(out, reinterpret_cast<const uint8_t*>(words.data()), words.size());
	}

	std::string rustText(EsDetectDevice* state, EsDetectPart part, int numGamepads)
	{
		const EsDetectTexts texts = { nullptr, sayText };
		std::string words;
		es_detect_device_text(state, part, numGamepads, &texts, &words, Utils::RustText::append);
		return words;
	}

	std::string oldText(const OldDetectDevice::Dialog& old, EsDetectPart part, int numGamepads)
	{
		switch (part)
		{
		case EsDetectPart::Title:
			return translated(old.firstRun ? EsDetectText::Welcome : EsDetectText::ConfigureInput, 0);
		case EsDetectPart::DeviceInfo:
			return numGamepads > 0 ? translated(EsDetectText::GamepadCount, numGamepads) : translated(EsDetectText::NoGamepads, 0);
		case EsDetectPart::HoldMessage:
			return translated(EsDetectText::HoldButton, 0);
		case EsDetectPart::CancelMessage:
			return translated(old.firstRun ? EsDetectText::PressEscape : EsDetectText::PressEscapeOrHotkey, 0);
		}
		return "";
	}

	void checkTexts(OldDetectDevice::Dialog& old, EsDetectDevice* now, int numGamepads)
	{
		for (const EsDetectPart part : { EsDetectPart::Title, EsDetectPart::DeviceInfo, EsDetectPart::HoldMessage, EsDetectPart::CancelMessage })
			check(rustText(now, part, numGamepads) == oldText(old, part, numGamepads), "text");
	}

	void checkResult(const OldDetectDevice::InputResult& expected, const EsDetectInputResult& actual)
	{
		check(expected.handled == actual.handled, "handled");
		check(expected.canceled == actual.canceled, "canceled");
		check(expected.textChanged == actual.textChanged, "text changed");
	}

	void checkUpdate(const OldDetectDevice::Update& expected, const EsDetectUpdate& actual)
	{
		check(expected.holding == actual.holding, "holding");
		check(expected.earlyDone == actual.earlyDone, "early done");
		check(expected.startConfig == actual.startConfig, "start config");
		check(expected.color == actual.color, "color");
		check(expected.config == actual.config, "config");
	}

	void oneText()
	{
		const bool firstRun = yes();
		const int count = below(40) - 5;
		OldDetectDevice::Dialog old(firstRun);
		std::unique_ptr<EsDetectDevice, decltype(&es_detect_device_free)> now(es_detect_device_new(firstRun), es_detect_device_free);
		checkTexts(old, now.get(), count);
	}

	void oneScenario()
	{
		static const char* const NAMES[] = { "", "Pad", "Xbox 360 Controller", "Manette é", "ÉCOLE", "8BitDo" };
		const bool firstRun = yes();
		OldDetectDevice::Dialog old(firstRun);
		std::unique_ptr<EsDetectDevice, decltype(&es_detect_device_free)> now(es_detect_device_new(firstRun), es_detect_device_free);
		const int gamepads = below(6) == 0 ? below(5) - 2 : below(8);
		checkTexts(old, now.get(), gamepads);

		for (int step = 0, steps = 1 + below(35); step < steps; ++step)
		{
			if (below(3) == 0)
			{
				static const int DELTAS[] = { -2500, -1000, -500, -1, 0, 1, 16, 333, 999, 1000, 1500, 2500 };
				const int delta = DELTAS[below(static_cast<int>(std::size(DELTAS)))];
				const bool configExists = yes();
				const int configured = below(4) == 0 ? 0 : 1 + below(6);
				const OldDetectDevice::Update expected = old.update(delta, configExists, configured);
				const EsDetectUpdate actual = es_detect_device_update(now.get(), delta, configExists, configured);
				checkUpdate(expected, actual);
				if (expected.earlyDone || expected.startConfig)
					break;
			}
			else
			{
				static const int DEVICES[] = { OldDetectDevice::DEVICE_MOUSE, OldDetectDevice::DEVICE_KEYBOARD, 0, 1, 2 };
				static const int TYPES[] = { 0, 1, 2, 3, 4, 5 };
				static const int IDS[] = { -1, 0, 1, 2, 3, 27 };
				static const int VALUES[] = { -1, 0, 1, 2 };
				const uint64_t config = 1 + below(4);
				const std::string name = pick(NAMES);
				const OldDetectDevice::Input input = { DEVICES[below(std::size(DEVICES))], TYPES[below(std::size(TYPES))], IDS[below(std::size(IDS))], VALUES[below(std::size(VALUES))] };
				const bool isHotkey = yes();
				const OldDetectDevice::InputResult expected = old.input(config, name, input, isHotkey);
				const EsDetectInput ffiInput = { input.device, input.type, input.id, input.value, isHotkey };
				std::string heldText;
				const EsDetectInputResult actual = es_detect_device_input(now.get(), config, Utils::RustText::view(name), ffiInput, &heldText, Utils::RustText::append);
				checkResult(expected, actual);
				if (actual.textChanged)
					check(heldText == old.heldText, "held text");
				check(es_detect_device_is_holding(now.get()) == old.holding, "is holding");
				if (expected.canceled)
					break;
			}
		}
	}
}   // namespace

int main()
{
	// The number of gamepads and the messages of the first run and of later runs.
	{
		OldDetectDevice::Dialog old(false);
		std::unique_ptr<EsDetectDevice, decltype(&es_detect_device_free)> now(es_detect_device_new(false), es_detect_device_free);
		for (int count = -5; count <= 30; ++count)
			checkTexts(old, now.get(), count);
		OldDetectDevice::Dialog first(true);
		std::unique_ptr<EsDetectDevice, decltype(&es_detect_device_free)> nowFirst(es_detect_device_new(true), es_detect_device_free);
		for (int count = -5; count <= 30; ++count)
			checkTexts(first, nowFirst.get(), count);
	}

	for (int i = 0; i < 5000; ++i)
	{
		oneText();
		oneScenario();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
