#pragma once
#ifndef ES_RUST_CORE_INPUT_H
#define ES_RUST_CORE_INPUT_H

// Part of es_rust.h: the pure rules and state of the inputs, controllers, bindings, motion sensors and power
// saver (core_input.rs, core_motion.rs, bindings.rs of es-utils, and the hooks in es-ffi/src/core_input.rs).

#include "es_rust_text.h"
#include "es_rust_inputs.h"
#include "es_rust_motion.h"

extern "C"
{
	struct EsCoreInputValue
	{
		int32_t device;
		int32_t kind;   // InputType
		int32_t id;
		int32_t value;
		bool configured;
	};

	// The mappings of one device: InputConfig
	struct EsCoreInputConfig;
	EsCoreInputConfig* es_core_input_config_new();
	void es_core_input_config_free(EsCoreInputConfig* config);
	void es_core_input_config_clear(EsCoreInputConfig* config);
	void es_core_input_config_map(EsCoreInputConfig* config, EsText name, const EsCoreInputValue* input);
	void es_core_input_config_unmap(EsCoreInputConfig* config, EsText name);
	bool es_core_input_config_get(const EsCoreInputConfig* config, EsText name, EsCoreInputValue* out);
	bool es_core_input_config_is_configured(const EsCoreInputConfig* config);
	bool es_core_input_config_is_mapped_to(const EsCoreInputConfig* config, EsText name, const EsCoreInputValue* input, bool reversedAxis);
	bool es_core_input_config_is_mapped_like(const EsCoreInputConfig* config, EsText name, const EsCoreInputValue* input);
	void es_core_input_config_mapped_to(const EsCoreInputConfig* config, const EsCoreInputValue* input, void* out, EsAppend append);
	void es_core_input_config_each(const EsCoreInputConfig* config, void* out, void (*add)(void* out, EsText name, const EsCoreInputValue* input));

	// Input::getHatDir and Input::string
	EsText es_core_input_hat_direction(int32_t value);
	void es_core_input_text(const EsCoreInputValue* input, EsText keyName, EsText cecName, void* out, EsAppend append);
	EsText es_core_sort_device_path(EsText parent, EsText path);

	// InputConfig button labels and action buttons
	struct EsCoreActionButtons
	{
		char ok;     // 'a' or 'b'
		char back;
	};
	EsCoreActionButtons es_core_action_buttons(bool invertButtons, bool invertedBuild);
	bool es_core_button_is_a_south(bool invertButtons, bool invertedBuild);

	// InputManager helpers
	size_t es_core_default_gun_mapping_count();
	bool es_core_default_gun_mapping(size_t index, EsText* name, int32_t* code);
	void es_core_fallback_device_path(int32_t index, EsText guid, void* out, EsAppend append);
	void es_core_axis_initial_key(int32_t axis, EsText guid, void* out, EsAppend append);
	bool es_core_battery_target_matches(EsText configPath, EsText configGuid, EsText device, EsText devicePath);
	int32_t es_core_configured_device_count(const uint8_t* joysticks, size_t count, bool keyboard, bool cec);
	// EsCoreConfigStep
	enum EsCoreConfigStep : uint8_t
	{
		ES_CORE_CONFIG_USER_EXACT,
		ES_CORE_CONFIG_SHARED_EXACT,
		ES_CORE_CONFIG_KEYBOARD_DEFAULTS,
		ES_CORE_CONFIG_BATOCERA,
		ES_CORE_CONFIG_USER_APPROXIMATE,
		ES_CORE_CONFIG_SHARED_APPROXIMATE,
	};
	size_t es_core_config_load_steps(int32_t deviceId, uint8_t* out, size_t capacity);
	int32_t es_core_keyboard_key_id(bool hasConfig, int32_t key, bool isKeypadEnter, void* context,
		bool (*isUsed)(void* context, int32_t key), int32_t (*keyFromScancode)(void* context));

	// MultiStateInput
	EsText es_core_multi_state_button_name(EsText name, EsText ok, EsText back);

	// CECInput names
	EsText es_core_cec_alert_string(uint32_t code);
	EsText es_core_cec_opcode_string(uint32_t code);
	EsText es_core_cec_key_code_string(uint32_t code);


	// BindingManager / BindingObjects
	struct EsCoreBindableValue
	{
		uint8_t kind;   // BindablePropertyType: 0 String, 1 Path, 2 Int, 3 Float, 4 Bool, 5 Bindable, 6 Null
		EsText text;
		int32_t integer;
		double number;
		bool boolean;
	};
	bool es_core_bindable_is_string(const EsCoreBindableValue* value);
	void es_core_bindable_text(const EsCoreBindableValue* value, void* out, EsAppend append);
	bool es_core_bindable_boolean(const EsCoreBindableValue* value);
	int32_t es_core_bindable_integer(const EsCoreBindableValue* value);
	int32_t es_core_bindable_float(const EsCoreBindableValue* value);
	enum EsCoreTemplateKind : uint8_t
	{
		ES_CORE_TEMPLATE_NONE,
		ES_CORE_TEMPLATE_LABEL,
		ES_CORE_TEMPLATE_NUMBER,
	};
	EsCoreTemplateKind es_core_grid_template_property(EsText name, EsText label, float width, float height, EsText* labelOut, float* numberOut);
	int32_t es_core_property_kind(int32_t propertyType);   // EsBoundKind, or -1 for the properties that never bind


	// ControllerMotion calibration session and decisions
	struct EsCoreMotionState;
	EsCoreMotionState* es_core_motion_new();
	void es_core_motion_free(EsCoreMotionState* state);
	void es_core_motion_rebuild(EsCoreMotionState* state);
	void es_core_motion_start(EsCoreMotionState* state, int32_t deviceId);
	void es_core_motion_cancel(EsCoreMotionState* state);
	void es_core_motion_drop_collector_for(EsCoreMotionState* state, int32_t deviceId);
	void es_core_motion_clear_status(EsCoreMotionState* state, int32_t deviceId);
	void es_core_motion_finish_saved(EsCoreMotionState* state, bool saved);
	void es_core_motion_status(const EsCoreMotionState* state, uint8_t* stage, int32_t* deviceId, int32_t* samples, int32_t* target);
	bool es_core_motion_update(EsCoreMotionState* state, int32_t deviceId, const EsMotionSample* sample, uint8_t* result, EsMotionCalibration* calibration);
	bool es_core_motion_sample_valid(const EsMotionSample* sample);
	void es_core_motion_live_sample(bool calibrated, const EsMotionCalibration* calibration, const EsMotionSample* sample, EsMotionSample* out);
	bool es_core_motion_live_tilt(bool calibrated, bool hasSample, const EsMotionCalibration* calibration, const EsMotionSample* sample, EsMotionTilt* out);

	// GunManager rules
	enum EsCoreGunKeyAction : uint8_t
	{
		ES_GUN_NONE,
		ES_GUN_CALIBRATION_START,
		ES_GUN_CALIBRATION_STOP,
		ES_GUN_LEFT,
		ES_GUN_RIGHT,
		ES_GUN_MIDDLE,
		ES_GUN_SELECT,
		ES_GUN_UP,
		ES_GUN_DOWN,
		ES_GUN_LEFT_PAD,
		ES_GUN_RIGHT_PAD,
	};
	struct EsCoreGunKey
	{
		EsCoreGunKeyAction action;
		bool pressed;
	};
	EsCoreGunKey es_core_gun_key_action(int32_t code, int32_t value);
	struct EsCoreGunButtons
	{
		bool up;
		bool down;
		bool left;
		bool right;
		bool start;
		bool select;
	};
	struct EsCoreGunButtonEvent
	{
		int32_t code;
		bool pressed;
	};
	size_t es_core_gun_button_events(const EsCoreGunButtons* before, const EsCoreGunButtons* now, EsCoreGunButtonEvent* out, size_t capacity);
	float es_core_gun_normalized_position(int32_t value, int32_t minimum, int32_t maximum);
	bool es_core_gun_position_changed(float beforeX, float beforeY, float afterX, float afterY, float tolerance);
	bool es_core_gun_tick_elapsed(uint64_t now, int32_t lastTick, bool calibrating);

	// PowerSaver
	struct EsCorePowerSaver;
	EsCorePowerSaver* es_core_power_new();
	void es_core_power_free(EsCorePowerSaver* saver);
	bool es_core_power_wants_refresh_event(const EsCorePowerSaver* saver);
	void es_core_power_mark_pushed(EsCorePowerSaver* saver);
	void es_core_power_reset_refresh_event(EsCorePowerSaver* saver);
	bool es_core_power_set_state(EsCorePowerSaver* saver, bool state, bool enabled);
	bool es_core_power_get_state(const EsCorePowerSaver* saver);
	int32_t es_core_power_get_timeout(const EsCorePowerSaver* saver);
	void es_core_power_update_timeouts(EsCorePowerSaver* saver, EsText behavior, int32_t time, int32_t videoTime, int32_t imageTime);
	int32_t es_core_power_get_mode(const EsCorePowerSaver* saver);
	void es_core_power_update_mode(EsCorePowerSaver* saver, EsText name, EsText behavior, int32_t time, int32_t videoTime, int32_t imageTime);
	void es_core_power_pause(EsCorePowerSaver* saver);
	bool es_core_power_resume(EsCorePowerSaver* saver, bool enabled);
	bool es_core_power_lock(EsCorePowerSaver* saver, bool state, bool enabled);
	bool es_core_power_running_screen_saver(EsCorePowerSaver* saver, bool state);
	bool es_core_power_is_screen_saver_active(const EsCorePowerSaver* saver);
}

#endif   // ES_RUST_CORE_INPUT_H
