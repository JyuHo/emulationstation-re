//! The options of the emulators in the menus.

use crate::text::{append_to_vec, sink, Append, ByValue, Text};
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
pub unsafe extern "C" fn es_feature_is_on(ByValue(control): ByValue<Control>, value: Text) -> bool {
    // SAFETY: guaranteed by the caller
    feature_rows::is_on(control, unsafe { value.get() })
}

#[no_mangle]
pub extern "C" fn es_feature_switch_value(
    ByValue(control): ByValue<Control>,
    is_on: bool,
    is_auto: bool,
) -> Text {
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

/// An option to place in the pages of the features.
#[repr(C)]
pub struct FeatureInfo {
    group: Text,
    submenu: Text,
    preset: Text,
}

#[repr(u8)]
pub enum LayoutKind {
    Group,
    Item,
    Submenu,
}

/// A row of the layout. Its title and items are only valid during the call that gives it.
#[repr(C)]
pub struct LayoutRow {
    kind: LayoutKind,
    has_title: bool,
    is_default: bool,
    title: Text,
    index: usize,
    items: *const usize,
    item_count: usize,
}

/// Gives the layout of the page of the features: the group titles and their rows in order.
///
/// # Safety
/// The list is valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_feature_layout(
    features: *const FeatureInfo,
    count: usize,
    default_group: Text,
    default_only_if_not_first: bool,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &LayoutRow),
) {
    let features_slice = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(features, count) }
    };
    let mut infos = Vec::with_capacity(features_slice.len());
    for feature in features_slice {
        // SAFETY: guaranteed by the caller
        let (group, submenu, preset) = unsafe {
            (
                feature.group.get(),
                feature.submenu.get(),
                feature.preset.get(),
            )
        };
        infos.push(feature_rows::FeatureInfo {
            group,
            submenu,
            preset,
        });
    }
    // SAFETY: guaranteed by the caller
    let default_group = unsafe { default_group.get() };
    for row in feature_rows::layout(&infos, default_group, default_only_if_not_first) {
        // The submenu items must outlive the call to `add`.
        let items_storage: Vec<usize>;
        let built = match row {
            feature_rows::LayoutRow::Group { title, is_default } => LayoutRow {
                kind: LayoutKind::Group,
                has_title: title.is_some(),
                is_default,
                title: title.unwrap_or_default().into(),
                index: 0,
                items: std::ptr::null(),
                item_count: 0,
            },
            feature_rows::LayoutRow::Item(index) => LayoutRow {
                kind: LayoutKind::Item,
                has_title: false,
                is_default: false,
                title: b"".as_slice().into(),
                index,
                items: std::ptr::null(),
                item_count: 0,
            },
            feature_rows::LayoutRow::Submenu { submenu, items } => {
                items_storage = items;
                LayoutRow {
                    kind: LayoutKind::Submenu,
                    has_title: true,
                    is_default: false,
                    title: submenu.into(),
                    index: 0,
                    items: items_storage.as_ptr(),
                    item_count: items_storage.len(),
                }
            }
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &built) };
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::text::Text;
    use std::ffi::c_void;

    unsafe extern "C" fn collect_submenu_items(context: *mut c_void, row: &LayoutRow) {
        if let LayoutKind::Submenu = row.kind {
            // SAFETY: the caller gives a `Vec<usize>` and valid items for the callback
            let out = unsafe { &mut *context.cast::<Vec<usize>>() };
            // SAFETY: the FFI contract keeps the items valid during the callback
            let items = unsafe { std::slice::from_raw_parts(row.items, row.item_count) };
            out.extend_from_slice(items);
        }
    }

    #[test]
    fn submenu_items_stay_valid_during_the_callback() {
        let feature =
            |group: &'static [u8], submenu: &'static [u8], preset: &'static [u8]| FeatureInfo {
                group: Text::from(group),
                submenu: Text::from(submenu),
                preset: Text::from(preset),
            };
        let features = [
            feature(b"group", b"sub", b"preset1"),
            feature(b"group", b"sub", b"preset2"),
            feature(b"group", b"", b"preset3"),
        ];
        let mut items: Vec<usize> = Vec::new();
        // SAFETY: valid pointers and a context accepted by `collect_submenu_items`
        unsafe {
            es_feature_layout(
                features.as_ptr(),
                features.len(),
                Text::from(b"default".as_slice()),
                true,
                (&raw mut items).cast(),
                collect_submenu_items,
            );
        }
        assert_eq!(items, [0, 1]);
    }
}
