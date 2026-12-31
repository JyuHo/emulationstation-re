//! The C interface of the input, controller, binding, motion and power rules moved in the core.

use crate::text::{sink, Append, Text};
use es_utils::bindings::{self, Kind, StoredValue, TemplateProperty};
use es_utils::core_input::{self, Input, InputConfig, KeyboardHost, PowerSaver};
use es_utils::core_motion::{self, GunButtonEvent, GunButtons, MotionState};
use es_utils::motion::{Calibration, Sample, Tilt};
use std::ffi::c_void;

/// `EsCoreInputValue` of `es_rust_core_input.h`.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct InputValue {
    device: i32,
    kind: i32,
    id: i32,
    value: i32,
    configured: bool,
}

impl From<InputValue> for Input {
    fn from(input: InputValue) -> Self {
        Input::new(
            input.device,
            input.kind,
            input.id,
            input.value,
            input.configured,
        )
    }
}

impl From<Input> for InputValue {
    fn from(input: Input) -> Self {
        Self {
            device: input.device,
            kind: input.kind,
            id: input.id,
            value: input.value,
            configured: input.configured,
        }
    }
}

/// Creates the mappings of a device.
#[no_mangle]
pub extern "C" fn es_core_input_config_new() -> *mut InputConfig {
    Box::into_raw(Box::new(InputConfig::default()))
}

/// # Safety
/// `config` comes from `es_core_input_config_new` and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_core_input_config_free(config: *mut InputConfig) {
    if !config.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(config) });
    }
}

/// # Safety
/// `name` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_input_config_clear(config: &mut InputConfig) {
    config.clear();
}

/// # Safety
/// `name` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_input_config_map(
    config: &mut InputConfig,
    name: Text,
    input: &InputValue,
) {
    // SAFETY: guaranteed by the caller
    config.map_input(unsafe { name.get() }, Input::from(*input));
}

/// # Safety
/// `name` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_input_config_unmap(config: &mut InputConfig, name: Text) {
    // SAFETY: guaranteed by the caller
    config.unmap_input(unsafe { name.get() });
}

/// # Safety
/// `name` is valid and `out` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_core_input_config_get(
    config: &InputConfig,
    name: Text,
    out: &mut InputValue,
) -> bool {
    // SAFETY: guaranteed by the caller
    let found = config.get(unsafe { name.get() });
    if let Some(found) = found {
        *out = found.into();
        true
    } else {
        false
    }
}

#[no_mangle]
pub extern "C" fn es_core_input_config_is_configured(config: &InputConfig) -> bool {
    config.is_configured()
}

/// # Safety
/// `name` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_input_config_is_mapped_to(
    config: &InputConfig,
    name: Text,
    input: &InputValue,
    reversed_axis: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    config.is_mapped_to(unsafe { name.get() }, &Input::from(*input), reversed_axis)
}

/// # Safety
/// `name` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_input_config_is_mapped_like(
    config: &InputConfig,
    name: Text,
    input: &InputValue,
) -> bool {
    // SAFETY: guaranteed by the caller
    config.is_mapped_like(unsafe { name.get() }, &Input::from(*input))
}

/// Gives the names mapped to an input, one by one.
///
/// # Safety
/// `input` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_input_config_mapped_to(
    config: &InputConfig,
    input: &InputValue,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    for name in config.mapped_to(&Input::from(*input)) {
        append(&name);
    }
}

/// Gives every mapping to `add`.
///
/// # Safety
/// `add` accepts `out`, and copies the texts during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_input_config_each(
    config: &InputConfig,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Text, &InputValue),
) {
    for (name, input) in config.entries() {
        let input = InputValue::from(*input);
        // SAFETY: guaranteed by the caller
        unsafe { add(out, name.into(), &input) };
    }
}

/// The direction of a hat.
#[no_mangle]
pub extern "C" fn es_core_input_hat_direction(value: i32) -> Text {
    core_input::hat_direction(value).into()
}

