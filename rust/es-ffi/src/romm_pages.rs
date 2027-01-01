//! What the pages and dialogs of `RomM` say.

use crate::settings_page::Label;
use crate::text::{ByValue, Text, Texts};
use es_utils::romm_page::Pairing;
use es_utils::romm_pages as page;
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
/// The text is valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_account_text(
    is_paired: bool,
    username: Text,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (username, mut out) = unsafe { (username.get(), pieces(out, say)) };
    page::account_text(is_paired, username, &mut out);
}

/// # Safety
/// The text is valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_text(state: Text, out: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let (state, mut out) = unsafe { (state.get(), pieces(out, say)) };
    page::sync_text(state, &mut out);
}

/// # Safety
/// `say` accepts `out`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_games_text(count: usize, out: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(out, say) };
    page::games_text(count, &mut out);
}

/// # Safety
/// `say` accepts `out`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_switch_description(
    count: usize,
    is_smart: bool,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(out, say) };
    page::switch_description(count, is_smart, &mut out);
}

/// # Safety
/// `say` accepts `out`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_result(
    downloaded: i32,
    not_available: i32,
    failed: i32,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(out, say) };
    page::bios_result(downloaded, not_available, failed, &mut out);
}

/// # Safety
/// `say` accepts `out`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_all_question(count: usize, out: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(out, say) };
    page::bios_all_question(count, &mut out);
}

/// # Safety
/// `say` accepts `out`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_downloaded_notification(
    count: i32,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(out, say) };
    page::bios_downloaded_notification(count, &mut out);
}

/// # Safety
/// The text is valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_progress(
    file: Text,
    is_firmware: bool,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (file, mut out) = unsafe { (file.get(), pieces(out, say)) };
    page::bios_progress(file, is_firmware, &mut out);
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_conflict(
    game_name: Text,
    count: i32,
    remote_date: Text,
    local_date: Text,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (game_name, remote_date, local_date, mut out) = unsafe {
        (
            game_name.get(),
            remote_date.get(),
            local_date.get(),
            pieces(out, say),
        )
    };
    page::save_conflict_text(game_name, count, remote_date, local_date, &mut out);
}

/// # Safety
/// The text is valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_error(message: Text, out: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let (message, mut out) = unsafe { (message.get(), pieces(out, say)) };
    page::save_error_text(message, &mut out);
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_connection_text(
    reachable: bool,
    version: Text,
    supports_pairing: bool,
    error: Text,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (version, error, mut out) = unsafe { (version.get(), error.get(), pieces(out, say)) };
    page::connection_text(reachable, version, supports_pairing, error, &mut out);
}

/// # Safety
/// The text is valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_pairing_waiting(url: Text, out: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), pieces(out, say)) };
    page::pairing_waiting(url, &mut out);
}

/// # Safety
/// The text is valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_pairing_failed(error: Text, out: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let (error, mut out) = unsafe { (error.get(), pieces(out, say)) };
    page::pairing_failed(error, &mut out);
}

/// # Safety
/// The text is valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_pairing_failure(
    ByValue(pairing): ByValue<Pairing>,
    error: Text,
    out: *mut c_void,
    say: Say,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (error, mut out) = unsafe { (error.get(), pieces(out, say)) };
    page::pairing_failure(pairing, error, &mut out)
}

#[no_mangle]
pub extern "C" fn es_romm_server_change_needs_confirm(is_paired: bool, is_same_url: bool) -> bool {
    page::server_change_needs_confirm(is_paired, is_same_url)
}

#[no_mangle]
pub extern "C" fn es_romm_media_should_follow(is_library: bool, has_changed: bool) -> bool {
    page::media_should_follow(is_library, has_changed)
}

type AddPlace = unsafe extern "C" fn(out: *mut c_void, place: usize);

/// Gives the places of the switches sorted by their label.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_switches_order(labels: Texts, out: *mut c_void, add: AddPlace) {
    // SAFETY: guaranteed by the caller
    let labels = unsafe { labels.get() };
    for place in page::switches_order(&labels) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place) }
    }
}

#[repr(C)]
pub struct State {
    key: Text,
    is_on: bool,
}

type AddKey = unsafe extern "C" fn(out: *mut c_void, key: Text);

/// Gives the keys of a switch list after the page closes.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_switches_with_state(
    keys: Texts,
    states: *const State,
    count: usize,
    wanted: bool,
    out: *mut c_void,
    add: AddKey,
) {
    // SAFETY: guaranteed by the caller
    let keys = unsafe { keys.get() };
    let states = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(states, count) }
    };
    // SAFETY: guaranteed by the caller
    let states: Vec<(&[u8], bool)> = states
        .iter()
        .map(|state| {
            // SAFETY: guaranteed by the caller
            (unsafe { state.key.get() }, state.is_on)
        })
        .collect();
    for key in page::switches_with_state(&keys, &states, wanted) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, Text::from(key.as_slice())) }
    }
}

/// Where the pairing window is on the screen.
#[no_mangle]
pub extern "C" fn es_romm_pairing_placement(
    screen_width: f32,
    screen_height: f32,
    is_small: bool,
) -> page::PairingPlacement {
    page::pairing_placement(screen_width, screen_height, is_small)
}

/// The heights of the rows of the pairing window.
#[no_mangle]
pub extern "C" fn es_romm_pairing_rows(
    size_height: f32,
    title_font_height: f32,
    message_font_height: f32,
    buttons_height: f32,
) -> page::PairingRows {
    page::pairing_rows(
        size_height,
        title_font_height,
        message_font_height,
        buttons_height,
    )
}

/// What is done once a download ends.
#[no_mangle]
pub extern "C" fn es_romm_download_result(success: bool, cancelled: bool) -> page::DownloadResult {
    page::download_result(success, cancelled)
}

/// Whether a token left for another server has to be removed.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_should_clear_token(
    token: Text,
    paired_url: Text,
    base_url: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (token, paired_url, base_url) = unsafe { (token.get(), paired_url.get(), base_url.get()) };
    page::should_clear_token(token, paired_url, base_url)
}
