#pragma once
#ifndef ES_RUST_UI_MODE_H
#define ES_RUST_UI_MODE_H

// Part of es_rust.h: the UI mode of ES (es-utils/src/ui_mode.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsUIModeController;

	// An input of a pad or of the keyboard, as Input of C++
	struct EsUIModeInput
	{
		int32_t device;
		int32_t kind;   // InputType
		int32_t id;
		int32_t value;
		bool configured;
	};

	// What the controller asks to the settings, the log and the view controller
	struct EsUIModeHost
	{
		void* context;
		void (*passKey)(void* context, void* out, EsAppend append);
		void (*uiMode)(void* context, void* out, EsAppend append);
		bool (*debug)(void* context);
		bool (*forceKiosk)(void* context);
		bool (*forceKid)(void* context);
		bool (*loadEmptySystems)(void* context);
		void (*setUIMode)(void* context, EsText mode);
		void (*saveFile)(void* context);
		void (*reloadAndGoToStart)(void* context);
		void (*logDebug)(void* context, EsText text);
	};

	// The mappings of the device (InputConfig)
	struct EsUIModeInputHost
	{
		void* context;
		bool (*isMappedLike)(void* context, EsText name, const EsUIModeInput* input);
		void (*mappedTo)(void* context, const EsUIModeInput* input, void* out, EsAppend add);
		void (*deviceName)(void* context, void* out, EsAppend append);
		void (*inputText)(void* context, const EsUIModeInput* input, void* out, EsAppend append);
	};

	// Reads the passkey sequence and the current UI mode from the settings
	EsUIModeController* es_ui_mode_controller_new(const EsUIModeHost* host);
	void es_ui_mode_controller_free(EsUIModeController* controller);

	// Reads one input for the passkey sequence. True when it completes it and unlocks the UI mode
	bool es_ui_mode_controller_listen(const EsUIModeController* controller, const EsUIModeHost* host, const EsUIModeInputHost* config, EsUIModeInput input);
	void es_ui_mode_controller_on_setting_changed(const EsUIModeController* controller, const EsUIModeHost* host, EsText name);
	void es_ui_mode_controller_monitor(const EsUIModeController* controller, const EsUIModeHost* host);

	bool es_ui_mode_controller_is_full(const EsUIModeController* controller, const EsUIModeHost* host);
	bool es_ui_mode_controller_is_kid(const EsUIModeController* controller, const EsUIModeHost* host);
	bool es_ui_mode_controller_is_kiosk(const EsUIModeController* controller, const EsUIModeHost* host);
	bool es_ui_mode_controller_load_empty_systems(const EsUIModeController* controller, const EsUIModeHost* host);

	// The current passkey as arrows and letters, separated by commas
	void es_ui_mode_controller_formatted_pass_key(const EsUIModeController* controller, void* out, EsAppend append);
	// The UI modes, in the order of the menu, one by one
	void es_ui_mode_controller_modes(const EsUIModeController* controller, void* out, EsAppend add);

	// The UI mode that the controller keeps, and the progress in the passkey sequence
	void es_ui_mode_controller_current_mode(const EsUIModeController* controller, void* out, EsAppend append);
	size_t es_ui_mode_controller_pass_key_counter(const EsUIModeController* controller);
}

#endif   // ES_RUST_UI_MODE_H