/// `Input::string()`, with the names of the key and of the CEC key given by the host.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_input_text(
    input: &InputValue,
    key_name: Text,
    cec_name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (key_name, cec_name) = unsafe { (key_name.get(), cec_name.get()) };
    let text = core_input::input_text(&Input::from(*input), key_name, cec_name);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) };
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_sort_device_path(parent: Text, path: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let (parent, path) = unsafe { (parent.get(), path.get()) };
    core_input::sort_device_path(parent, path).into()
}

/// `EsCoreActionButtons` of `es_rust_core_input.h`.
#[repr(C)]
pub struct ActionButtons {
    ok: u8,
    back: u8,
}

#[no_mangle]
pub extern "C" fn es_core_action_buttons(
    invert_buttons: bool,
    inverted_build: bool,
) -> ActionButtons {
    let (ok, back) = core_input::action_buttons(invert_buttons, inverted_build);
    ActionButtons { ok, back }
}

#[no_mangle]
pub extern "C" fn es_core_button_is_a_south(invert_buttons: bool, inverted_build: bool) -> bool {
    core_input::button_is_a_south(invert_buttons, inverted_build)
}

#[no_mangle]
pub extern "C" fn es_core_default_gun_mapping_count() -> usize {
    core_input::DEFAULT_GUN_MAPPINGS.len()
}

/// # Safety
/// `out` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_core_default_gun_mapping(
    index: usize,
    out: &mut Text,
    code: &mut i32,
) -> bool {
    let Some((name, button)) = core_input::DEFAULT_GUN_MAPPINGS.get(index) else {
        return false;
    };
    *out = (*name).into();
    *code = *button;
    true
}

/// # Safety
/// `guid` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_fallback_device_path(
    index: i32,
    guid: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = core_input::fallback_device_path(index, unsafe { guid.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) };
}

/// # Safety
/// `guid` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_axis_initial_key(
    axis: i32,
    guid: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let key = core_input::axis_initial_key(axis, unsafe { guid.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&key) };
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_battery_target_matches(
    config_path: Text,
    config_guid: Text,
    device: Text,
    device_path: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (config_path, config_guid, device, device_path) = unsafe {
        (
            config_path.get(),
            config_guid.get(),
            device.get(),
            device_path.get(),
        )
    };
    core_input::battery_target_matches(config_path, config_guid, device, device_path)
}

/// Counts configured devices: joysticks, keyboard and CEC.
///
/// # Safety
/// `joysticks` points to `count` readable booleans.
#[no_mangle]
pub unsafe extern "C" fn es_core_configured_device_count(
    joysticks: *const u8,
    count: usize,
    keyboard: bool,
    cec: bool,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let joysticks = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(joysticks, count) }
    };
    let flags: Vec<bool> = joysticks.iter().map(|flag| *flag != 0).collect();
    core_input::configured_device_count(&flags, keyboard, cec)
}

/// Writes the steps of `loadInputConfig` in `out`, up to `capacity`, and returns how many there are.
///
/// # Safety
/// `out` points to `capacity` writable bytes.
#[no_mangle]
pub unsafe extern "C" fn es_core_config_load_steps(
    device_id: i32,
    out: *mut u8,
    capacity: usize,
) -> usize {
    let steps = core_input::config_load_steps(device_id);
    for (place, step) in steps.iter().enumerate().take(capacity) {
        // SAFETY: guaranteed by the caller for `capacity` bytes
        unsafe { out.add(place).write(*step as u8) };
    }
    steps.len()
}

struct KeyboardCallbacks {
    context: *mut c_void,
    is_used: unsafe extern "C" fn(*mut c_void, i32) -> bool,
    key_from_scancode: unsafe extern "C" fn(*mut c_void) -> i32,
}

impl KeyboardHost for KeyboardCallbacks {
    fn is_used(&mut self, key: i32) -> bool {
        // SAFETY: the caller gives a callback that accepts the context
        unsafe { (self.is_used)(self.context, key) }
    }

    fn key_from_scancode(&mut self) -> i32 {
        // SAFETY: the caller gives a callback that accepts the context
        unsafe { (self.key_from_scancode)(self.context) }
    }
}

