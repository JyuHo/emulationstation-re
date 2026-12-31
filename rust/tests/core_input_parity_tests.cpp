// Compares the input, binding, motion and power rules moved to Rust (es_rust_core_input.h,
// core_input.rs, core_motion.rs and bindings.rs) with the C++ code they replaced before commit 376d38c53.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "es_rust_core_input.h"

#include "utils/RustText.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261231);   // always the same data, so a failure can be reproduced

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
		if (!same && ++failures <= 20)
			printf("FAILED %s\n", what.c_str());
	}

	template <typename T>
	T one(const std::vector<T>& list)
	{
		return list[below(static_cast<int>(list.size()))];
	}

	bool sameFloat(float a, float b)
	{
		if (std::isnan(a) || std::isnan(b))
			return std::isnan(a) && std::isnan(b);
		return std::memcmp(&a, &b, sizeof(float)) == 0;
	}

	bool sameVec(const EsMotionVec3& a, const EsMotionVec3& b)
	{
		return sameFloat(a.x, b.x) && sameFloat(a.y, b.y) && sameFloat(a.z, b.z);
	}

	bool sameSample(const EsMotionSample& a, const EsMotionSample& b)
	{
		return sameVec(a.gyro, b.gyro) && sameVec(a.accel, b.accel);
	}

	// ---------------------------------------------------------------------------------------------------
	// Old InputConfig.cpp / InputConfig.h / InputManager* code
	// ---------------------------------------------------------------------------------------------------

	constexpr int DEVICE_KEYBOARD = -1;
	constexpr int DEVICE_CEC = -2;
	constexpr int DEVICE_MOUSE = -3;
	constexpr int DEVICE_GUN = -4;

	constexpr int TYPE_AXIS = 0;
	constexpr int TYPE_BUTTON = 1;
	constexpr int TYPE_HAT = 2;
	constexpr int TYPE_KEY = 3;
	constexpr int TYPE_CEC_BUTTON = 4;
	constexpr int TYPE_COUNT = 5;

	constexpr int SDLK_RETURN_VALUE = 13;
	constexpr int SDLK_KP_ENTER_VALUE = 1073741912;

	struct OldInput
	{
		int device = DEVICE_KEYBOARD;
		int type = TYPE_COUNT;
		int id = -1;
		int value = -999;
		bool configured = false;

		OldInput() = default;
		OldInput(int device_, int type_, int id_, int value_, bool configured_)
		    : device(device_), type(type_), id(id_), value(value_), configured(configured_)
		{
		}

		// Input::getHatDir of InputConfig.h
		std::string getHatDir(int val) const
		{
			if (val & 0x01)
				return "up";
			else if (val & 0x04)
				return "down";
			else if (val & 0x08)
				return "left";
			else if (val & 0x02)
				return "right";
			return "neutral?";
		}

		// Input::string of InputConfig.h; the SDL key name and the CEC name are supplied by the host.
		std::string string(const std::string& keyName, const std::string& cecName) const
		{
			std::stringstream stream;
			switch (type)
			{
			case TYPE_BUTTON:
				stream << "Button " << id;
				break;
			case TYPE_AXIS:
				stream << "Axis " << id << (value > 0 ? "+" : "-");
				break;
			case TYPE_HAT:
				stream << "Hat " << id << " " << getHatDir(value);
				break;
			case TYPE_KEY:
				stream << "Key " << keyName;
				break;
			case TYPE_CEC_BUTTON:
				stream << "CEC-Button " << cecName;
				break;
			default:
				stream << "Input to string error";
				break;
			}
			return stream.str();
		}
	};

	EsCoreInputValue toRustInput(const OldInput& input)
	{
		return { input.device, input.type, input.id, input.value, input.configured };
	}

	bool sameInput(const EsCoreInputValue& rust, const OldInput& old)
	{
		return rust.device == old.device && rust.kind == old.type && rust.id == old.id &&
		    rust.value == old.value && rust.configured == old.configured;
	}

	// static bool isSameInput of InputConfig.cpp, itself calling es_input_is
	bool oldIsSameInput(const OldInput& mapped, const OldInput& used)
	{
		const EsInput first = { mapped.type, mapped.id, mapped.value };
		const EsInput second = { used.type, used.id, used.value };
		return mapped.configured && es_input_is(&first, &second);
	}

	struct OldInputConfig
	{
		std::map<std::string, OldInput> mNameMap;

		// InputConfig.cpp toLower; the C locale leaves the bytes above 127 untouched as Rust does.
		static std::string toLower(std::string str)
		{
			for (char& letter : str)
				letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
			return str;
		}

		void clear()
		{
			mNameMap.clear();
		}

		bool isConfigured() const
		{
			return mNameMap.size() > 0;
		}

		void mapInput(const std::string& name, OldInput input)
		{
			mNameMap[toLower(name)] = input;
		}

		void unmapInput(const std::string& name)
		{
			auto it = mNameMap.find(toLower(name));
			if (it != mNameMap.cend())
				mNameMap.erase(it);
		}

		bool getInputByName(const std::string& name, OldInput* result) const
		{
			auto it = mNameMap.find(toLower(name));
			if (it == mNameMap.cend())
				return false;
			*result = it->second;
			return true;
		}

		bool isMappedTo(const std::string& name, OldInput input, bool reversedAxis = false) const
		{
			OldInput comp;
			if (!getInputByName(name, &comp))
				return false;

			if (reversedAxis)
			{
				// The old *= -1 overflowed for INT_MIN; Rust uses wrapping_neg.
				const int32_t value = comp.value;
				comp.value = value == std::numeric_limits<int32_t>::min() ? value : -value;
			}

			return oldIsSameInput(comp, input);
		}

		bool isMappedLike(const std::string& name, OldInput input) const
		{
			if (isMappedTo(name, input))
				return true;

			// The left stick does the same as the directions of the pad
			bool isReversed = false;
			const EsText stick = es_input_stick(view(name), &isReversed);
			return stick.length > 0 && isMappedTo(text(stick), input, isReversed);
		}

		std::vector<std::string> getMappedTo(OldInput input) const
		{
			std::vector<std::string> maps;
			for (const auto& [name, mapped] : mNameMap)
				if (mapped.device == input.device && oldIsSameInput(mapped, input))
					maps.push_back(name);
			return maps;
		}
	};

	struct Entry
	{
		std::string name;
		EsCoreInputValue value;
	};

	void collectEntry(void* out, EsText name, const EsCoreInputValue* value)
	{
		static_cast<std::vector<Entry>*>(out)->push_back({ text(name), *value });
	}

	std::vector<Entry> collectEntries(const EsCoreInputConfig* config)
	{
		std::vector<Entry> entries;
		es_core_input_config_each(config, &entries, collectEntry);
		return entries;
	}

	std::vector<std::string> rustMappedTo(const EsCoreInputConfig* config, const OldInput& input)
	{
		std::vector<std::string> names;
		const EsCoreInputValue value = toRustInput(input);
		es_core_input_config_mapped_to(config, &value, &names, Utils::RustText::addItem);
		return names;
	}

	std::string oldPadLeft(const std::string& data, size_t totalWidth, char padding)
	{
		if (data.length() >= totalWidth)
			return data;
		std::string ret = data;
		ret.insert(0, totalWidth - ret.length(), padding);
		return ret;
	}

	std::string oldFallbackDevicePath(int index, const std::string& guid)
	{
		return oldPadLeft(std::to_string(index), 4, '0') + "@" + guid;
	}

	std::string oldAxisInitialKey(int axis, const std::string& guid)
	{
		return std::to_string(axis) + "@" + guid;
	}

	// Utils::String::compareIgnoreCase at 376d38c53^ already called es_text_compare_ignore_case.
	int oldCompareIgnoreCase(const std::string& a, const std::string& b)
	{
		return es_text_compare_ignore_case(view(a), view(b));
	}

	bool oldBatteryTargetMatches(const std::string& configPath, const std::string& configGuid,
	    const std::string& device, const std::string& devicePath)
	{
		if (!devicePath.empty())
			return oldCompareIgnoreCase(configPath, devicePath) == 0;
		return oldCompareIgnoreCase(configGuid, device) == 0;
	}

	std::vector<uint8_t> oldConfigLoadSteps(int deviceId)
	{
		// InputManager::loadInputConfig: exact, shared exact, keyboard defaults, Batocera for pads,
		// approximate, shared approximate.
		std::vector<uint8_t> steps = { 0, 1 };
		if (deviceId == DEVICE_KEYBOARD)
			steps.push_back(2);
		if (deviceId >= 0)   // tryLoadBatoceraInputConfig returns false for deviceId < 0
			steps.push_back(3);
		steps.push_back(4);
		steps.push_back(5);
		return steps;
	}

	struct KeyboardHostContext
	{
		const OldInputConfig* config = nullptr;
		int written = 0;
		int usedCalls = 0;
		int scancodeCalls = 0;

		bool isUsed(int key)
		{
			usedCalls++;
			if (config == nullptr)
				return false;
			const OldInput probe(DEVICE_KEYBOARD, TYPE_KEY, key, 1, true);
			return !config->getMappedTo(probe).empty();
		}

		int applyScancode()
		{
			scancodeCalls++;
			return written;
		}
	};

	bool callbackIsUsed(void* context, int32_t key)
	{
		return static_cast<KeyboardHostContext*>(context)->isUsed(key);
	}

	int32_t callbackKeyFromScancode(void* context)
	{
		return static_cast<KeyboardHostContext*>(context)->applyScancode();
	}

	// keyboardKeyId of InputManagerEvents.cpp
	int oldKeyboardKeyId(const OldInputConfig* config, int key, bool isKeypadEnter, KeyboardHostContext& host)
	{
		if (config == nullptr)
			return key;
		if (host.isUsed(key))
			return key;
		if (isKeypadEnter)
			return SDLK_RETURN_VALUE;

		const int written = host.applyScancode();
		return host.isUsed(written) ? written : key;
	}

	// Output of InputConfig::AssignActionButtons and buttonSign under both INVERTEDINPUTCONFIG branches.
	char oldActionChar(bool invertButtons, bool invertedBuild, bool ok)
	{
		if (invertedBuild)
			return (invertButtons == ok) ? 'b' : 'a';
		return (invertButtons == ok) ? 'a' : 'b';
	}

	bool oldButtonIsASouth(bool invertButtons, bool invertedBuild)
	{
		if (invertedBuild)
			return !invertButtons;
		return false;
	}

	struct GunMapping
	{
		const char* name;
		int code;
	};

	// The hardcoded mappings of InputManager::loadDefaultGunConfig (HAVE_UDEV branch).
	const GunMapping OLD_GUN_MAPPINGS[] = {
		{ "up", 0x105 },       // BTN_5
		{ "down", 0x106 },     // BTN_6
		{ "left", 0x107 },     // BTN_7
		{ "right", 0x108 },    // BTN_8
		{ "start", 0x112 },    // BTN_MIDDLE
		{ "select", 0x101 },   // BTN_1
	};

	// ---------------------------------------------------------------------------------------------------
	// Old MultiStateInput.cpp and CECInput.cpp tables (with libcec, the branch the Rust tables mirror)
	// ---------------------------------------------------------------------------------------------------

	std::string oldMultiStateButtonName(const std::string& name, const std::string& ok, const std::string& back)
	{
		if (name == "OK")
			return ok;
		if (name == "BACK")
			return back;
		return name;
	}

	struct CecEntry
	{
		uint32_t code;
		const char* name;
	};

	const CecEntry OLD_CEC_ALERTS[] = {
		{ 0x00, "Service-Device" },
		{ 0x01, "Connection-Lost" },
		{ 0x02, "Permission-Error" },
		{ 0x03, "Port-Busy" },
		{ 0x04, "Physical-Address-Error" },
		{ 0x05, "TV-Poll-Failed" },
	};

	const CecEntry OLD_CEC_OPCODES[] = {
		{ 0x00, "Feature-Abort" },
		{ 0x04, "Image-View-On" },
		{ 0x05, "Tuner-Step-Increment" },
		{ 0x06, "Tuner-Step-Decrement" },
		{ 0x07, "Tuner-Device-Status" },
		{ 0x08, "Give-Tuner-Device-Status" },
		{ 0x09, "Record-On" },
		{ 0x0A, "Record-Status" },
		{ 0x0B, "Record-Off" },
		{ 0x0D, "Text-View-On" },
		{ 0x0F, "Record-TV-Screen" },
		{ 0x1A, "Give-Deck-Status" },
		{ 0x1B, "Deck-Status" },
		{ 0x32, "Set-Menu-Language" },
		{ 0x33, "Clear-Analogue-Timer" },
		{ 0x34, "Set-Analogue-Timer" },
		{ 0x35, "Timer-Status" },
		{ 0x36, "Standby" },
		{ 0x41, "Play" },
		{ 0x42, "Deck-Control" },
		{ 0x43, "Timer-Cleared-Status" },
		{ 0x44, "User-Control-Pressed" },
		{ 0x45, "User-Control-Release" },
		{ 0x46, "Give-OSD-Name" },
		{ 0x47, "Set-OSD-Name" },
		{ 0x64, "Set-OSD-String" },
		{ 0x67, "Set-Timer-Program-Title" },
		{ 0x70, "System-Audio-Mode-Request" },
		{ 0x71, "Give-Audio-Status" },
		{ 0x72, "Set-System-Audio-Mode" },
		{ 0x7A, "Report-Audio-Status" },
		{ 0x7D, "Give-System-Audio-Mode-Status" },
		{ 0x7E, "System-Audio-Mode-Status" },
		{ 0x80, "Routing-Change" },
		{ 0x81, "Routing-Information" },
		{ 0x82, "Active-Source" },
		{ 0x83, "Give-Physical-Address" },
		{ 0x84, "Report-Physical-Address" },
		{ 0x85, "Request-Active-Source" },
		{ 0x86, "Set-Stream-Path" },
		{ 0x87, "Device-Vendor-ID" },
		{ 0x89, "Vendor-Command" },
		{ 0x8A, "Vendor-Remote-Button-Down" },
		{ 0x8B, "Vendor-Remote-Button-Up" },
		{ 0x8C, "Give-Device-Vendor-ID" },
		{ 0x8D, "Menu-Request" },
		{ 0x8E, "Menu-Status" },
		{ 0x8F, "Give-Device-Power-Status" },
		{ 0x90, "Report-Power-Status" },
		{ 0x91, "Get-Menu-Language" },
		{ 0x92, "Select-Analogue-Service" },
		{ 0x93, "Select-Digital-Service" },
		{ 0x97, "Set-Digital-Timer" },
		{ 0x99, "Clear-Digital-Timer" },
		{ 0x9A, "Set-Audio-Rate" },
		{ 0x9D, "Inactive-Source" },
		{ 0x9E, "CEC-Version" },
		{ 0x9F, "Get-CEC-Version" },
		{ 0xA0, "Vendor-Command-With-ID" },
		{ 0xA1, "Clear-External-Timer" },
		{ 0xA2, "Set-External-Timer" },
		{ 0xC0, "Start-Arc" },
		{ 0xC1, "Report-Arc-Started" },
		{ 0xC2, "Report-Arc-Ended" },
		{ 0xC3, "Request-Arc-Start" },
		{ 0xC4, "Request-Arc-End" },
		{ 0xC5, "End-Arc" },
		{ 0xF8, "CDC" },
		{ 0xFD, "None" },
		{ 0xFF, "Abort" },
	};

	const CecEntry OLD_CEC_KEYS[] = {
		{ 0x00, "Select" },
		{ 0x01, "Up" },
		{ 0x02, "Down" },
		{ 0x03, "Left" },
		{ 0x04, "Right" },
		{ 0x05, "Right-Up" },
		{ 0x06, "Right-Down" },
		{ 0x07, "Left-Up" },
		{ 0x08, "Left-Down" },
		{ 0x09, "Root-Menu" },
		{ 0x0A, "Setup-Menu" },
		{ 0x0B, "Contents-Menu" },
		{ 0x0C, "Favorite-Menu" },
		{ 0x0D, "Exit" },
		{ 0x10, "Top-Menu" },
		{ 0x11, "DVD-Menu" },
		{ 0x1D, "Number-Entry-Mode" },
		{ 0x1E, "Number11" },
		{ 0x1F, "Number12" },
		{ 0x20, "Number0" },
		{ 0x21, "Number1" },
		{ 0x22, "Number2" },
		{ 0x23, "Number3" },
		{ 0x24, "Number4" },
		{ 0x25, "Number5" },
		{ 0x26, "Number6" },
		{ 0x27, "Number7" },
		{ 0x28, "Number8" },
		{ 0x29, "Number9" },
		{ 0x2A, "Dot" },
		{ 0x2B, "Enter" },
		{ 0x2C, "Clear" },
		{ 0x2F, "Next-Favorite" },
		{ 0x30, "Channel-Up" },
		{ 0x31, "Channel-Down" },
		{ 0x32, "Previous-Channel" },
		{ 0x33, "Sound-Select" },
		{ 0x34, "Input-Select" },
		{ 0x35, "Display-Information" },
		{ 0x36, "Help" },
		{ 0x37, "Page-Up" },
		{ 0x38, "Page-Down" },
		{ 0x40, "Power" },
		{ 0x41, "Volume-Up" },
		{ 0x42, "Volume-Down" },
		{ 0x43, "Mute" },
		{ 0x44, "Play" },
		{ 0x45, "Stop" },
		{ 0x46, "Pause" },
		{ 0x47, "Record" },
		{ 0x48, "Rewind" },
		{ 0x49, "Fast-Forward" },
		{ 0x4A, "Eject" },
		{ 0x4B, "Forward" },
		{ 0x4C, "Backward" },
		{ 0x4D, "Stop-Record" },
		{ 0x4E, "Pause-Record" },
		{ 0x50, "Angle" },
		{ 0x51, "Sub-Picture" },
		{ 0x52, "Video-On-Demand" },
		{ 0x53, "Electronic-Program-Guide" },
		{ 0x54, "Timer-Programming" },
		{ 0x55, "Initial-Configuration" },
		{ 0x56, "Select-Broadcast-Type" },
		{ 0x57, "Select-Sound-Presentation" },
		{ 0x60, "Play-Function" },
		{ 0x61, "Pause-Play-Function" },
		{ 0x62, "Record-Function" },
		{ 0x63, "Pause-Record-Function" },
		{ 0x64, "Stop-Function" },
		{ 0x65, "Mute-Function" },
		{ 0x66, "Restore-Volume-Function" },
		{ 0x67, "Tune-Function" },
		{ 0x68, "Select-Media-Function" },
		{ 0x69, "Select-AV-Input-Function" },
		{ 0x6A, "Select-Audio-Input-Function" },
		{ 0x6B, "Power-Toggle-Function" },
		{ 0x6C, "Power-Off-Function" },
		{ 0x6D, "Power-On-Function" },
		{ 0x71, "F1-Blue" },
		{ 0x72, "F2-Red" },
		{ 0x73, "F3-Green" },
		{ 0x74, "F4-Yellow" },
		{ 0x75, "F5" },
		{ 0x76, "Data" },
		{ 0x91, "AN-Return" },
		{ 0x96, "AN-Channels-List" },
	};

	const std::unordered_map<uint32_t, const char*>& cecAlerts()
	{
		static const std::unordered_map<uint32_t, const char*> alerts = []
		{
			std::unordered_map<uint32_t, const char*> table;
			for (const CecEntry& entry : OLD_CEC_ALERTS)
				table.emplace(entry.code, entry.name);
			return table;
		}();
		return alerts;
	}

	const std::unordered_map<uint32_t, const char*>& cecOpcodes()
	{
		static const std::unordered_map<uint32_t, const char*> opcodes = []
		{
			std::unordered_map<uint32_t, const char*> table;
			for (const CecEntry& entry : OLD_CEC_OPCODES)
				table.emplace(entry.code, entry.name);
			return table;
		}();
		return opcodes;
	}

	const std::unordered_map<uint32_t, const char*>& cecKeys()
	{
		static const std::unordered_map<uint32_t, const char*> keys = []
		{
			std::unordered_map<uint32_t, const char*> table;
			for (const CecEntry& entry : OLD_CEC_KEYS)
				table.emplace(entry.code, entry.name);
			return table;
		}();
		return keys;
	}

	std::string oldCecString(const std::unordered_map<uint32_t, const char*>& table, uint32_t code)
	{
		auto it = table.find(code);
		return it == table.cend() ? "Unknown" : it->second;
	}

	// ---------------------------------------------------------------------------------------------------
	// Old BindingManager.cpp BindableProperty, GridTemplateBinding::getProperty, updateProperty
	// ---------------------------------------------------------------------------------------------------

	enum OldBindableType
	{
		BINDABLE_STRING = 0,
		BINDABLE_PATH = 1,
		BINDABLE_INT = 2,
		BINDABLE_FLOAT = 3,
		BINDABLE_BOOL = 4,
		BINDABLE_BINDABLE = 5,
		BINDABLE_NULL = 6,
	};

	struct OldBindable
	{
		uint8_t kind = BINDABLE_NULL;
		std::string text;
		int32_t integer = 0;
		double number = 0.0;
		bool boolean = false;
	};

	EsCoreBindableValue toRustBindable(const OldBindable& value)
	{
		return { value.kind, view(value.text), value.integer, value.number, value.boolean };
	}

	bool oldIsString(const OldBindable& value)
	{
		return value.kind == BINDABLE_STRING || value.kind == BINDABLE_PATH;
	}

	std::string oldBindableText(const OldBindable& value)
	{
		switch (value.kind)
		{
		case BINDABLE_STRING:
		case BINDABLE_PATH:
			return value.text;
		case BINDABLE_INT:
			return std::to_string(value.integer);
		case BINDABLE_BOOL:
			return value.boolean ? "true" : "false";
		case BINDABLE_FLOAT:
			return std::to_string(value.number);
		default:
			return "";
		}
	}

	bool oldBindableBoolean(const OldBindable& value)
	{
		switch (value.kind)
		{
		case BINDABLE_STRING:
		case BINDABLE_PATH:
		{
			// Utils::String::toBoolean of BindingManager.cpp: only the first char
			const char first = value.text.empty() ? '\0' : value.text[0];
			return first == '1' || first == 't' || first == 'T' || first == 'y' || first == 'Y';
		}
		case BINDABLE_INT:
			return value.integer != 0;
		case BINDABLE_BOOL:
			return value.boolean;
		case BINDABLE_FLOAT:
			return value.number != 0.0;
		default:
			return false;
		}
	}

	int oldBindableInteger(const OldBindable& value)
	{
		switch (value.kind)
		{
		case BINDABLE_STRING:
		case BINDABLE_PATH:
			return es_text_to_integer(view(value.text));
		case BINDABLE_INT:
			return value.integer;
		case BINDABLE_BOOL:
			return value.boolean ? 1 : 0;
		case BINDABLE_FLOAT:
			return static_cast<int>(value.number);
		default:
			return 0;
		}
	}

	int oldBindableFloat(const OldBindable& value)
	{
		switch (value.kind)
		{
		case BINDABLE_STRING:
		case BINDABLE_PATH:
			// Utils::String::toFloat returned a float which the old int return truncated.
			return static_cast<int>(es_text_to_float(view(value.text)));
		case BINDABLE_INT:
			return static_cast<int>(static_cast<float>(value.integer));
		case BINDABLE_BOOL:
			return value.boolean ? 1 : 0;
		case BINDABLE_FLOAT:
			return static_cast<int>(value.number);
		default:
			return 0;
		}
	}

	// Old C++ conversions to int were undefined outside the range of int; only compare where they were defined.
	bool oldFloatConversionDefined(const OldBindable& value)
	{
		switch (value.kind)
		{
		case BINDABLE_STRING:
		case BINDABLE_PATH:
		{
			const float number = es_text_to_float(view(value.text));
			return std::isfinite(number) && number >= -2147483648.0f && number <= 2147483520.0f;
		}
		case BINDABLE_INT:
		{
			const float number = static_cast<float>(value.integer);
			return number >= -2147483648.0f && number <= 2147483520.0f;
		}
		case BINDABLE_FLOAT:
			return std::isfinite(value.number) && value.number >= -2147483000.0 && value.number <= 2147483000.0;
		default:
			return true;
		}
	}

	bool oldIntegerConversionDefined(const OldBindable& value)
	{
		// toInteger on a text or an int is always defined; only the float-to-int cast is undefined out of range.
		if (value.kind == BINDABLE_FLOAT)
			return std::isfinite(value.number) && value.number >= -2147483000.0 && value.number <= 2147483000.0;
		return true;
	}

	// ---------------------------------------------------------------------------------------------------
	// Old ControllerMotion.cpp
	// ---------------------------------------------------------------------------------------------------

	bool oldSampleValid(const EsMotionSample& sample)
	{
		const bool finite = std::isfinite(sample.gyro.x) && std::isfinite(sample.gyro.y) && std::isfinite(sample.gyro.z) &&
		    std::isfinite(sample.accel.x) && std::isfinite(sample.accel.y) && std::isfinite(sample.accel.z);
		if (!finite)
			return false;

		const float gravity = std::sqrt(sample.accel.x * sample.accel.x + sample.accel.y * sample.accel.y + sample.accel.z * sample.accel.z);
		return gravity >= 1.0f && gravity <= 30.0f;
	}

	struct OldMotionState
	{
		uint8_t stage = 0;   // MotionCalibrationStage: 0 idle, 1 running, 2 done, 3 unstable, 4 failed
		int32_t deviceId = 0;
		int32_t samples = 0;
		int32_t target = 0;
		EsMotionCollector* collector = nullptr;

		~OldMotionState()
		{
			cancelCollector();
		}

		void cancelCollector()
		{
			if (collector != nullptr)
			{
				es_motion_collector_free(collector);
				collector = nullptr;
			}
		}

		void rebuild()
		{
			const bool wasCalibrating = collector != nullptr && stage == 1;
			cancelCollector();
			if (wasCalibrating)
			{
				stage = 4;
				samples = 0;
			}
		}

		void start(int device)
		{
			cancelCollector();
			collector = es_motion_collector_new(90);
			deviceId = device;
			samples = 0;
			target = 90;
			stage = 1;
		}

		void cancel()
		{
			const bool wasRunning = stage == 1;
			cancelCollector();
			if (wasRunning)
			{
				stage = 0;
				deviceId = 0;
				samples = 0;
				target = 0;
			}
		}

		void dropCollectorFor(int device)
		{
			if (deviceId == device && stage == 1)
				cancelCollector();
		}

		void clearStatus(int device)
		{
			if (deviceId == device)
			{
				stage = 0;
				deviceId = 0;
				samples = 0;
				target = 0;
			}
		}

		// ControllerMotion::update plus finishCalibration; saveSucceeds is the result of es_motion_save.
		bool update(int device, const EsMotionSample& sample, bool saveSucceeds, uint8_t& result, EsMotionCalibration& calibration)
		{
			if (collector == nullptr || device != deviceId)
				return false;

			if (es_motion_collector_add(collector, &sample))
			{
				const int count = es_motion_collector_count(collector);
				const int collectorTarget = es_motion_collector_target(collector);
				const EsMotionCollectorResult collectorResult = es_motion_collector_finish(collector, &calibration);
				cancelCollector();

				samples = count;
				target = collectorTarget;
				result = static_cast<uint8_t>(collectorResult);
				if (collectorResult != EsMotionCollectorResult::Done)
				{
					stage = collectorResult == EsMotionCollectorResult::Unstable ? 3 : 4;
					return true;
				}

				stage = saveSucceeds ? 2 : 4;
				return true;
			}

			samples = es_motion_collector_count(collector);
			return false;
		}
	};

	struct MotionHarness
	{
		EsCoreMotionState* state = es_core_motion_new();

		~MotionHarness()
		{
			es_core_motion_free(state);
		}
	};

	bool sameStatus(const MotionHarness& harness, const OldMotionState& old, const std::string& what)
	{
		uint8_t stage = 0xEE;
		int32_t device = 0x11111111;
		int32_t samples = 0x22222222;
		int32_t target = 0x33333333;
		es_core_motion_status(harness.state, &stage, &device, &samples, &target);
		const bool same = stage == old.stage && device == old.deviceId && samples == old.samples && target == old.target;
		if (!same)
			check(false, what + " status: now " + std::to_string(stage) + "/" + std::to_string(device) + "/" + std::to_string(samples) + "/" + std::to_string(target) + " old " + std::to_string(old.stage) + "/" + std::to_string(old.deviceId) + "/" + std::to_string(old.samples) + "/" + std::to_string(old.target));
		return same;
	}

	EsMotionSample makeSample(int pattern, int call)
	{
		EsMotionSample sample{};
		switch (pattern)
		{
		case 0:   // still
			sample.gyro = { 0.1f, -0.05f, 0.02f };
			sample.accel = { 0.0f, 9.80665f, 0.0f };
			break;
		case 1:   // unstable alternating gravity
			sample.gyro = { 0.0f, 0.0f, 0.0f };
			sample.accel = { 0.0f, (call % 2 == 0) ? 9.8f : 12.5f, 0.0f };
			break;
		case 2:   // opposite directions: no usable mean acceleration
			sample.gyro = { 0.0f, 0.0f, 0.0f };
			sample.accel = { 0.0f, call < 45 ? 9.8f : -9.8f, 0.0f };
			break;
		case 3:   // invalid readings mixed with valid ones
			sample.gyro = { 0.0f, 0.0f, 0.0f };
			if (call % 3 == 0)
				sample.accel = { 0.0f, std::numeric_limits<float>::quiet_NaN(), 0.0f };
			else if (call % 3 == 1)
				sample.accel = { 0.0f, 0.0f, 0.0f };
			else
				sample.accel = { 0.0f, 9.8f, 0.0f };
			break;
		default:   // valid readings with a little jitter
			sample.gyro = { 0.001f * (call % 5), -0.002f * (call % 3), 0.003f };
			sample.accel = { 0.001f * (call % 3), 9.80665f + 0.002f * (call % 4), -0.001f * (call % 2) };
			break;
		}
		return sample;
	}

	// ---------------------------------------------------------------------------------------------------
	// Old GunManagerInput.cpp
	// ---------------------------------------------------------------------------------------------------

	struct OldGunKey
	{
		uint8_t action = 0;
		bool pressed = false;
	};

	enum
	{
		GUN_NONE = 0,
		GUN_CALIBRATION_START = 1,
		GUN_CALIBRATION_STOP = 2,
		GUN_LEFT = 3,
		GUN_RIGHT = 4,
		GUN_MIDDLE = 5,
		GUN_SELECT = 6,
		GUN_UP = 7,
		GUN_DOWN = 8,
		GUN_LEFT_PAD = 9,
		GUN_RIGHT_PAD = 10,
	};

	constexpr int OLD_KEY_CONFIG = 171;
	constexpr int OLD_BTN_1 = 0x101;
	constexpr int OLD_BTN_5 = 0x105;
	constexpr int OLD_BTN_6 = 0x106;
	constexpr int OLD_BTN_7 = 0x107;
	constexpr int OLD_BTN_8 = 0x108;
	constexpr int OLD_BTN_LEFT = 0x110;
	constexpr int OLD_BTN_RIGHT = 0x111;
	constexpr int OLD_BTN_MIDDLE = 0x112;

	OldGunKey oldGunKeyAction(int code, int value)
	{
		switch (code)
		{
		case OLD_KEY_CONFIG:
			return { static_cast<uint8_t>(value == 1 ? GUN_CALIBRATION_START : GUN_CALIBRATION_STOP), false };
		case OLD_BTN_LEFT:
			return { GUN_LEFT, value != 0 };
		case OLD_BTN_RIGHT:
			return { GUN_RIGHT, value != 0 };
		case OLD_BTN_MIDDLE:
			return { GUN_MIDDLE, value != 0 };
		case OLD_BTN_1:
			return { GUN_SELECT, value != 0 };
		case OLD_BTN_5:
			return { GUN_UP, value != 0 };
		case OLD_BTN_6:
			return { GUN_DOWN, value != 0 };
		case OLD_BTN_7:
			return { GUN_LEFT_PAD, value != 0 };
		case OLD_BTN_8:
			return { GUN_RIGHT_PAD, value != 0 };
		default:
			return { GUN_NONE, false };
		}
	}

	std::vector<EsCoreGunButtonEvent> oldGunButtonEvents(const EsCoreGunButtons& before, const EsCoreGunButtons& now)
	{
		std::vector<EsCoreGunButtonEvent> events;
		const struct
		{
			bool before;
			bool after;
			int code;
		} pairs[] = {
			{ before.up, now.up, OLD_BTN_5 },
			{ before.down, now.down, OLD_BTN_6 },
			{ before.left, now.left, OLD_BTN_7 },
			{ before.right, now.right, OLD_BTN_8 },
			{ before.start, now.start, OLD_BTN_MIDDLE },
			{ before.select, now.select, OLD_BTN_1 },
		};
		for (const auto& pair : pairs)
			if (pair.before != pair.after)
				events.push_back({ pair.code, pair.after });
		return events;
	}

	float oldNormalizedPosition(int value, int minimum, int maximum)
	{
		// Old C++ subtracted ints directly; INT_MIN - INT_MAX was undefined. The Rust code wraps, as x86 did in practice.
		const int32_t numerator = static_cast<int32_t>(static_cast<uint32_t>(value) - static_cast<uint32_t>(minimum));
		const int32_t denominator = static_cast<int32_t>(static_cast<uint32_t>(maximum) - static_cast<uint32_t>(minimum));
		return static_cast<float>(numerator) / static_cast<float>(denominator);
	}

	bool oldGunPositionChanged(float beforeX, float beforeY, float afterX, float afterY, float tolerance)
	{
		return std::fabs(beforeX - afterX) > tolerance || std::fabs(beforeY - afterY) > tolerance;
	}

	bool oldGunTickElapsed(uint64_t now, int32_t lastTick, bool calibrating)
	{
		if (calibrating)
			return false;
		const uint64_t elapsed = now - static_cast<uint64_t>(static_cast<int64_t>(lastTick));
		return lastTick == 0 || elapsed > 5000;
	}

	// ---------------------------------------------------------------------------------------------------
	// Old PowerSaver.cpp / PowerSaver.h (the event queue is simulated as always accepting the event)
	// ---------------------------------------------------------------------------------------------------

	int32_t oldPowerMode(const std::string& name)
	{
		if (name == "disabled")
			return -1;
		if (name == "instant")
			return 200;
		if (name == "enhanced")
			return 3000;
		return 10000;
	}

	int32_t wrapSub(int32_t a, int32_t b)
	{
		return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
	}

	struct OldPowerSaver
	{
		bool hasPushedEvent = false;
		bool state = false;
		bool runningScreenSaver = false;
		int32_t wakeupTimeout = -1;
		int32_t screenSaverTimeout = -1;
		int32_t mode = -1;   // PowerSaver::DISABLED
		int32_t pauseCounter = 0;
		int pushes = 0;

		void pushRefreshEvent()
		{
			if (hasPushedEvent || !state)
				return;
			// SDL_PushEvent succeeds
			pushes++;
			hasPushedEvent = true;
		}

		void resetRefreshEvent()
		{
			hasPushedEvent = false;
		}

		void setState(bool newState, bool enabled)
		{
			if (state == enabled && newState)
				return;
			state = enabled && newState;
			if (newState)
				pushRefreshEvent();
		}

		int32_t getTimeout() const
		{
			if (mode == 200 || mode == 3000)
				return runningScreenSaver ? wakeupTimeout : screenSaverTimeout;
			return 40;
		}

		void updateTimeouts(const std::string& behavior, int32_t time, int32_t videoTime, int32_t imageTime)
		{
			// es_power_timeouts at 376d38c53^: timeouts use wrapping subtraction
			screenSaverTimeout = time > 0 ? wrapSub(time, mode) : -1;
			if (behavior == "random video")
				wakeupTimeout = wrapSub(videoTime, mode);
			else if (behavior == "slideshow")
				wakeupTimeout = wrapSub(imageTime, mode);
			else
				wakeupTimeout = -1;
		}

		void updateMode(const std::string& name, const std::string& behavior, int32_t time, int32_t videoTime, int32_t imageTime)
		{
			mode = oldPowerMode(name);
			updateTimeouts(behavior, time, videoTime, imageTime);
		}

		void pause()
		{
			pauseCounter++;
			setState(false, true);   // setState(false) never pushes or changes hasPushedEvent
		}

		void resume(bool enabled)
		{
			pauseCounter--;
			if (pauseCounter < 0)
				pauseCounter = 0;
			if (pauseCounter == 0)
				setState(true, enabled);
		}

		void lock(bool lockState, bool enabled)
		{
			if (lockState)
			{
				if (pauseCounter == 0)
					setState(true, enabled);
			}
			else
				setState(false, enabled);
		}

		void runningScreenSaverUpdate(bool active, bool enabled)
		{
			runningScreenSaver = active;
			if (wakeupTimeout < mode)
				setState(!active, enabled);
		}
	};

	struct PowerHarness
	{
		EsCorePowerSaver* saver = es_core_power_new();
		int pushes = 0;

		~PowerHarness()
		{
			es_core_power_free(saver);
		}

		// What the current C++ PowerSaver.cpp does around the FFI functions
		void pushRefreshEvent()
		{
			if (!es_core_power_wants_refresh_event(saver))
				return;
			pushes++;
			es_core_power_mark_pushed(saver);
		}

		void resetRefreshEvent()
		{
			es_core_power_reset_refresh_event(saver);
		}

		void setState(bool state, bool enabled)
		{
			if (es_core_power_set_state(saver, state, enabled))
				pushRefreshEvent();
		}

		void updateTimeouts(const std::string& behavior, int32_t time, int32_t videoTime, int32_t imageTime)
		{
			es_core_power_update_timeouts(saver, view(behavior), time, videoTime, imageTime);
		}

		void updateMode(const std::string& name, const std::string& behavior, int32_t time, int32_t videoTime, int32_t imageTime)
		{
			es_core_power_update_mode(saver, view(name), view(behavior), time, videoTime, imageTime);
		}

		void pause()
		{
			es_core_power_pause(saver);
		}

		void resume(bool enabled)
		{
			if (es_core_power_resume(saver, enabled))
				pushRefreshEvent();
		}

		void lock(bool state, bool enabled)
		{
			if (es_core_power_lock(saver, state, enabled))
				pushRefreshEvent();
		}

		void runningScreenSaver(bool active, bool enabled)
		{
			if (es_core_power_running_screen_saver(saver, active))
				setState(!active, enabled);
		}
	};

	void comparePower(const PowerHarness& now, const OldPowerSaver& old, const std::string& what)
	{
		check(now.pushes == old.pushes, what + " pushed events");
		check(es_core_power_get_state(now.saver) == old.state, what + " state");
		check(es_core_power_get_timeout(now.saver) == old.getTimeout(), what + " timeout");
		check(es_core_power_get_mode(now.saver) == old.mode, what + " mode");
		check(es_core_power_is_screen_saver_active(now.saver) == old.runningScreenSaver, what + " screen saver active");
		check(es_core_power_wants_refresh_event(now.saver) == (!old.hasPushedEvent && old.state), what + " wants refresh event");
	}

	// ---------------------------------------------------------------------------------------------------
	// Tests
	// ---------------------------------------------------------------------------------------------------

	void testInputConfig()
	{
		const std::string nonUtf8("\xFF\x80", 2);
		const std::string nulName("a\0B", 3);
		const std::vector<std::string> names = {
			"a",
			"A",
			"b",
			"B",
			"up",
			"UP",
			"down",
			"down",
			"left",
			"LEFT",
			"right",
			"Right",
			"joystick1left",
			"joystick1up",
			"JOYSTICK1LEFT",
			"",
			" ",
			"caf\xC3\xA9",
			"CAF\xC3\x89",
			nonUtf8,
			nulName,
			"a very long input name that does not fit in a small string",
		};
		const std::vector<int32_t> devices = { DEVICE_GUN, DEVICE_MOUSE, DEVICE_CEC, DEVICE_KEYBOARD, 0, 1, 7, -100,
			std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
		const std::vector<int32_t> kinds = { -1, TYPE_AXIS, TYPE_BUTTON, TYPE_HAT, TYPE_KEY, TYPE_CEC_BUTTON, TYPE_COUNT, 6,
			std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
		const std::vector<int32_t> ids = { -2, -1, 0, 1, 2, 7, std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
		const std::vector<int32_t> values = { -1, 0, 1, 2, -2, std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };

		auto randomName = [&]() -> std::string
		{
			if (below(3) != 0)
				return one(names);
			std::string result;
			for (int count = below(8); count > 0; --count)
			{
				const int choice = below(10);
				if (choice < 4)
					result += static_cast<char>('a' + below(26));
				else if (choice < 6)
					result += static_cast<char>('A' + below(26));
				else if (choice < 8)
					result += static_cast<char>('0' + below(10));
				else
					result += static_cast<char>(0x80 + below(0x80));
			}
			return result;
		};

		auto randomInput = [&]() -> OldInput
		{
			return OldInput(one(devices), one(kinds), one(ids), one(values), yes());
		};

		// Map every edge name to edge inputs and compare every lookup.
		{
			EsCoreInputConfig* config = es_core_input_config_new();
			OldInputConfig old;
			check(es_core_input_config_is_configured(config) == old.isConfigured(), "config fresh is configured");

			EsCoreInputValue missing = { 12, 13, 14, 15, true };
			check(!es_core_input_config_get(config, view("missing"), &missing), "config get missing");
			check(missing.device == 12 && missing.kind == 13 && missing.id == 14 && missing.value == 15 && missing.configured,
			    "config get missing leaves out");

			std::vector<OldInput> stored;
			for (size_t i = 0; i < names.size(); ++i)
			{
				const OldInput input(devices[i % devices.size()], kinds[i % kinds.size()], ids[i % ids.size()], values[i % values.size()], i % 3 != 0);
				const EsCoreInputValue rust = toRustInput(input);
				old.mapInput(names[i], input);
				es_core_input_config_map(config, view(names[i]), &rust);
				stored.push_back(input);
			}
			check(es_core_input_config_is_configured(config) == old.isConfigured(), "config configured after map");

			// Overwrite a name in another case and check get.
			{
				const OldInput replacement(0, TYPE_AXIS, 4, -1, true);
				const EsCoreInputValue rust = toRustInput(replacement);
				old.mapInput("UP", replacement);
				es_core_input_config_map(config, view("UP"), &rust);
			}

			for (const std::string& name : names)
			{
				OldInput expected;
				const bool oldFound = old.getInputByName(name, &expected);
				EsCoreInputValue out = { 91, 92, 93, 94, true };
				const bool found = es_core_input_config_get(config, view(name), &out);
				check(found == oldFound, "config get found " + name);
				if (oldFound && found)
					check(sameInput(out, expected), "config get value " + name);
				if (!oldFound)
					check(out.device == 91 && out.kind == 92 && out.id == 93 && out.value == 94 && out.configured,
					    "config get missing out " + name);
			}

			// Each gives the same sorted lower-case entries as the std::map.
			const std::vector<Entry> rustEntries = collectEntries(config);
			check(rustEntries.size() == old.mNameMap.size(), "config each size");
			size_t index = 0;
			for (const auto& [name, input] : old.mNameMap)
			{
				if (index >= rustEntries.size())
					break;
				check(rustEntries[index].name == name, "config each name " + name);
				check(sameInput(rustEntries[index].value, input), "config each value " + name);
				index++;
			}

			// Test every lookup with mapped and unmapped inputs, configured and not, and reversed axes.
			std::vector<OldInput> probes = stored;
			for (int i = 0; i < 60; ++i)
				probes.push_back(randomInput());
			for (const OldInput& probe : probes)
			{
				const EsCoreInputValue rustProbe = toRustInput(probe);
				for (const std::string& name : names)
				{
					check(es_core_input_config_is_mapped_to(config, view(name), &rustProbe, false) == old.isMappedTo(name, probe, false),
					    "config is mapped to " + name);
					check(es_core_input_config_is_mapped_to(config, view(name), &rustProbe, true) == old.isMappedTo(name, probe, true),
					    "config is mapped to reversed " + name);
					check(es_core_input_config_is_mapped_like(config, view(name), &rustProbe) == old.isMappedLike(name, probe),
					    "config is mapped like " + name);
				}
				check(rustMappedTo(config, probe) == old.getMappedTo(probe), "config mapped to");
			}

			// Explicitly exercise every direction of isMappedLike with both stick directions.
			{
				OldInputConfig oldStick;
				EsCoreInputConfig* configStick = es_core_input_config_new();
				const OldInput left(0, TYPE_AXIS, 2, 1, true);
				const OldInput up(0, TYPE_AXIS, 3, 1, true);
				const OldInput unconfigured(0, TYPE_AXIS, 4, 1, false);
				const std::vector<std::pair<std::string, OldInput>> mappings = {
					{ "joystick1left", left },
					{ "joystick1up", up },
					{ "unconfigured", unconfigured },
				};
				for (const auto& [name, input] : mappings)
				{
					const EsCoreInputValue rust = toRustInput(input);
					oldStick.mapInput(name, input);
					es_core_input_config_map(configStick, view(name), &rust);
				}
				const std::vector<OldInput> stickProbes = {
					OldInput(0, TYPE_AXIS, 2, 1, true),
					OldInput(0, TYPE_AXIS, 2, -1, true),
					OldInput(0, TYPE_AXIS, 2, 0, false),
					OldInput(0, TYPE_AXIS, 3, 1, true),
					OldInput(0, TYPE_AXIS, 3, -1, true),
					OldInput(0, TYPE_AXIS, 4, 1, true),
					OldInput(0, TYPE_HAT, 0, 1, false),
					OldInput(1, TYPE_AXIS, 2, 1, true),
				};
				const std::vector<std::string> directions = { "left", "right", "up", "down", "LEFT", "Right", "Up", "Down", "", nonUtf8, nulName };
				for (const std::string& direction : directions)
					for (const OldInput& probe : stickProbes)
					{
						const EsCoreInputValue rustProbe = toRustInput(probe);
						check(es_core_input_config_is_mapped_like(configStick, view(direction), &rustProbe) == oldStick.isMappedLike(direction, probe),
						    "stick direction " + direction);
					}
				es_core_input_config_free(configStick);
			}

			// Unmap, clear and each.
			for (const std::string& name : { std::string("UP"), std::string("missing"), nonUtf8, nulName })
			{
				old.unmapInput(name);
				es_core_input_config_unmap(config, view(name));
				OldInput expected;
				EsCoreInputValue out = {};
				check(es_core_input_config_get(config, view(name), &out) == old.getInputByName(name, &expected), "config unmap " + name);
			}
			es_core_input_config_clear(config);
			old.clear();
			check(es_core_input_config_is_configured(config) == old.isConfigured(), "config clear configured");
			check(collectEntries(config).empty(), "config clear each");
			es_core_input_config_free(config);
		}

		// Unconfigured mapping: present for get/isConfigured but matches nothing.
		{
			OldInputConfig old;
			EsCoreInputConfig* config = es_core_input_config_new();
			const OldInput unconfigured(0, TYPE_BUTTON, 1, 1, false);
			const EsCoreInputValue rust = toRustInput(unconfigured);
			old.mapInput("x", unconfigured);
			es_core_input_config_map(config, view("x"), &rust);
			const OldInput probe(0, TYPE_BUTTON, 1, 1, true);
			const EsCoreInputValue rustProbe = toRustInput(probe);
			check(es_core_input_config_is_configured(config), "unconfigured input config configured");
			check(es_core_input_config_is_mapped_to(config, view("x"), &rustProbe, false) == old.isMappedTo("x", probe), "unconfigured input is mapped to");
			check(!es_core_input_config_is_mapped_to(config, view("x"), &rustProbe, false), "unconfigured input never matches");
			check(es_core_input_config_is_mapped_like(config, view("x"), &rustProbe) == old.isMappedLike("x", probe), "unconfigured input is mapped like");
			check(rustMappedTo(config, probe).empty(), "unconfigured input mapped to");
			es_core_input_config_free(config);
		}

		// A mapping matches on kind/id/value even when the device differs; getMappedTo filters on device.
		{
			OldInputConfig old;
			EsCoreInputConfig* config = es_core_input_config_new();
			const OldInput mapped(0, TYPE_BUTTON, 7, 1, true);
			const EsCoreInputValue rust = toRustInput(mapped);
			old.mapInput("x", mapped);
			es_core_input_config_map(config, view("x"), &rust);
			const OldInput otherDevice(99, TYPE_BUTTON, 7, 1, true);
			const EsCoreInputValue rustOther = toRustInput(otherDevice);
			check(es_core_input_config_is_mapped_to(config, view("x"), &rustOther, false) == old.isMappedTo("x", otherDevice), "device agnostic mapped to");
			check(es_core_input_config_is_mapped_to(config, view("x"), &rustOther, false), "device agnostic mapped to value");
			check(rustMappedTo(config, otherDevice) == old.getMappedTo(otherDevice), "device filtered mapped to");
			check(rustMappedTo(config, otherDevice).empty(), "device filtered mapped to empty");
			es_core_input_config_free(config);
		}

		// Random sequences of mappings and lookups.
		for (int round = 0; round < 250; ++round)
		{
			OldInputConfig old;
			EsCoreInputConfig* config = es_core_input_config_new();
			for (int step = 0; step < 45; ++step)
			{
				const int action = below(100);
				if (action < 45)
				{
					const std::string name = randomName();
					const OldInput input = randomInput();
					const EsCoreInputValue rust = toRustInput(input);
					old.mapInput(name, input);
					es_core_input_config_map(config, view(name), &rust);
				}
				else if (action < 60)
				{
					const std::string name = randomName();
					old.unmapInput(name);
					es_core_input_config_unmap(config, view(name));
				}
				else if (action < 65)
				{
					old.clear();
					es_core_input_config_clear(config);
				}
				else
				{
					const std::string name = randomName();
					const OldInput probe = randomInput();
					const EsCoreInputValue rustProbe = toRustInput(probe);
					check(es_core_input_config_is_configured(config) == old.isConfigured(), "random configured");
					check(es_core_input_config_is_mapped_to(config, view(name), &rustProbe, false) == old.isMappedTo(name, probe, false), "random mapped to");
					check(es_core_input_config_is_mapped_to(config, view(name), &rustProbe, true) == old.isMappedTo(name, probe, true), "random mapped to reversed");
					check(es_core_input_config_is_mapped_like(config, view(name), &rustProbe) == old.isMappedLike(name, probe), "random mapped like");
					check(rustMappedTo(config, probe) == old.getMappedTo(probe), "random mapped to list");
					OldInput got;
					const bool oldFound = old.getInputByName(name, &got);
					EsCoreInputValue rustGot = {};
					const bool found = es_core_input_config_get(config, view(name), &rustGot);
					check(found == oldFound, "random get found");
					if (found && oldFound)
						check(sameInput(rustGot, got), "random get value");
				}
			}
			const std::vector<Entry> entries = collectEntries(config);
			check(entries.size() == old.mNameMap.size(), "random each size");
			size_t index = 0;
			for (const auto& [name, input] : old.mNameMap)
			{
				if (index >= entries.size())
					break;
				check(entries[index].name == name && sameInput(entries[index].value, input), "random each entry");
				index++;
			}
			es_core_input_config_free(config);
		}

		es_core_input_config_free(nullptr);
	}

	void testInputTextAndPaths()
	{
		// getHatDir
		{
			OldInput input;
			std::vector<int32_t> values = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 0x10000001, -1, -2,
				std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
			for (int i = 0; i < 500; ++i)
				values.push_back(static_cast<int32_t>(generator()));
			for (int32_t value : values)
				check(text(es_core_input_hat_direction(value)) == input.getHatDir(value), "hat direction " + std::to_string(value));
		}

		// Input::string
		{
			const std::vector<int32_t> kinds = { -100, -1, TYPE_AXIS, TYPE_BUTTON, TYPE_HAT, TYPE_KEY, TYPE_CEC_BUTTON, TYPE_COUNT, 6, 100,
				std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
			const std::vector<int32_t> ids = { std::numeric_limits<int32_t>::min(), -7, -1, 0, 1, 2, 3, std::numeric_limits<int32_t>::max() };
			const std::vector<int32_t> values = { std::numeric_limits<int32_t>::min(), -5, -1, 0, 1, 2, 5, std::numeric_limits<int32_t>::max() };
			const std::vector<std::pair<std::string, std::string>> names = {
				{ "", "" },
				{ "Escape", "Select" },
				{ "A very long key name with spaces", "AN-Channels-List" },
				{ std::string("\xFF\0x", 4), std::string("\x80\0y", 4) },
				{ "caf\xC3\xA9", "F2-Red" },
			};
			for (int32_t kind : kinds)
				for (int32_t id : ids)
					for (int32_t value : values)
						for (const auto& [keyName, cecName] : names)
						{
							const OldInput input(0, kind, id, value, false);
							const EsCoreInputValue rust = toRustInput(input);
							std::string result;
							es_core_input_text(&rust, view(keyName), view(cecName), &result, Utils::RustText::append);
							check(result == input.string(keyName, cecName),
							    "input string " + std::to_string(kind) + " " + std::to_string(id) + " " + std::to_string(value));
						}
		}

		// sort path
		{
			const std::string nonUtf8("\xFF\x80", 2);
			const std::string nulPath("/dev/\0x", 7);
			const std::vector<std::string> parents = { "", "a", "/sys/usb1", "/sys/bluetooth/hci0", nonUtf8, nulPath, std::string(200, 'p') };
			const std::vector<std::string> paths = { "", "/dev/input/event1", "/dev/input/event2", "0007@GUID", nonUtf8, nulPath, std::string(300, 'q') };
			for (const std::string& parent : parents)
				for (const std::string& path : paths)
				{
					const std::string expected = parent.empty() ? path : parent;
					check(text(es_core_sort_device_path(view(parent), view(path))) == expected, "sort device path " + parent + " / " + path);
				}
		}
	}

	void testActionButtons()
	{
		for (bool invertedBuild : { false, true })
			for (bool invertButtons : { false, true })
			{
				const EsCoreActionButtons buttons = es_core_action_buttons(invertButtons, invertedBuild);
				check(buttons.ok == oldActionChar(invertButtons, invertedBuild, true) &&
				        buttons.back == oldActionChar(invertButtons, invertedBuild, false),
				    "action buttons");
				check(es_core_button_is_a_south(invertButtons, invertedBuild) == oldButtonIsASouth(invertButtons, invertedBuild),
				    "button is a south");
			}
	}

	void testInputManager()
	{
		// Default gun mappings
		{
			const size_t count = es_core_default_gun_mapping_count();
			check(count == sizeof(OLD_GUN_MAPPINGS) / sizeof(OLD_GUN_MAPPINGS[0]), "gun mapping count");
			for (size_t i = 0; i < count; ++i)
			{
				EsText name = {};
				int32_t code = 0;
				const bool ok = es_core_default_gun_mapping(i, &name, &code);
				check(ok, "gun mapping returned true");
				if (ok)
					check(text(name) == OLD_GUN_MAPPINGS[i].name && code == OLD_GUN_MAPPINGS[i].code, "gun mapping " + std::to_string(i));
			}
			const std::string sentinel = "sentinel";
			for (size_t index : { count, count + 1, size_t(100), std::numeric_limits<size_t>::max() })
			{
				EsText name = view(sentinel);
				int32_t code = 123456;
				check(!es_core_default_gun_mapping(index, &name, &code), "gun mapping out of range false");
				check(text(name) == sentinel && code == 123456, "gun mapping out of range leaves outputs");
			}
		}

		// Fallback device path and axis initial key
		{
			const std::vector<int32_t> indices = { 0, 1, 7, 9, 10, 99, 999, 1000, 9999, 10000, 12345, -1, -10, -999, -1000, -12345,
				std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
			const std::vector<std::string> guids = { "", "GUID", "030000005e0400008e02000014010000", std::string("\xFF\0x", 4), std::string(100, 'g') };
			for (int32_t index : indices)
				for (const std::string& guid : guids)
				{
					std::string result;
					es_core_fallback_device_path(index, view(guid), &result, Utils::RustText::append);
					check(result == oldFallbackDevicePath(index, guid), "fallback device path " + std::to_string(index));
				}
			for (int32_t axis : indices)
				for (const std::string& guid : guids)
				{
					std::string result;
					es_core_axis_initial_key(axis, view(guid), &result, Utils::RustText::append);
					check(result == oldAxisInitialKey(axis, guid), "axis initial key " + std::to_string(axis));
				}
		}

		// Battery target matching
		{
			const std::vector<std::string> paths = { "", "/dev/input/event1", "/dev/input/event2", "/DEV/INPUT/EVENT1", "/sys/usb1",
				std::string("\xFF/DEV", 5), std::string("/dev/a\0b", 7) };
			const std::vector<std::string> guids = { "", "030000005e0400008e02000014010000", "030000005E0400008E02000014010000", "guid",
				std::string("\xFFG", 3) };
			const std::vector<std::string> devices = { "", "guid", "GUID", "other", std::string("\xFFg", 3), std::string("a\0b", 3) };
			for (int round = 0; round < 6000; ++round)
			{
				const std::string configPath = below(4) == 0 ? one(paths) : one(paths) + one(paths);
				const std::string configGuid = one(guids);
				const std::string device = one(devices);
				const std::string devicePath = below(3) == 0 ? "" : one(paths);
				const bool expected = oldBatteryTargetMatches(configPath, configGuid, device, devicePath);
				const bool actual = es_core_battery_target_matches(view(configPath), view(configGuid), view(device), view(devicePath));
				check(actual == expected, "battery target " + configPath + "|" + configGuid + "|" + device + "|" + devicePath);
			}
		}

		// Configured device count
		{
			for (int round = 0; round < 2000; ++round)
			{
				const int count = below(14);
				std::vector<uint8_t> joysticks;
				int expected = 0;
				for (int i = 0; i < count; ++i)
				{
					static const uint8_t FLAGS[] = { 0, 1, 2, 0xFF };
					const uint8_t flag = FLAGS[below(4)];
					joysticks.push_back(flag);
					if (flag != 0)
						expected++;
				}
				const bool keyboard = yes();
				const bool cec = yes();
				if (keyboard)
					expected++;
				if (cec)
					expected++;
				const int actual = es_core_configured_device_count(joysticks.empty() ? nullptr : joysticks.data(), joysticks.size(), keyboard, cec);
				check(actual == expected, "configured device count");
			}
			check(es_core_configured_device_count(nullptr, 0, false, false) == 0, "configured empty");
			check(es_core_configured_device_count(nullptr, 0, true, true) == 2, "configured keyboard cec only");
		}

		// Config load steps
		{
			const std::vector<int32_t> devices = { std::numeric_limits<int32_t>::min(), -100, -5, -4, -3, -2, -1, 0, 1, 2, 7, 100,
				std::numeric_limits<int32_t>::max() };
			for (int32_t device : devices)
			{
				const std::vector<uint8_t> expected = oldConfigLoadSteps(device);
				std::vector<uint8_t> out(expected.size() + 3, 0xEE);
				const size_t count = es_core_config_load_steps(device, out.data(), out.size());
				check(count == expected.size(), "config load steps count " + std::to_string(device));
				for (size_t i = 0; i < expected.size() && i < out.size(); ++i)
					check(out[i] == expected[i], "config load step " + std::to_string(device) + " " + std::to_string(i));
				for (size_t i = expected.size(); i < out.size(); ++i)
					check(out[i] == 0xEE, "config load steps leaves extra bytes");

				for (size_t capacity = 0; capacity <= expected.size() + 2; ++capacity)
				{
					std::vector<uint8_t> small(expected.size() + 3, 0xCD);
					const size_t smallCount = es_core_config_load_steps(device, capacity == 0 ? nullptr : small.data(), capacity);
					check(smallCount == expected.size(), "config load steps truncated count");
					for (size_t i = 0; i < small.size(); ++i)
					{
						if (i < capacity && i < expected.size())
							check(small[i] == expected[i], "config load steps truncated written");
						else
							check(small[i] == 0xCD, "config load steps truncated untouched");
					}
				}
			}
		}

		// keyboardKeyId
		{
			const std::vector<int> keys = { SDLK_RETURN_VALUE, SDLK_KP_ENTER_VALUE, 'a', 'A', 'b', 'z', 0, 1, -1, 999,
				std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
			const std::vector<std::string> names = { "a", "b", "hotkey", "up", "x", "A", "select" };
			const std::vector<int> otherDevices = { 0, 1, -2, 99 };
			const std::vector<int> otherTypes = { TYPE_AXIS, TYPE_BUTTON, TYPE_HAT, TYPE_CEC_BUTTON };
			for (int round = 0; round < 800; ++round)
			{
				OldInputConfig config;
				for (int count = below(8); count > 0; --count)
				{
					const int device = below(4) == 0 ? one(otherDevices) : DEVICE_KEYBOARD;
					const int type = below(4) == 0 ? one(otherTypes) : TYPE_KEY;
					const int id = one(keys);
					const OldInput input(device, type, id, below(3) - 1, below(4) != 0);
					config.mapInput(one(names), input);
				}
				if (below(3) == 0)
					config.mapInput(one(names), OldInput(DEVICE_KEYBOARD, TYPE_KEY, one(keys), 1, true));

				for (int probe = 0; probe < 20; ++probe)
				{
					const int key = below(3) == 0 ? one(keys) : below(300) - 100;
					const bool isKeypadEnter = key == SDLK_KP_ENTER_VALUE;
					const bool hasConfig = yes();
					const int written = below(3) == 0 ? one(keys) : below(300) - 100;

					KeyboardHostContext oldContext;
					oldContext.config = hasConfig ? &config : nullptr;
					oldContext.written = written;
					KeyboardHostContext newContext;
					newContext.config = &config;   // non-null even without config, to check the short circuit
					newContext.written = written;

					const int expected = oldKeyboardKeyId(hasConfig ? &config : nullptr, key, isKeypadEnter, oldContext);
					const int actual = es_core_keyboard_key_id(hasConfig, key, isKeypadEnter, &newContext, callbackIsUsed, callbackKeyFromScancode);
					check(actual == expected, "keyboard key id " + std::to_string(key));
					check(newContext.usedCalls == oldContext.usedCalls, "keyboard isUsed calls " + std::to_string(key));
					check(newContext.scancodeCalls == oldContext.scancodeCalls, "keyboard keyFromScancode calls " + std::to_string(key));
				}
			}
		}
	}

	void testMultiStateAndCec()
	{
		const std::string nonUtf8("\xFF\x80", 2);
		const std::string nul("OK\0", 3);
		const std::vector<std::string> names = { "OK", "BACK", "ok", "back", "Ok", "Back", "", "start", "select", "x", nonUtf8, nul };
		const std::vector<std::string> buttons = { "a", "b", "", "A", nonUtf8, nul, std::string(100, 'k') };
		for (const std::string& name : names)
			for (const std::string& ok : buttons)
				for (const std::string& back : buttons)
					check(text(es_core_multi_state_button_name(view(name), view(ok), view(back))) == oldMultiStateButtonName(name, ok, back),
					    "multi state button name " + name + " " + ok + " " + back);

		for (uint32_t code = 0; code <= 0x120; ++code)
		{
			check(text(es_core_cec_alert_string(code)) == oldCecString(cecAlerts(), code), "cec alert " + std::to_string(code));
			check(text(es_core_cec_opcode_string(code)) == oldCecString(cecOpcodes(), code), "cec opcode " + std::to_string(code));
			check(text(es_core_cec_key_code_string(code)) == oldCecString(cecKeys(), code), "cec key " + std::to_string(code));
		}
		for (uint32_t code : { uint32_t(0x121), uint32_t(0x1FF), uint32_t(0xFFFF), uint32_t(0x7FFFFFFF), uint32_t(0x80000000), uint32_t(0xFFFFFFFD), uint32_t(0xFFFFFFFF) })
		{
			check(text(es_core_cec_alert_string(code)) == oldCecString(cecAlerts(), code), "cec alert high " + std::to_string(code));
			check(text(es_core_cec_opcode_string(code)) == oldCecString(cecOpcodes(), code), "cec opcode high " + std::to_string(code));
			check(text(es_core_cec_key_code_string(code)) == oldCecString(cecKeys(), code), "cec key high " + std::to_string(code));
		}
		for (const auto& entry : OLD_CEC_ALERTS)
			check(text(es_core_cec_alert_string(entry.code)) == entry.name, "cec alert table " + std::to_string(entry.code));
		for (const auto& entry : OLD_CEC_OPCODES)
			check(text(es_core_cec_opcode_string(entry.code)) == entry.name, "cec opcode table " + std::to_string(entry.code));
		for (const auto& entry : OLD_CEC_KEYS)
			check(text(es_core_cec_key_code_string(entry.code)) == entry.name, "cec key table " + std::to_string(entry.code));
	}

	void testBindables()
	{
		const std::string nonUtf8("\xFF\xFE", 2);
		const std::string nul("1\0x", 3);
		const std::vector<std::string> texts = {
			"",
			"0",
			"1",
			"true",
			"True",
			"false",
			"yes",
			"YES",
			"y",
			"Y",
			"no",
			"n",
			"N",
			"t",
			"T",
			" 12",
			" -12",
			"+12",
			"12.5",
			"1.75",
			"-2.9",
			"  abc",
			"12x",
			"-12.5x",
			"2147483519",
			"-2147483648",
			"0.50000000000000000000000000",
			"999999999999999999999",
			nonUtf8,
			nul,
			std::string(100, '7'),
		};
		const std::vector<int32_t> integers = {
			0,
			1,
			-1,
			42,
			-42,
			16777217,
			2147483519,
			-2147483519,
			std::numeric_limits<int32_t>::min(),
			std::numeric_limits<int32_t>::max(),
			123456789,
			-123456789,
		};
		const std::vector<double> numbers = {
			0.0,
			-0.0,
			0.5,
			-0.5,
			-2.9,
			1e9,
			-1e9,
			2147483000.0,
			-2147483000.0,
			std::numeric_limits<double>::quiet_NaN(),
			std::numeric_limits<double>::infinity(),
			-std::numeric_limits<double>::infinity(),
			1e300,
			-1e300,
			0.0000001,
			-123456789.123,
		};

		std::vector<OldBindable> values;
		for (const std::string& textValue : texts)
		{
			for (uint8_t kind : { uint8_t(BINDABLE_STRING), uint8_t(BINDABLE_PATH) })
			{
				OldBindable value;
				value.kind = kind;
				value.text = textValue;
				values.push_back(value);
			}
		}
		for (int32_t integer : integers)
		{
			OldBindable value;
			value.kind = BINDABLE_INT;
			value.integer = integer;
			values.push_back(value);
		}
		for (double number : numbers)
		{
			OldBindable value;
			value.kind = BINDABLE_FLOAT;
			value.number = number;
			values.push_back(value);
		}
		for (bool boolean : { false, true })
		{
			OldBindable value;
			value.kind = BINDABLE_BOOL;
			value.boolean = boolean;
			values.push_back(value);
		}
		for (uint8_t kind : { uint8_t(BINDABLE_BINDABLE), uint8_t(BINDABLE_NULL), uint8_t(7), uint8_t(8), uint8_t(255) })
		{
			OldBindable value;
			value.kind = kind;
			value.text = "ignored";
			value.integer = 77;
			value.number = 1.5;
			value.boolean = true;
			values.push_back(value);
		}

		for (const OldBindable& old : values)
		{
			EsCoreBindableValue rust = toRustBindable(old);
			const std::string label = "bindable kind " + std::to_string(old.kind) + " text " + old.text + " int " + std::to_string(old.integer);
			check(es_core_bindable_is_string(&rust) == oldIsString(old), "bindable is string " + label);
			std::string result;
			es_core_bindable_text(&rust, &result, Utils::RustText::append);
			check(result == oldBindableText(old), "bindable text " + label + " got [" + result + "] expected [" + oldBindableText(old) + "]");
			check(es_core_bindable_boolean(&rust) == oldBindableBoolean(old), "bindable boolean " + label);
			const int actualInteger = es_core_bindable_integer(&rust);
			if (oldIntegerConversionDefined(old))
				check(actualInteger == oldBindableInteger(old), "bindable integer " + label + " got " + std::to_string(actualInteger) + " expected " + std::to_string(oldBindableInteger(old)));
			const int actualFloat = es_core_bindable_float(&rust);
			if (oldFloatConversionDefined(old))
				check(actualFloat == oldBindableFloat(old), "bindable float " + label + " got " + std::to_string(actualFloat) + " expected " + std::to_string(oldBindableFloat(old)));
		}

		// GridTemplateBinding::getProperty
		{
			const std::vector<std::string> names = { "label", "h", "y", "", "Label", "H", "Y", "other", nonUtf8, nul };
			const std::vector<std::string> labels = { "", "Tile", "A longer label", nonUtf8, nul };
			const std::vector<float> sizes = { 0.0f, -0.0f, 1.0f, -1.0f, 10.0f, 20.0f, 0.5f, -0.5f, 1e20f, 1e-20f,
				std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity() };
			for (const std::string& name : names)
				for (const std::string& label : labels)
					for (float width : sizes)
						for (float height : sizes)
						{
							EsText labelOut = view("sentinel");
							float numberOut = 123.5f;
							const EsCoreTemplateKind kind = es_core_grid_template_property(view(name), view(label), width, height, &labelOut, &numberOut);
							EsCoreTemplateKind expectedKind = ES_CORE_TEMPLATE_NONE;
							std::string expectedLabel;
							float expectedNumber = 0.0f;
							if (name == "label")
							{
								expectedKind = ES_CORE_TEMPLATE_LABEL;
								expectedLabel = label;
							}
							else if (name == "h")
							{
								expectedKind = ES_CORE_TEMPLATE_NUMBER;
								expectedNumber = width != 0.0f ? height / width : 1.0f;
							}
							else if (name == "y")
							{
								expectedKind = ES_CORE_TEMPLATE_NUMBER;
								expectedNumber = height != 0.0f ? width / height : 1.0f;
							}
							check(kind == expectedKind, "template kind " + name);
							if (kind == ES_CORE_TEMPLATE_LABEL)
								check(text(labelOut) == expectedLabel, "template label " + name + " " + label);
							else if (kind == ES_CORE_TEMPLATE_NUMBER)
								check(sameFloat(numberOut, expectedNumber), "template number " + name);
							else
								check(text(labelOut) == "sentinel" && sameFloat(numberOut, 123.5f), "template none leaves outputs");
						}
		}

		// updateProperty property kind
		for (int32_t type = -5; type <= 12; ++type)
		{
			int32_t expected = -1;
			if (type == 0)
				expected = 0;   // String -> ES_BOUND_TEXT
			else if (type == 1)
				expected = 1;   // Int -> ES_BOUND_INTEGER
			else if (type == 2)
				expected = 2;   // Float -> ES_BOUND_NUMBER
			else if (type == 3)
				expected = 3;   // Bool -> ES_BOUND_BOOL
			check(es_core_property_kind(type) == expected, "property kind " + std::to_string(type));
		}
		for (int32_t type : { std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() })
			check(es_core_property_kind(type) == -1, "property kind extreme");
	}

	void testMotion()
	{
		// isReading
		{
			const std::vector<float> parts = { 0.0f, -0.0f, 0.5f, 0.99999994f, 1.0f, 1.0000001f, 9.8f, 29.999998f, 30.0f, 30.000002f,
				1e20f, -1e20f, std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
				std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::denorm_min() };
			for (float value : parts)
				for (int axis = 0; axis < 3; ++axis)
				{
					EsMotionSample sample{};
					sample.accel.y = 9.8f;
					if (axis == 0)
						sample.accel.x = value;
					else if (axis == 1)
						sample.accel.y = value;
					else
						sample.accel.z = value;
					check(es_core_motion_sample_valid(&sample) == oldSampleValid(sample), "sample valid axis " + std::to_string(value));
					sample = {};
					sample.accel.y = 9.8f;
					if (axis == 0)
						sample.gyro.x = value;
					else if (axis == 1)
						sample.gyro.y = value;
					else
						sample.gyro.z = value;
					check(es_core_motion_sample_valid(&sample) == oldSampleValid(sample), "sample valid gyro " + std::to_string(value));
				}
			for (int i = 0; i < 5000; ++i)
			{
				EsMotionSample sample{};
				sample.gyro = { one(parts), one(parts), one(parts) };
				sample.accel = { one(parts), one(parts), one(parts) };
				check(es_core_motion_sample_valid(&sample) == oldSampleValid(sample), "sample valid random");
				EsMotionSample valid{};
				valid.gyro = { static_cast<float>(below(2000) - 1000) / 100.0f, 0.0f, 0.0f };
				valid.accel = { static_cast<float>(below(2000) - 1000) / 100.0f, static_cast<float>(below(3000)) / 100.0f, 0.0f };
				check(es_core_motion_sample_valid(&valid) == oldSampleValid(valid), "sample valid random valid");
			}
			EsMotionSample exact1{};
			exact1.accel = { 1.0f, 0.0f, 0.0f };
			check(es_core_motion_sample_valid(&exact1), "sample gravity 1 valid");
			EsMotionSample exact30{};
			exact30.accel = { 0.0f, 30.0f, 0.0f };
			check(es_core_motion_sample_valid(&exact30), "sample gravity 30 valid");
		}

		// live sample and tilt
		{
			const std::vector<EsMotionCalibration> calibrations = {
				{ { 0.1f, -0.2f, 0.3f }, { 0.0f, 1.0f, 0.0f } },
				{ { -2.5f, 0.0f, 1e-7f }, { 0.6f, 0.8f, 0.0f } },
				{ { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },   // invalid neutral
				{ { 0.0f, 0.0f, 0.0f }, { 0.5f, 0.0f, 0.0f } },   // invalid length
				{ { 0.0f, 0.0f, 0.0f }, { 1.5f, 0.0f, 0.0f } },   // invalid length
				{ { std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } },
				{ { 0.0f, 0.0f, 0.0f }, { std::numeric_limits<float>::infinity(), 1.0f, 0.0f } },
				{ { 0.0f, 0.0f, 0.0f }, { 0.7f, -0.7f, 0.1f } },   // valid non-unit
			};
			std::vector<EsMotionSample> samples = {
				{ { 0.0f, 0.0f, 0.0f }, { 0.0f, 9.80665f, 0.0f } },
				{ { 1.1f, 2.2f, 3.3f }, { 0.0f, 9.80665f, 0.0f } },
				{ { -1.0f, -2.0f, -3.0f }, { 5.0f, -3.0f, 2.0f } },
				{ { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
				{ { std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
				{ { 0.0f, 0.0f, 0.0f }, { std::numeric_limits<float>::infinity(), 0.0f, 0.0f } },
				{ { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } },
			};
			for (int i = 0; i < 100; ++i)
			{
				samples.push_back({ { static_cast<float>(below(2000) - 1000) / 100.0f, static_cast<float>(below(2000) - 1000) / 100.0f,
				                        static_cast<float>(below(2000) - 1000) / 100.0f },
				    { static_cast<float>(below(2000) - 1000) / 100.0f, static_cast<float>(below(2000) - 1000) / 100.0f,
				        static_cast<float>(below(2000) - 1000) / 100.0f } });
			}
			for (const EsMotionCalibration& calibration : calibrations)
				for (const EsMotionSample& sample : samples)
					for (bool calibrated : { false, true })
					{
						EsMotionSample expectedSample{};
						if (calibrated)
							es_motion_apply(&calibration, &sample, &expectedSample);
						else
							expectedSample = sample;
						EsMotionSample actualSample = { { 1.0f, 2.0f, 3.0f }, { 4.0f, 5.0f, 6.0f } };
						es_core_motion_live_sample(calibrated, &calibration, &sample, &actualSample);
						check(sameSample(actualSample, expectedSample), "live sample");

						for (bool hasSample : { false, true })
						{
							EsMotionTilt expectedTilt = { 123.0f, 456.0f };
							bool expectedOk = false;
							if (calibrated && hasSample)
								expectedOk = es_motion_tilt(&calibration, &sample, &expectedTilt);
							EsMotionTilt actualTilt = { 123.0f, 456.0f };
							const bool actualOk = es_core_motion_live_tilt(calibrated, hasSample, &calibration, &sample, &actualTilt);
							check(actualOk == expectedOk, "live tilt bool");
							if (expectedOk && actualOk)
								check(sameFloat(actualTilt.right, expectedTilt.right) && sameFloat(actualTilt.down, expectedTilt.down), "live tilt value");
							if (!expectedOk)
								check(actualTilt.right == 123.0f && actualTilt.down == 456.0f, "live tilt leaves out");
						}
					}
		}

		// Calibration session
		{
			uint8_t lastOldResult = 0xEE;
			uint8_t lastNewResult = 0xEE;
			auto update = [&](MotionHarness& now, OldMotionState& old, int device, const EsMotionSample& sample, bool saveSucceeds, const std::string& what)
			{
				uint8_t oldResult = 0xEE;
				uint8_t newResult = 0xEE;
				EsMotionCalibration oldCalibration = { { 1.0f, 2.0f, 3.0f }, { 4.0f, 5.0f, 6.0f } };
				EsMotionCalibration newCalibration = { { 1.0f, 2.0f, 3.0f }, { 4.0f, 5.0f, 6.0f } };
				const bool oldEvent = old.update(device, sample, saveSucceeds, oldResult, oldCalibration);
				const bool newEvent = es_core_motion_update(now.state, device, &sample, &newResult, &newCalibration);
				if (newEvent && newResult == 0)
					es_core_motion_finish_saved(now.state, saveSucceeds);
				lastOldResult = oldResult;
				lastNewResult = newResult;
				check(oldEvent == newEvent, what + " update event");
				if (oldEvent && newEvent)
				{
					check(oldResult == newResult, what + " update result");
					check(sameVec(oldCalibration.gyroBias, newCalibration.gyroBias) &&
					        sameVec(oldCalibration.accelNeutral, newCalibration.accelNeutral),
					    what + " update calibration");
				}
				sameStatus(now, old, what);
			};

			// Complete calibration saved
			{
				MotionHarness now;
				OldMotionState old;
				sameStatus(now, old, "initial");
				es_core_motion_start(now.state, 7);
				old.start(7);
				sameStatus(now, old, "start");
				for (int i = 0; i < 90; ++i)
					update(now, old, 7, makeSample(0, i), true, "still");
				check(lastNewResult == 0, "still result done");
				check(old.stage == 2 && old.samples == 90 && old.target == 90 && old.deviceId == 7, "still stage done");
				update(now, old, 7, makeSample(0, 90), true, "after done");
			}

			// Invalid readings do not count; completion after them still works.
			{
				MotionHarness now;
				OldMotionState old;
				es_core_motion_start(now.state, 8);
				old.start(8);
				for (int i = 0; i < 5; ++i)
				{
					EsMotionSample invalid{};
					invalid.accel = { 0.0f, (i % 2 == 0) ? std::numeric_limits<float>::quiet_NaN() : 0.0f, 0.0f };
					update(now, old, 8, invalid, true, "invalid reading");
				}
				check(old.samples == 0, "invalid readings not counted");
				for (int i = 0; i < 90; ++i)
					update(now, old, 8, makeSample(0, i), true, "after invalid");
				check(lastNewResult == 0 && old.stage == 2, "after invalid stage done");
			}

			// Unstable readings
			{
				MotionHarness now;
				OldMotionState old;
				es_core_motion_start(now.state, 7);
				old.start(7);
				for (int i = 0; i < 90; ++i)
					update(now, old, 7, makeSample(1, i), true, "unstable");
				check(lastNewResult == 2 && old.stage == 3 && old.samples == 90 && old.target == 90, "unstable result");
				update(now, old, 7, makeSample(0, 90), true, "after unstable");
			}

			// Opposite directions have a wide variance, so the collector reports Unstable before its mean is used.
			{
				MotionHarness now;
				OldMotionState old;
				es_core_motion_start(now.state, 9);
				old.start(9);
				for (int i = 0; i < 90; ++i)
					update(now, old, 9, makeSample(2, i), true, "opposite directions");
				check(lastNewResult == 2 && old.stage == 3 && old.samples == 90 && old.target == 90, "opposite directions unstable result");
			}

			// Save failure after a done collection
			{
				MotionHarness now;
				OldMotionState old;
				es_core_motion_start(now.state, 10);
				old.start(10);
				for (int i = 0; i < 90; ++i)
					update(now, old, 10, makeSample(0, i), false, "save failure");
				check(lastNewResult == 0 && old.stage == 4, "save failure stage");
			}

			// Rebuild and cancel in each stage
			{
				MotionHarness now;
				OldMotionState old;
				es_core_motion_rebuild(now.state);
				old.rebuild();
				sameStatus(now, old, "rebuild idle");
				es_core_motion_cancel(now.state);
				old.cancel();
				sameStatus(now, old, "cancel idle");

				es_core_motion_start(now.state, 4);
				old.start(4);
				for (int i = 0; i < 3; ++i)
					update(now, old, 4, makeSample(0, i), true, "before rebuild");
				es_core_motion_rebuild(now.state);
				old.rebuild();
				sameStatus(now, old, "rebuild running");
				check(old.stage == 4 && old.samples == 0 && old.target == 90 && old.deviceId == 4, "rebuild running fields");
				update(now, old, 4, makeSample(0, 3), true, "after rebuild");
				es_core_motion_cancel(now.state);
				old.cancel();
				sameStatus(now, old, "cancel failed");
				es_core_motion_rebuild(now.state);
				old.rebuild();
				sameStatus(now, old, "rebuild failed");

				es_core_motion_start(now.state, 5);
				old.start(5);
				for (int i = 0; i < 2; ++i)
					update(now, old, 5, makeSample(0, i), true, "before cancel");
				es_core_motion_cancel(now.state);
				old.cancel();
				sameStatus(now, old, "cancel running");
				check(old.stage == 0 && old.deviceId == 0 && old.samples == 0 && old.target == 0, "cancel running fields");

				es_core_motion_start(now.state, 3);
				old.start(3);
				for (int i = 0; i < 90; ++i)
					update(now, old, 3, makeSample(0, i), true, "done before cancel");
				check(old.stage == 2, "done before cancel stage");
				es_core_motion_cancel(now.state);
				old.cancel();
				sameStatus(now, old, "cancel done");
				check(old.stage == 2, "cancel done keeps status");
			}

			// drop_collector_for, clear_status and wrong device
			{
				MotionHarness now;
				OldMotionState old;
				es_core_motion_start(now.state, 4);
				old.start(4);
				for (int i = 0; i < 2; ++i)
					update(now, old, 4, makeSample(0, i), true, "before drop");
				es_core_motion_drop_collector_for(now.state, 5);
				old.dropCollectorFor(5);
				sameStatus(now, old, "drop other");
				update(now, old, 4, makeSample(0, 2), true, "after drop other");
				check(old.samples == 3, "drop other keeps collector");
				es_core_motion_drop_collector_for(now.state, 4);
				old.dropCollectorFor(4);
				sameStatus(now, old, "drop same");
				update(now, old, 4, makeSample(0, 3), true, "after drop same");
				check(old.samples == 3 && old.stage == 1, "drop same keeps status");
				es_core_motion_clear_status(now.state, 5);
				old.clearStatus(5);
				sameStatus(now, old, "clear other");
				update(now, old, 4, makeSample(0, 4), true, "wrong device");
				es_core_motion_clear_status(now.state, 4);
				old.clearStatus(4);
				sameStatus(now, old, "clear same");
				check(old.stage == 0, "clear same resets status");
				update(now, old, 4, makeSample(0, 5), true, "after clear");

				// start replaces a running calibration
				es_core_motion_start(now.state, 1);
				old.start(1);
				for (int i = 0; i < 2; ++i)
					update(now, old, 1, makeSample(0, i), true, "before restart");
				es_core_motion_start(now.state, 2);
				old.start(2);
				sameStatus(now, old, "restart");
				update(now, old, 1, makeSample(0, 2), true, "old device after restart");
				update(now, old, 2, makeSample(0, 3), true, "new device after restart");
				check(old.samples == 1 && old.deviceId == 2, "restart keeps new device");
			}

			// Random state machine sequences
			const std::vector<int> deviceIds = { -2, -1, 0, 1, 2, 3, 7, 42, std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
			for (int round = 0; round < 250; ++round)
			{
				MotionHarness now;
				OldMotionState old;
				int pattern = 0;
				int call = 0;
				for (int step = 0; step < 120; ++step)
				{
					const int action = below(100);
					if (action < 4)
					{
						const int device = one(deviceIds);
						es_core_motion_start(now.state, device);
						old.start(device);
						pattern = below(5);
						call = 0;
					}
					else if (action < 10)
					{
						es_core_motion_rebuild(now.state);
						old.rebuild();
					}
					else if (action < 16)
					{
						es_core_motion_cancel(now.state);
						old.cancel();
					}
					else if (action < 23)
					{
						const int device = one(deviceIds);
						es_core_motion_drop_collector_for(now.state, device);
						old.dropCollectorFor(device);
					}
					else if (action < 30)
					{
						const int device = one(deviceIds);
						es_core_motion_clear_status(now.state, device);
						old.clearStatus(device);
					}
					else
					{
						const int device = yes() ? old.deviceId : one(deviceIds);
						update(now, old, device, makeSample(pattern, call++), yes(), "random motion");
					}
					sameStatus(now, old, "random motion step");
				}
			}
		}

		es_core_motion_free(nullptr);
	}

	void testGuns()
	{
		// es_core_gun_key_action
		{
			const std::vector<int> codes = { OLD_KEY_CONFIG, OLD_BTN_LEFT, OLD_BTN_RIGHT, OLD_BTN_MIDDLE, OLD_BTN_1,
				OLD_BTN_5, OLD_BTN_6, OLD_BTN_7, OLD_BTN_8, 0, -1, 200, 0x100, 0x102, 0x109, 0x113,
				std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
			const std::vector<int> values = { -3, -1, 0, 1, 2, std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
			for (int code : codes)
				for (int value : values)
				{
					const OldGunKey expected = oldGunKeyAction(code, value);
					const EsCoreGunKey actual = es_core_gun_key_action(code, value);
					check(static_cast<int>(actual.action) == expected.action && actual.pressed == expected.pressed,
					    "gun key action " + std::to_string(code) + " " + std::to_string(value));
				}
			for (int i = 0; i < 1000; ++i)
			{
				const int code = static_cast<int32_t>(generator());
				const int value = static_cast<int32_t>(generator());
				const OldGunKey expected = oldGunKeyAction(code, value);
				const EsCoreGunKey actual = es_core_gun_key_action(code, value);
				check(static_cast<int>(actual.action) == expected.action && actual.pressed == expected.pressed, "gun key random");
			}
		}

		// es_core_gun_button_events, exhaustive pair of states and truncated capacities
		{
			auto maskButtons = [](int mask)
			{
				return EsCoreGunButtons{ (mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0, (mask & 8) != 0, (mask & 16) != 0, (mask & 32) != 0 };
			};
			for (int beforeMask = 0; beforeMask < 64; ++beforeMask)
				for (int afterMask = 0; afterMask < 64; ++afterMask)
				{
					const EsCoreGunButtons before = maskButtons(beforeMask);
					const EsCoreGunButtons after = maskButtons(afterMask);
					const std::vector<EsCoreGunButtonEvent> expected = oldGunButtonEvents(before, after);
					EsCoreGunButtonEvent out[6];
					for (auto& event : out)
						event = { 999, true };
					const size_t count = es_core_gun_button_events(&before, &after, out, 6);
					check(count == expected.size(), "gun button events count");
					for (size_t i = 0; i < expected.size() && i < count; ++i)
						check(out[i].code == expected[i].code && out[i].pressed == expected[i].pressed, "gun button event");
					for (size_t i = count; i < 6; ++i)
						check(out[i].code == 999 && out[i].pressed, "gun button event leaves extra");
				}
			for (int round = 0; round < 1000; ++round)
			{
				const EsCoreGunButtons before = maskButtons(below(64));
				const EsCoreGunButtons after = maskButtons(below(64));
				const std::vector<EsCoreGunButtonEvent> expected = oldGunButtonEvents(before, after);
				const size_t capacity = below(7);
				EsCoreGunButtonEvent out[6];
				for (auto& event : out)
					event = { 999, true };
				const size_t count = es_core_gun_button_events(&before, &after, capacity == 0 ? nullptr : out, capacity);
				check(count == expected.size(), "gun button events truncated count");
				for (size_t i = 0; i < 6; ++i)
				{
					if (i < capacity && i < expected.size())
						check(out[i].code == expected[i].code && out[i].pressed == expected[i].pressed, "gun button event truncated written");
					else
						check(out[i].code == 999 && out[i].pressed, "gun button event truncated untouched");
				}
			}
		}

		// es_core_gun_normalized_position
		{
			const std::vector<int> values = { std::numeric_limits<int32_t>::min(), -32768, -10, -5, -1, 0, 1, 5, 10, 32767,
				std::numeric_limits<int32_t>::max(), 12345 };
			const std::vector<std::pair<int, int>> ranges = {
				{ 0, 10 },
				{ -10, 10 },
				{ 10, -10 },
				{ 0, -10 },
				{ 5, 5 },
				{ 0, 0 },
				{ -1, 1 },
				{ std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() },
				{ std::numeric_limits<int32_t>::max(), std::numeric_limits<int32_t>::min() },
				{ -5, std::numeric_limits<int32_t>::max() },
				{ std::numeric_limits<int32_t>::min(), 0 },
			};
			for (int value : values)
				for (const auto& [minimum, maximum] : ranges)
				{
					const float actual = es_core_gun_normalized_position(value, minimum, maximum);
					const float expected = oldNormalizedPosition(value, minimum, maximum);
					check(sameFloat(actual, expected), "gun normalized position " + std::to_string(value) + " " + std::to_string(minimum) + " " + std::to_string(maximum));
				}
			for (int i = 0; i < 5000; ++i)
			{
				const int value = static_cast<int32_t>(generator());
				const int minimum = static_cast<int32_t>(generator());
				const int maximum = static_cast<int32_t>(generator());
				check(sameFloat(es_core_gun_normalized_position(value, minimum, maximum), oldNormalizedPosition(value, minimum, maximum)),
				    "gun normalized position random");
			}
		}

		// es_core_gun_position_changed
		{
			const std::vector<float> numbers = { -std::numeric_limits<float>::infinity(), -1.0f, -0.01f, -0.0f, 0.0f, 0.0099f, 0.01f,
				0.0101f, 0.25f, 0.5f, 0.9f, 1.0f, std::numeric_limits<float>::infinity(),
				std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::max() };
			for (int i = 0; i < 8000; ++i)
			{
				const float bx = one(numbers);
				const float by = one(numbers);
				const float ax = one(numbers);
				const float ay = one(numbers);
				const float tolerance = one(numbers);
				const bool expected = oldGunPositionChanged(bx, by, ax, ay, tolerance);
				const bool actual = es_core_gun_position_changed(bx, by, ax, ay, tolerance);
				check(actual == expected, "gun position changed");
			}
			check(!es_core_gun_position_changed(0.5f, 0.5f, 0.51f, 0.5f, 0.01f), "gun position tolerance boundary");
			check(es_core_gun_position_changed(0.5f, 0.5f, 0.52f, 0.5f, 0.01f), "gun position moves x");
			check(es_core_gun_position_changed(0.5f, 0.5f, 0.5f, 0.4f, 0.01f), "gun position moves y");
		}

		// es_core_gun_tick_elapsed
		{
			const std::vector<uint64_t> nows = { 0, 1, 999, 1000, 5000, 5001, 6000, 6001,
				std::numeric_limits<uint64_t>::max(), std::numeric_limits<uint64_t>::max() - 4999, std::numeric_limits<uint64_t>::max() - 5000 };
			const std::vector<int32_t> lastTicks = { 0, 1, -1, -5000, -5001, 1000, 1001, 5001,
				std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };
			for (uint64_t now : nows)
				for (int32_t last : lastTicks)
					for (bool calibrating : { false, true })
					{
						const bool expected = oldGunTickElapsed(now, last, calibrating);
						const bool actual = es_core_gun_tick_elapsed(now, last, calibrating);
						check(actual == expected, "gun tick elapsed " + std::to_string(now) + " " + std::to_string(last));
					}
			for (int i = 0; i < 5000; ++i)
			{
				const uint64_t now = static_cast<uint64_t>(generator()) * 1000003ULL;
				const int32_t last = static_cast<int32_t>(generator());
				const bool calibrating = yes();
				check(es_core_gun_tick_elapsed(now, last, calibrating) == oldGunTickElapsed(now, last, calibrating),
				    "gun tick elapsed random");
			}
			check(es_core_gun_tick_elapsed(1000, 0, false), "gun tick last 0");
			check(!es_core_gun_tick_elapsed(1000, 0, true), "gun tick calibrating");
			check(!es_core_gun_tick_elapsed(6000, 1000, false), "gun tick 5000");
			check(es_core_gun_tick_elapsed(6001, 1000, false), "gun tick 5001");
		}
	}

	void testPowerSaver()
	{
		const std::string nonUtf8Behavior("random\xFFvideo", 12);
		const std::vector<std::string> modeNames = { "disabled", "instant", "enhanced", "default", "", "Disabled", "instant ", "enhanced\xFF" };
		const std::vector<std::string> behaviors = { "dim", "black", "random video", "slideshow", "suspend", "", nonUtf8Behavior };
		const std::vector<int32_t> times = { 0, 1, -1, 40, 200, 3000, 10000, 60000, 300000,
			std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() };

		// Fixed initial state and each rule.
		{
			PowerHarness now;
			OldPowerSaver old;
			comparePower(now, old, "power initial");
			check(es_core_power_get_mode(now.saver) == -1 && es_core_power_get_timeout(now.saver) == 40, "power default mode timeout");

			now.setState(true, true);
			old.setState(true, true);
			comparePower(now, old, "power init state");
			check(es_core_power_get_state(now.saver) && !es_core_power_wants_refresh_event(now.saver) && now.pushes == 1, "power init pushed");

			now.updateMode("enhanced", "random video", 60000, 30000, 9000);
			old.updateMode("enhanced", "random video", 60000, 30000, 9000);
			comparePower(now, old, "power mode enhanced");
			check(es_core_power_get_mode(now.saver) == 3000 && es_core_power_get_timeout(now.saver) == 57000, "power enhanced timeouts");

			now.pushRefreshEvent();
			old.pushRefreshEvent();
			comparePower(now, old, "power push already pushed");
			now.resetRefreshEvent();
			old.resetRefreshEvent();
			comparePower(now, old, "power reset");
			now.pushRefreshEvent();
			old.pushRefreshEvent();
			comparePower(now, old, "power push after reset");

			now.runningScreenSaver(true, true);
			old.runningScreenSaverUpdate(true, true);
			comparePower(now, old, "power screensaver on");
			check(es_core_power_is_screen_saver_active(now.saver) && es_core_power_get_timeout(now.saver) == 27000, "power wakeup timeout");
			now.runningScreenSaver(false, true);
			old.runningScreenSaverUpdate(false, true);
			comparePower(now, old, "power screensaver off");

			now.pause();
			old.pause();
			comparePower(now, old, "power pause");
			check(!es_core_power_get_state(now.saver), "power paused state");
			now.resume(true);
			old.resume(true);
			comparePower(now, old, "power resume");
			check(es_core_power_get_state(now.saver), "power resumed state");

			now.pause();
			old.pause();
			now.pause();
			old.pause();
			now.lock(true, true);
			old.lock(true, true);
			comparePower(now, old, "power lock while paused");
			check(!es_core_power_get_state(now.saver), "power lock paused stays off");
			now.resume(true);
			old.resume(true);
			comparePower(now, old, "power resume one of two");
			now.resume(true);
			old.resume(true);
			comparePower(now, old, "power resume all");
			check(es_core_power_get_state(now.saver), "power resumed all state");
			now.lock(false, true);
			old.lock(false, true);
			comparePower(now, old, "power unlock off");
			check(!es_core_power_get_state(now.saver), "power lock false state");
		}

		// Instant mode: wakeup timeout below mode disables the saver while the screensaver runs.
		{
			PowerHarness now;
			OldPowerSaver old;
			now.updateMode("instant", "dim", 0, 0, 0);
			old.updateMode("instant", "dim", 0, 0, 0);
			comparePower(now, old, "instant mode");
			check(es_core_power_get_mode(now.saver) == 200 && es_core_power_get_timeout(now.saver) == -1, "instant timeouts");
			now.setState(true, true);
			old.setState(true, true);
			check(es_core_power_get_state(now.saver), "instant state on");
			now.runningScreenSaver(true, true);
			old.runningScreenSaverUpdate(true, true);
			comparePower(now, old, "instant screensaver on");
			check(!es_core_power_get_state(now.saver), "instant screensaver disables");
			now.runningScreenSaver(false, true);
			old.runningScreenSaverUpdate(false, true);
			comparePower(now, old, "instant screensaver off");
			check(es_core_power_get_state(now.saver), "instant screensaver enables");
		}

		// Direct mark/reset and return values of set_state
		{
			EsCorePowerSaver* saver = es_core_power_new();
			check(!es_core_power_wants_refresh_event(saver), "power direct fresh wants");
			check(!es_core_power_set_state(saver, false, true), "power direct set false");
			check(!es_core_power_get_state(saver), "power direct state false");
			es_core_power_mark_pushed(saver);
			check(!es_core_power_wants_refresh_event(saver), "power direct mark while off");
			check(es_core_power_set_state(saver, true, true), "power direct set true");
			check(es_core_power_get_state(saver), "power direct state true");
			check(!es_core_power_wants_refresh_event(saver), "power direct marked event wanted no");
			check(!es_core_power_set_state(saver, true, true), "power direct already on");
			es_core_power_reset_refresh_event(saver);
			check(es_core_power_wants_refresh_event(saver), "power direct reset wants");
			// The old setState returned early without pushing and left the event marked as not pushed.
			check(!es_core_power_set_state(saver, true, true), "power direct early return");
			check(es_core_power_wants_refresh_event(saver), "power direct state stays on");
			es_core_power_free(saver);
		}

		// Random sequences
		for (int round = 0; round < 500; ++round)
		{
			PowerHarness now;
			OldPowerSaver old;
			for (int step = 0; step < 80; ++step)
			{
				const int action = below(100);
				const bool enabled = yes();
				if (action < 12)
				{
					const std::string mode = one(modeNames);
					const std::string behavior = one(behaviors);
					const int32_t time = one(times);
					const int32_t video = one(times);
					const int32_t image = one(times);
					now.updateMode(mode, behavior, time, video, image);
					old.updateMode(mode, behavior, time, video, image);
				}
				else if (action < 20)
				{
					const std::string behavior = one(behaviors);
					const int32_t time = one(times);
					const int32_t video = one(times);
					const int32_t image = one(times);
					now.updateTimeouts(behavior, time, video, image);
					old.updateTimeouts(behavior, time, video, image);
				}
				else if (action < 32)
				{
					const bool state = yes();
					now.setState(state, enabled);
					old.setState(state, enabled);
				}
				else if (action < 40)
				{
					now.pushRefreshEvent();
					old.pushRefreshEvent();
				}
				else if (action < 47)
				{
					now.resetRefreshEvent();
					old.resetRefreshEvent();
				}
				else if (action < 56)
				{
					now.pause();
					old.pause();
				}
				else if (action < 66)
				{
					now.resume(enabled);
					old.resume(enabled);
				}
				else if (action < 76)
				{
					const bool state = yes();
					now.lock(state, enabled);
					old.lock(state, enabled);
				}
				else
				{
					const bool active = yes();
					now.runningScreenSaver(active, enabled);
					old.runningScreenSaverUpdate(active, enabled);
				}
				comparePower(now, old, "random power");
			}
		}

		es_core_power_free(nullptr);
	}
}   // namespace

int main()
{
	testInputConfig();
	testInputTextAndPaths();
	testActionButtons();
	testInputManager();
	testMultiStateAndCec();
	testBindables();
	testMotion();
	testGuns();
	testPowerSaver();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
