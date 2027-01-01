#pragma once
#ifndef ES_RUST_INPUT_CONFIG_H
#define ES_RUST_INPUT_CONFIG_H

// Part of es_rust.h: the dialog that configures the inputs of a controller
// (es-utils/src/input_config.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsInputConfig;

	struct EsInputConfigDevice
	{
		int32_t id;
		int32_t buttons;
		int32_t axes;
		int32_t hats;
	};

	struct EsInputConfigInput
	{
		int32_t device;
		int32_t kind;   // InputType
		int32_t id;
		int32_t value;
		bool configured;
	};

	enum class EsInputConfigTitle : uint8_t
	{
		Keyboard,
		Cec,
		Gamepad,   // number: deviceId + 1
	};
	struct EsInputConfigDeviceTitle
	{
		EsInputConfigTitle kind;
		int32_t number;
	};
	EsInputConfigDeviceTitle es_input_config_device_title(int32_t deviceId);
	struct EsInputConfigDialogSize
	{
		float width;
		float height;
	};
	EsInputConfigDialogSize es_input_config_dialog_size(bool fullScreen, int32_t screenWidth, int32_t screenHeight);
	struct EsInputConfigDialogRows
	{
		float title;
		float subtitle1;
		float subtitle2;
		float list;
		float buttons;
	};
	EsInputConfigDialogRows es_input_config_dialog_rows(float title, float subtitle1, float subtitle2, float buttons, float height,
	    float rowHeight);

	struct EsInputConfigRow
	{
		EsText name;
		EsText display;   // to translate with the context "joystick"
		EsText icon;
		bool skippable;
	};
	typedef void (*EsInputConfigAddRow)(void* out, const EsInputConfigRow* row);
	// The rows of the list, in order. The pointers of the texts are valid during the call.
	void es_input_config_rows(const EsInputConfig* config, void* out, EsInputConfigAddRow add);

	// The mappings of the device: InputConfig
	struct EsInputConfigHost
	{
		void* context;
		bool (*mappedAny)(void* context, const EsInputConfigInput* input);
		bool (*isMappedTo)(void* context, EsText name, const EsInputConfigInput* input);
		void (*mapInput)(void* context, EsText name, const EsInputConfigInput* input);
		void (*unmapInput)(void* context, EsText name);
		bool (*getInput)(void* context, EsText name, EsInputConfigInput* input);
		void (*clear)(void* context);
	};

	// A text that ES translates
	enum class EsInputConfigText : uint8_t
	{
		Press,          // "PRESS ANYTHING"
		NotDefined,     // "-NOT DEFINED-"
		AlreadyTaken,   // "ALREADY TAKEN"
		Assigned,       // Input::string() in upper case
		HoldFor,        // ngettext("HOLD FOR %iS TO SKIP", ..., seconds)
	};
	typedef void (*EsInputConfigSay)(void* context, EsInputConfigText text, int32_t seconds, const EsInputConfigInput* input, void* out, EsAppend append);
	struct EsInputConfigTexts
	{
		void* context;
		EsInputConfigSay say;
	};

	struct EsInputConfigRowChange
	{
		size_t row;
		EsText text;
		uint32_t color;
	};
	struct EsInputConfigChanges
	{
		void* out;
		void (*add)(void* out, const EsInputConfigRowChange* change);
	};

	// The list of the rows, which the dialog moves while configuring all of them
	struct EsInputConfigList
	{
		void* context;
		void (*stopScrolling)(void* context);
		int32_t (*moveCursor)(void* context);   // the row after the next one, or -1 at the bottom
	};

	struct EsInputConfigCallbacks
	{
		const EsInputConfigHost* host;
		const EsInputConfigList* list;
		const EsInputConfigTexts* texts;
		const EsInputConfigChanges* changes;
	};

	struct EsInputConfigStatus
	{
		bool configuringRow;
		bool configuringAll;
		bool holdingInput;
		EsInputConfigInput heldInput;
		int32_t heldTime;
		size_t heldInputId;
		size_t allInputsCount;
	};

	// Builds the dialog of a device. reconfigureAll clears its mappings first.
	EsInputConfig* es_input_config_new(EsInputConfigDevice device, bool inverted, EsText okButton, bool reconfigureAll, const EsInputConfigHost* host);
	void es_input_config_free(EsInputConfig* config);
	void es_input_config_initial(const EsInputConfig* config, uint32_t themeColor, const EsInputConfigTexts* texts, const EsInputConfigChanges* changes);
	EsInputConfigStatus es_input_config_status(const EsInputConfig* config);

	struct EsInputConfigInputResult
	{
		bool handled;
		bool stopScrolling;
		bool moveGridCursor;
		bool hasAssigned;
		size_t assignedRow;
		EsInputConfigInput assignedInput;
	};
	// An input on the row `row` of the list. fromTarget: it comes from the device being configured.
	EsInputConfigInputResult es_input_config_input(EsInputConfig* config, size_t row, bool fromTarget, const EsInputConfigInput* input, const EsInputConfigCallbacks* callbacks);

	struct EsInputConfigUpdateResult
	{
		bool moveGridCursor;
	};
	EsInputConfigUpdateResult es_input_config_update(EsInputConfig* config, int32_t delta, uint32_t themeColor, const EsInputConfigCallbacks* callbacks);

	enum class EsInputConfigOk : uint8_t
	{
		Save,
		AskForHotkey,
	};
	EsInputConfigOk es_input_config_ok(const EsInputConfig* config, const EsInputConfigHost* host);
	void es_input_config_use_select(EsInputConfig* config, const EsInputConfigHost* host);
	void es_input_config_disable_hotkey(EsInputConfig* config, const EsInputConfigHost* host);
}

#endif   // ES_RUST_INPUT_CONFIG_H