/// # Safety
/// The callbacks accept `context`.
#[no_mangle]
pub unsafe extern "C" fn es_core_keyboard_key_id(
    has_config: bool,
    key: i32,
    is_keypad_enter: bool,
    context: *mut c_void,
    is_used: unsafe extern "C" fn(*mut c_void, i32) -> bool,
    key_from_scancode: unsafe extern "C" fn(*mut c_void) -> i32,
) -> i32 {
    let mut host = KeyboardCallbacks {
        context,
        is_used,
        key_from_scancode,
    };
    core_input::keyboard_key_id(has_config, key, is_keypad_enter, &mut host)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_multi_state_button_name(name: Text, ok: Text, back: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let (name, ok, back) = unsafe { (name.get(), ok.get(), back.get()) };
    core_input::multi_state_button_name(name, ok, back).into()
}

#[no_mangle]
pub extern "C" fn es_core_cec_alert_string(code: u32) -> Text {
    core_input::cec_alert_string(code).into()
}

#[no_mangle]
pub extern "C" fn es_core_cec_opcode_string(code: u32) -> Text {
    core_input::cec_opcode_string(code).into()
}

#[no_mangle]
pub extern "C" fn es_core_cec_key_code_string(code: u32) -> Text {
    core_input::cec_key_code_string(code).into()
}

/// Creates the state of the power saver.
#[no_mangle]
pub extern "C" fn es_core_power_new() -> *mut PowerSaver {
    Box::into_raw(Box::new(PowerSaver::default()))
}

/// # Safety
/// `saver` comes from `es_core_power_new` and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_core_power_free(saver: *mut PowerSaver) {
    if !saver.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(saver) });
    }
}

#[no_mangle]
pub extern "C" fn es_core_power_wants_refresh_event(saver: &PowerSaver) -> bool {
    saver.wants_refresh_event()
}

#[no_mangle]
pub extern "C" fn es_core_power_mark_pushed(saver: &mut PowerSaver) {
    saver.mark_pushed();
}

#[no_mangle]
pub extern "C" fn es_core_power_reset_refresh_event(saver: &mut PowerSaver) {
    saver.reset_refresh_event();
}

#[no_mangle]
pub extern "C" fn es_core_power_set_state(
    saver: &mut PowerSaver,
    state: bool,
    enabled: bool,
) -> bool {
    saver.set_state(state, enabled)
}

#[no_mangle]
pub extern "C" fn es_core_power_get_state(saver: &PowerSaver) -> bool {
    saver.get_state()
}

#[no_mangle]
pub extern "C" fn es_core_power_get_timeout(saver: &PowerSaver) -> i32 {
    saver.get_timeout()
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_power_update_timeouts(
    saver: &mut PowerSaver,
    behavior: Text,
    time: i32,
    video_time: i32,
    image_time: i32,
) {
    // SAFETY: guaranteed by the caller
    saver.update_timeouts(unsafe { behavior.get() }, time, video_time, image_time);
}

#[no_mangle]
pub extern "C" fn es_core_power_get_mode(saver: &PowerSaver) -> i32 {
    saver.get_mode()
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_power_update_mode(
    saver: &mut PowerSaver,
    name: Text,
    behavior: Text,
    time: i32,
    video_time: i32,
    image_time: i32,
) {
    // SAFETY: guaranteed by the caller
    let (name, behavior) = unsafe { (name.get(), behavior.get()) };
    saver.update_mode(name, behavior, time, video_time, image_time);
}

#[no_mangle]
pub extern "C" fn es_core_power_pause(saver: &mut PowerSaver) {
    saver.pause();
}

#[no_mangle]
pub extern "C" fn es_core_power_resume(saver: &mut PowerSaver, enabled: bool) -> bool {
    saver.resume(enabled)
}

#[no_mangle]
pub extern "C" fn es_core_power_lock(saver: &mut PowerSaver, state: bool, enabled: bool) -> bool {
    saver.lock(state, enabled)
}

#[no_mangle]
pub extern "C" fn es_core_power_running_screen_saver(saver: &mut PowerSaver, state: bool) -> bool {
    saver.running_screen_saver(state)
}

#[no_mangle]
pub extern "C" fn es_core_power_is_screen_saver_active(saver: &PowerSaver) -> bool {
    saver.is_screen_saver_active()
}

/// `EsCoreBindableValue` of `es_rust_core_input.h`: a `BindableProperty` of C++.
#[repr(C)]
pub struct BindableValue {
    kind: u8,
    text: Text,
    integer: i32,
    number: f64,
    boolean: bool,
}

/// # Safety
/// The text of `value` is valid.
unsafe fn stored_value(value: &BindableValue) -> StoredValue {
    match value.kind {
        // String and Path
        0 | 1 => StoredValue::Text(
            // SAFETY: guaranteed by the caller
            unsafe { value.text.get() }.to_vec(),
            value.kind == 1,
        ),
        2 => StoredValue::Integer(value.integer),
        3 => StoredValue::Number(value.number),
        4 => StoredValue::Bool(value.boolean),
        5 => StoredValue::Bindable,
        _ => StoredValue::Null,
    }
}

#[no_mangle]
pub extern "C" fn es_core_bindable_is_string(value: &BindableValue) -> bool {
    // SAFETY: the kind and active field of `value` are valid
    unsafe { stored_value(value) }.is_string()
}

/// # Safety
/// `value` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_bindable_text(
    value: &BindableValue,
    out: *mut c_void,
    append: Append,
) {
    let text = stored_value(value).to_text();
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) };
}

