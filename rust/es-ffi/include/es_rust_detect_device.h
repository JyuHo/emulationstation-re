#pragma once
#ifndef ES_RUST_DETECT_DEVICE_H
#define ES_RUST_DETECT_DEVICE_H

// Part of es_rust.h: what GuiDetectDevice says and does while it waits for a pad
// (es-utils/src/detect_device.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsDetectDevice;

	// A text that ES translates
	enum class EsDetectText : uint8_t
	{
		Welcome,               // "WELCOME"
		ConfigureInput,        // "CONFIGURE INPUT"
		NoGamepads,            // "NO GAMEPADS DETECTED"
		GamepadCount,          // ngettext("%i GAMEPAD DETECTED", "%i GAMEPADS DETECTED", count)
		HoldButton,            // "HOLD A BUTTON ON YOUR DEVICE TO CONFIGURE IT."
		PressEscape,           // "PRESS ESC TO CANCEL."
		PressEscapeOrHotkey,   // "PRESS ESC OR A HOTKEY TO CANCEL."
	};
	// Receives a text to translate, then the number of gamepads for GamepadCount.
	typedef void (*EsDetectSay)(void* context, EsDetectText text, int32_t count, void* out, EsAppend append);
	struct EsDetectTexts
	{
		void* context;
		EsDetectSay say;
	};

	enum class EsDetectPart : uint8_t
	{
		Title,
		DeviceInfo,
		HoldMessage,
		CancelMessage,
	};

	// The parts of the window, in the language of the callbacks
	EsDetectDevice* es_detect_device_new(bool firstRun);
	void es_detect_device_free(EsDetectDevice* device);
	void es_detect_device_text(const EsDetectDevice* device, EsDetectPart part, int32_t numGamepads, const EsDetectTexts* texts, void* out, EsAppend append);
	bool es_detect_device_is_holding(const EsDetectDevice* device);

	struct EsDetectInput
	{
		int32_t device;
		int32_t kind;   // InputType
		int32_t id;
		int32_t value;
		bool isHotkey;   // the hotkey of the device is mapped to it
	};
	struct EsDetectInputResult
	{
		bool handled;
		bool canceled;
		bool textChanged;   // the text of the held device is in textOut
	};
	// `config` identifies the InputConfig of the device; `deviceName` is its name.
	EsDetectInputResult es_detect_device_input(EsDetectDevice* device, uint64_t config, EsText deviceName, EsDetectInput input, void* textOut, EsAppend append);

	struct EsDetectUpdate
	{
		bool holding;
		bool earlyDone;
		bool startConfig;   // the configuration opens for config
		uint32_t color;     // the color of the text of the held device
		uint64_t config;
	};
	// configExists: the file of the input configurations exists; configuredDevices: how many devices it has
	EsDetectUpdate es_detect_device_update(EsDetectDevice* device, int32_t delta, bool configExists, int32_t configuredDevices);

	struct EsDetectDialogSize
	{
		float width;
		float height;
	};
	EsDetectDialogSize es_detect_device_dialog_size(bool fullScreen, int32_t screenWidth, int32_t screenHeight);
	struct EsDetectDialogRows
	{
		float title;
		float message1;
		float message2;
	};
	EsDetectDialogRows es_detect_device_dialog_rows(float title, float message1, float message2);
}

#endif   // ES_RUST_DETECT_DEVICE_H
