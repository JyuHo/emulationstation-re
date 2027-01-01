//! Pure rules of the system API: the screen backlight and the name of the application.

use crate::text::{sink, Append, Text, Texts};
use es_utils::api_system;
use es_utils::xml_tree::Tree;
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_brightness_percent(value: i32, max: i32) -> i32 {
    api_system::screen_percent(value, max)
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_brightness_value(
    percent: i32,
    max: i32,
    out: *mut c_void,
    append: Append,
) -> bool {
    match api_system::screen_value(percent, max) {
        Some(value) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&value) };
            true
        }
        None => false,
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_application_name(
    about_info: Text,
    version: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (about_info, version) = unsafe { (about_info.get(), version.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&api_system::application_name(about_info, version)) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_version_text(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let version = api_system::version_text(unsafe { text.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&version) }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub extern "C" fn es_api_free_space_info(used: u64, total: u64, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&api_system::free_space_info(used, total)) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_hosts_name(setting: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let name = api_system::hosts_name(unsafe { setting.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&name) }
}

#[repr(C)]
pub struct ApiPair {
    first: Text,
    second: Text,
}

/// # Safety
/// The pairs are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_shader_list(
    pairs: *const ApiPair,
    count: usize,
    out: *mut c_void,
    add: Append,
) {
    let pairs = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(pairs, count) }
    };
    let values: Vec<(&[u8], &[u8])> = pairs
        .iter()
        // SAFETY: guaranteed by the caller
        .map(|pair| unsafe { (pair.first.get(), pair.second.get()) })
        .collect();
    let names = api_system::shader_names(&values);
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for name in &names {
        add(name);
    }
}

/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_media_list(
    files: Texts,
    extension: Text,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let values = unsafe { files.get() };
    // SAFETY: guaranteed by the caller
    let extension = unsafe { extension.get() };
    let names = api_system::media_names(&values, extension);
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for name in &names {
        add(name);
    }
}

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub extern "C" fn es_api_script_executables(script: i32, out: *mut c_void, add: Append) {
    let names = api_system::script_executables(script);
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for name in &names {
        add(name);
    }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_themes_url(setting: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let setting = unsafe { setting.get() };
    let url = api_system::themes_url(setting);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&url) }
}

/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_theme_folder_names(
    theme_name: Text,
    url: Text,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let (theme_name, url) = unsafe { (theme_name.get(), url.get()) };
    let names = api_system::theme_folder_names(theme_name, url);
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for name in &names {
        add(name);
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_theme_install_folder(
    user: Text,
    themes: Text,
    media: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (user, themes, media) = unsafe { (user.get(), themes.get(), media.get()) };
    let folder = api_system::theme_install_folder(user, themes, media);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&folder) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_theme_extracted_folder(
    base: Text,
    theme_file_name: Text,
    branch: Text,
    with_branch: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (base, theme_file_name, branch) =
        unsafe { (base.get(), theme_file_name.get(), branch.get()) };
    let folder = api_system::theme_extracted_folder(base, theme_file_name, branch, with_branch);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&folder) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_theme_uninstall_folder(
    install_folder: Text,
    theme_file_name: Text,
    with_master: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (install_folder, theme_file_name) =
        unsafe { (install_folder.get(), theme_file_name.get()) };
    let folder = api_system::theme_uninstall_folder(install_folder, theme_file_name, with_master);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&folder) }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_api_wifi_needs_connect(ssid: Text, connected: Text) -> bool {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let (ssid, connected) = unsafe { (ssid.get(), connected.get()) };
    api_system::wifi_needs_connect(ssid, connected)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_api_led_colors_allowed(
    mode: Text,
    red: i32,
    green: i32,
    blue: i32,
) -> bool {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let mode = unsafe { mode.get() };
    api_system::led_colors_allowed(mode, red, green, blue)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_api_led_enabled(setting: Text) -> bool {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let setting = unsafe { setting.get() };
    api_system::led_enabled(setting)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_api_led_setting_color(text: Text, color: &mut [i32; 3]) {
    // SAFETY: guaranteed by the caller
    // SAFETY: guaranteed by the caller
    let text = unsafe { text.get() };
    *color = api_system::led_setting_color(text);
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_ip_address(result: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let text = api_system::ip_address(unsafe { result.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_api_ip_connected(address: Text) -> bool {
    // SAFETY: guaranteed by the caller
    api_system::ip_connected(unsafe { address.get() })
}

/// A pad of `batocera-padsinfo`.
#[repr(C)]
pub struct PadData {
    device: Text,
    id: i32,
    name: Text,
    battery: i32,
    status: Text,
    path: Text,
}

/// Gives the `<pad>` children of the root element of an XML document, in order.
///
/// # Safety
/// The document is valid or null, and `add` accepts `out` and copies the texts.
#[no_mangle]
pub unsafe extern "C" fn es_api_pads(
    document: *const Tree,
    root: u32,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, pad: &PadData),
) {
    if document.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    let tree = unsafe { &*document };
    for pad in api_system::pads_info(tree, root) {
        let data = PadData {
            device: pad.device.as_slice().into(),
            id: pad.id,
            name: pad.name.as_slice().into(),
            battery: pad.battery,
            status: pad.status.as_slice().into(),
            path: pad.path.as_slice().into(),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
}

/// The command of an LED effect mode; false for the static colors.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_api_led_mode_command(
    mode: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let mode = unsafe { mode.get() };
    let Some(command) = api_system::led_mode_command(mode) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&command) };
    true
}

/// Whether the mode of the lights runs an effect of the script.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_api_led_mode_effect(mode: Text) -> bool {
    // SAFETY: guaranteed by the caller
    api_system::led_mode_is_effect(unsafe { mode.get() })
}