#[no_mangle]
pub extern "C" fn es_core_bindable_boolean(value: &BindableValue) -> bool {
    // SAFETY: the kind and active field of `value` are valid
    unsafe { stored_value(value) }.to_boolean()
}

#[no_mangle]
pub extern "C" fn es_core_bindable_integer(value: &BindableValue) -> i32 {
    // SAFETY: the kind and active field of `value` are valid
    unsafe { stored_value(value) }.to_integer()
}

#[no_mangle]
pub extern "C" fn es_core_bindable_float(value: &BindableValue) -> i32 {
    // SAFETY: the kind and active field of `value` are valid
    unsafe { stored_value(value) }.to_float_integer()
}

#[repr(u8)]
pub enum TemplateKind {
    None,
    Label,
    Number,
}

/// What `GridTemplateBinding::getProperty` answers for a name.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_grid_template_property(
    name: Text,
    label: Text,
    width: f32,
    height: f32,
    label_out: &mut Text,
    number_out: &mut f32,
) -> TemplateKind {
    // SAFETY: guaranteed by the caller
    let (name, label) = unsafe { (name.get(), label.get()) };
    match bindings::grid_template_property(name, label, width, height) {
        Some(TemplateProperty::Label(_)) => {
            // Borrow the label given by the caller for as long as it uses the result; the temporary
            // `value` of `TemplateProperty::Label` would be freed when this arm returns.
            *label_out = label.into();
            TemplateKind::Label
        }
        Some(TemplateProperty::Number(value)) => {
            *number_out = value;
            TemplateKind::Number
        }
        None => TemplateKind::None,
    }
}

/// The kind of a value to compute for a theme property type, or -1 when it cannot depend on what is shown.
#[no_mangle]
pub extern "C" fn es_core_property_kind(property_type: i32) -> i32 {
    match bindings::property_kind(property_type) {
        Some(Kind::Text) => 0,
        Some(Kind::Integer) => 1,
        Some(Kind::Number) => 2,
        Some(Kind::Bool) => 3,
        None => -1,
    }
}

/// Creates the calibration session of the motion sensors.
#[no_mangle]
pub extern "C" fn es_core_motion_new() -> *mut MotionState {
    Box::into_raw(Box::new(MotionState::default()))
}

/// # Safety
/// `state` comes from `es_core_motion_new` and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_core_motion_free(state: *mut MotionState) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

#[no_mangle]
pub extern "C" fn es_core_motion_rebuild(state: &mut MotionState) {
    state.rebuild();
}

#[no_mangle]
pub extern "C" fn es_core_motion_start(state: &mut MotionState, device_id: i32) {
    state.start(device_id);
}

#[no_mangle]
pub extern "C" fn es_core_motion_cancel(state: &mut MotionState) {
    state.cancel();
}

