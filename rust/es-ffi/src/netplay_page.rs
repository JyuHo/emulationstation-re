//! What the NetPlay page says and how its choices work.

use crate::settings_page::Label;
use crate::text::{sink, Append, Text};
use es_utils::netplay_lobby::Found;
use es_utils::netplay_page::{
    self as page, EntryLayout, Placement, RelayChoice, RelayServer, Rows, SettingChange,
};
use es_utils::theme_page::Shown;
use std::ffi::c_void;

type Say = unsafe extern "C" fn(context: *mut c_void, piece: Label);

/// Gives the pieces of a text to `say`.
///
/// # Safety
/// `say` accepts `context`, and only uses what it gets before it returns.
unsafe fn pieces(context: *mut c_void, say: Say) -> impl FnMut(Shown) {
    // SAFETY: guaranteed by the caller
    move |piece: Shown| unsafe { say(context, piece.into()) }
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_entry_details(
    core: Text,
    version: Text,
    has_file: bool,
    found: Found,
    crc: Text,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (core, version, crc, mut out) =
        unsafe { (core.get(), version.get(), crc.get(), pieces(out, say)) };
    page::entry_details(core, version, has_file, found, crc, &mut out);
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_entry_user(
    user: Text,
    country: Text,
    frontend: Text,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (user, country, frontend, mut out) =
        unsafe { (user.get(), country.get(), frontend.get(), pieces(out, say)) };
    page::entry_user(user, country, frontend, &mut out);
}

/// # Safety
/// The result points to a constant.
#[no_mangle]
pub extern "C" fn es_netplay_lock_sign(has_password: bool, has_watch_password: bool) -> Text {
    Text::from(page::lock_sign(has_password, has_watch_password).as_bytes())
}

#[repr(C)]
pub struct RelayServerView {
    id: Text,
    address: Text,
}

/// # Safety
/// The stored texts are valid.
unsafe fn servers(servers: *const RelayServerView, count: usize) -> Vec<RelayServer> {
    let servers = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(servers, count) }
    };
    // SAFETY: guaranteed by the caller
    servers
        .iter()
        .map(|server| RelayServer {
            // SAFETY: guaranteed by the caller
            id: unsafe { server.id.get() }.to_vec(),
            // SAFETY: guaranteed by the caller
            address: unsafe { server.address.get() }.to_vec(),
        })
        .collect()
}

type AddServer = unsafe extern "C" fn(out: *mut c_void, id: Text, address: Text);

/// Gives the relay servers listed in the XML.
///
/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_relay_servers(xml: Text, out: *mut c_void, add: AddServer) {
    // SAFETY: guaranteed by the caller
    let xml = unsafe { xml.get() };
    for server in page::relay_servers(xml) {
        // SAFETY: guaranteed by the caller
        unsafe {
            add(
                out,
                Text::from(server.id.as_slice()),
                Text::from(server.address.as_slice()),
            )
        }
    }
}

#[repr(C)]
pub struct RelayChoiceView {
    label: Label,
    value: Text,
    selected: bool,
}

impl From<&RelayChoice> for RelayChoiceView {
    fn from(choice: &RelayChoice) -> Self {
        Self {
            label: Shown {
                text: choice.label.as_slice(),
                is_translated: choice.is_translated,
            }
            .into(),
            value: choice.value.as_slice().into(),
            selected: choice.selected,
        }
    }
}

type AddChoice = unsafe extern "C" fn(out: *mut c_void, choice: *const RelayChoiceView);

/// Gives the choices of the relay server. True when the custom address is shown under them.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_relay_menu(
    selected: Text,
    server_list: *const RelayServerView,
    count: usize,
    custom_address: Text,
    out: *mut c_void,
    add: AddChoice,
) -> bool {
    // SAFETY: guaranteed by the caller
    let servers = unsafe { servers(server_list, count) };
    // SAFETY: guaranteed by the caller
    let (selected, custom_address) = unsafe { (selected.get(), custom_address.get()) };
    let (choices, shows_custom) = page::relay_menu(selected, &servers, custom_address);
    for choice in &choices {
        let view = RelayChoiceView::from(choice);
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) }
    }
    shows_custom
}

type SetSetting = unsafe extern "C" fn(out: *mut c_void, key: Text, value: Text);

/// Gives the settings that change when the player chooses a relay server.
///
/// # Safety
/// The texts are valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_relay_change(
    new_relay: Text,
    original_custom: Text,
    backup_custom: Text,
    server_list: *const RelayServerView,
    count: usize,
    out: *mut c_void,
    set: SetSetting,
) {
    // SAFETY: guaranteed by the caller
    let servers = unsafe { servers(server_list, count) };
    // SAFETY: guaranteed by the caller
    let (new_relay, original_custom, backup_custom) =
        unsafe { (new_relay.get(), original_custom.get(), backup_custom.get()) };
    let changes: Vec<SettingChange> =
        page::relay_change(new_relay, original_custom, backup_custom, &servers);
    for change in &changes {
        // SAFETY: guaranteed by the caller
        unsafe {
            set(
                out,
                Text::from(change.key.as_bytes()),
                Text::from(change.value.as_slice()),
            )
        }
    }
}

/// # Safety
/// `shown` points to `count` places.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_cursor_after(
    shown: *const usize,
    count: usize,
    selected: usize,
) -> usize {
    let shown = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(shown, count) }
    };
    page::cursor_after(shown, selected)
}

/// The default port of NetPlay to write in the setting, or nothing when it is already set.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_default_port(setting: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let setting = unsafe { setting.get() };
    page::default_port(setting).into()
}

/// The name of a game of the lobby: the name of its file and its system when it is here, else
/// the name that the host gave.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_entry_name(
    lobby_name: Text,
    has_file: bool,
    file_name: Text,
    system_name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (lobby_name, file_name, system_name) =
        unsafe { (lobby_name.get(), file_name.get(), system_name.get()) };
    let name = page::entry_name(lobby_name, has_file, file_name, system_name);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&name) };
}

/// The size of the parts of a row of the lobby.
#[no_mangle]
pub extern "C" fn es_netplay_entry_layout(
    text_height: f32,
    substring_height: f32,
    details_height: f32,
    has_lock: bool,
) -> EntryLayout {
    page::entry_layout(text_height, substring_height, details_height, has_lock)
}

/// Where the NetPlay page is on the screen.
#[no_mangle]
pub extern "C" fn es_netplay_page_placement(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
) -> Placement {
    page::placement(screen_width, screen_height, full_screen)
}

/// The heights of the rows and of the header of the NetPlay page.
#[no_mangle]
pub extern "C" fn es_netplay_page_rows(
    size_height: f32,
    screen_height: f32,
    title_height: f32,
    subtitle_height: f32,
    buttons_height: f32,
) -> Rows {
    page::rows(
        size_height,
        screen_height,
        title_height,
        subtitle_height,
        buttons_height,
    )
}
