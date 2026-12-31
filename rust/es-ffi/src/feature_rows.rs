//! The options of the emulators in the menus.

use crate::text::{append_to_vec, sink, Append, Text};
use crate::theme_files::Get;
use es_utils::feature_rows::{self, Control};
use std::ffi::c_void;

#[repr(C)]
pub struct Slider {
    from: f32,
    to: f32,
    step: f32,
    default: f32,
    suffix: Text,
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_feature_control(preset: Text) -> Control {
    // SAFETY: guaranteed by the caller
    feature_rows::control(unsafe { preset.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_feature_is_on(control: Control, value: Text) -> bool {
    // SAFETY: guaranteed by the caller
    feature_rows::is_on(control, unsafe { value.get() })
}

#[no_mangle]
pub extern "C" fn es_feature_switch_value(control: Control, is_on: bool, is_auto: bool) -> Text {
    feature_rows::switch_value(control, is_on, is_auto)
        .as_bytes()
        .into()
}

/// 1 for on, 0 for off, and -1 for the value itself.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_feature_shown_as(preset: Text, value: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    let (preset, value) = unsafe { (preset.get(), value.get()) };
    feature_rows::shown_as(preset, value).map_or(-1, i32::from)
}

/// The suffix is a part of the parameters.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_feature_slider(parameters: Text, has_auto: bool) -> Slider {
    // SAFETY: guaranteed by the caller
    let slider = feature_rows::slider(unsafe { parameters.get() }, has_auto);
    Slider {
        from: slider.from,
        to: slider.to,
        step: slider.step,
        default: slider.default,
        suffix: slider.suffix.into(),
    }
}

/// Finds the parts of `mode`. False if it is empty.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_feature_video_mode(mode: Text, id: &mut Text, name: &mut Text) -> bool {
    // SAFETY: guaranteed by the caller
    let Some((found_id, found_name)) = feature_rows::video_mode(unsafe { mode.get() }) else {
        return false;
    };
    *id = found_id.into();
    *name = found_name.into();
    true
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_feature_setting(
    config: Text,
    option: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (config, option, mut out) = unsafe { (config.get(), option.get(), sink(out, append)) };
    out(&feature_rows::setting(config, option));
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_feature_inherited(
    setting: Text,
    value: Text,
    get: Get,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (setting, value, mut out) = unsafe { (setting.get(), value.get(), sink(out, append)) };
    out(&feature_rows::inherited(setting, value, |name| {
        let mut found = Vec::<u8>::new();
        // SAFETY: `append_to_vec` accepts a vector of bytes
        unsafe { get(name.into(), (&raw mut found).cast(), append_to_vec) };
        found
    }));
}

#[repr(C)]
pub struct SummaryChoice {
    name: Text,
    value: Text,
}

#[repr(C)]
pub struct SummaryItem {
    name: Text,
    value: Text,
    preset: Text,
    choices: *const SummaryChoice,
    choice_count: usize,
}

/// Anything in the summary is only valid during the call.
///
/// # Safety
/// The texts, lists and callback are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_feature_summary(
    config: Text,
    items: *const SummaryItem,
    count: usize,
    get: Get,
    on: Text,
    off: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (config, on, off, mut out) =
        unsafe { (config.get(), on.get(), off.get(), sink(out, append)) };
    let entries = if count == 0 {
        &[]
    } else {
        // SAFETY: the caller gives `count` entries
        unsafe { std::slice::from_raw_parts(items, count) }
    };
    let mut names = Vec::with_capacity(entries.len());
    let mut summary = Vec::with_capacity(entries.len());
    for entry in entries {
        let choices = if entry.choice_count == 0 {
            &[]
        } else {
            // SAFETY: the caller gives `choice_count` choices
            unsafe { std::slice::from_raw_parts(entry.choices, entry.choice_count) }
        };
        let mut pairs = Vec::with_capacity(choices.len());
        for choice in choices {
            // SAFETY: guaranteed by the caller
            let (name, value) = unsafe { (choice.name.get(), choice.value.get()) };
            pairs.push((value, name));
        }
        // SAFETY: guaranteed by the caller
        let (name, value, preset) =
            unsafe { (entry.name.get(), entry.value.get(), entry.preset.get()) };
        names.push(pairs);
        summary.push((name, value, preset));
    }
    let items: Vec<_> = summary
        .iter()
        .zip(names.iter())
        .map(
            |(&(name, value, preset), choices)| feature_rows::SummaryItem {
                name,
                value,
                preset,
                choices: choices.clone(),
            },
        )
        .collect();
    let description = feature_rows::summary(
        config,
        &items,
        |name| {
            let mut found = Vec::<u8>::new();
            // SAFETY: `append_to_vec` accepts a vector of bytes
            unsafe { get(name.into(), (&raw mut found).cast(), append_to_vec) };
            found
        },
        on,
        off,
    );
    out(&description);
}

/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_feature_description(
    initial: Text,
    inherited: Text,
    display_name: Text,
    current: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (initial, inherited, display_name, current, mut out) = unsafe {
        (
            initial.get(),
            inherited.get(),
            display_name.get(),
            current.get(),
            sink(out, append),
        )
    };
    out(&feature_rows::description(
        initial,
        inherited,
        display_name,
        current,
    ));
}