#[no_mangle]
pub extern "C" fn es_core_motion_drop_collector_for(state: &mut MotionState, device_id: i32) {
    state.drop_collector_for(device_id);
}

#[no_mangle]
pub extern "C" fn es_core_motion_clear_status(state: &mut MotionState, device_id: i32) {
    state.clear_status(device_id);
}

#[no_mangle]
pub extern "C" fn es_core_motion_finish_saved(state: &mut MotionState, saved: bool) {
    state.finish_saved(saved);
}

/// Writes the calibration status of the session.
///
/// # Safety
/// The output pointers can be written.
#[no_mangle]
pub unsafe extern "C" fn es_core_motion_status(
    state: &MotionState,
    stage: &mut u8,
    device_id: &mut i32,
    samples: &mut i32,
    target: &mut i32,
) {
    let status = state.status();
    *stage = status.stage as u8;
    *device_id = status.device_id;
    *samples = status.samples;
    *target = status.target;
}

/// Adds a reading to the calibration session. True when the collection is complete: `result` and `calibration` are
/// then written (`calibration` only for a done collection).
///
/// # Safety
/// `sample`, `result` and `calibration` can be read or written.
#[no_mangle]
pub unsafe extern "C" fn es_core_motion_update(
    state: &mut MotionState,
    device_id: i32,
    sample: &Sample,
    result: &mut u8,
    calibration: &mut Calibration,
) -> bool {
    let Some(collected) = state.add_sample(device_id, sample) else {
        return false;
    };
    *result = collected.result as u8;
    if let Some(value) = collected.calibration {
        *calibration = value;
    }
    true
}

#[no_mangle]
pub extern "C" fn es_core_motion_sample_valid(sample: &Sample) -> bool {
    core_motion::sample_valid(sample)
}

#[no_mangle]
pub extern "C" fn es_core_motion_live_sample(
    calibrated: bool,
    calibration: &Calibration,
    sample: &Sample,
    out: &mut Sample,
) {
    *out = core_motion::live_sample(calibrated, calibration, sample);
}

#[no_mangle]
pub extern "C" fn es_core_motion_live_tilt(
    calibrated: bool,
    has_sample: bool,
    calibration: &Calibration,
    sample: &Sample,
    out: &mut Tilt,
) -> bool {
    let Some(tilt) = core_motion::live_tilt(calibrated, has_sample, calibration, sample) else {
        return false;
    };
    *out = tilt;
    true
}

/// `EsCoreGunKey` of `es_rust_core_input.h`.
#[repr(C)]
pub struct GunKey {
    action: u8,
    pressed: bool,
}

#[no_mangle]
pub extern "C" fn es_core_gun_key_action(code: i32, value: i32) -> GunKey {
    let (action, pressed) = core_motion::gun_key_action(code, value);
    GunKey {
        action: action as u8,
        pressed,
    }
}

/// The buttons of a gun that changed, up to `capacity`; returns how many.
///
/// # Safety
/// `out` points to `capacity` writable events.
#[no_mangle]
pub unsafe extern "C" fn es_core_gun_button_events(
    before: &GunButtons,
    now: &GunButtons,
    out: *mut GunButtonEvent,
    capacity: usize,
) -> usize {
    let events = core_motion::gun_button_events(before, now);
    for (place, event) in events.iter().enumerate().take(capacity) {
        // SAFETY: guaranteed by the caller for `capacity` events
        unsafe { out.add(place).write(*event) };
    }
    events.len()
}

#[no_mangle]
pub extern "C" fn es_core_gun_normalized_position(value: i32, minimum: i32, maximum: i32) -> f32 {
    core_motion::normalized_position(value, minimum, maximum)
}

#[no_mangle]
pub extern "C" fn es_core_gun_position_changed(
    before_x: f32,
    before_y: f32,
    after_x: f32,
    after_y: f32,
    tolerance: f32,
) -> bool {
    core_motion::gun_position_changed((before_x, before_y), (after_x, after_y), tolerance)
}

#[no_mangle]
pub extern "C" fn es_core_gun_tick_elapsed(now: u64, last_tick: i32, calibrating: bool) -> bool {
    core_motion::gun_tick_elapsed(now, last_tick, calibrating)
}
