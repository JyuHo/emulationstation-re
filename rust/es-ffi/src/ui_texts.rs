//! The remaining rules for texts of the interface: plurals, placeholders and joined words.
//! C++ keeps gettext, the components and the objects.

use crate::settings_page::Label;
use crate::text::{append_to_vec, sink, Append, ByValue, Text, Texts as TextList};
use es_utils::challenge_page;
use es_utils::game_details;
use es_utils::inputs;
use es_utils::installer_rows;
use es_utils::key_editor::{self, SignButton};
use es_utils::online_versus;
use es_utils::option_menus;
use es_utils::scraper;
use es_utils::system_navigation::{self, Info, InfoKind};
use es_utils::ui_texts::{Plural, Texts};
use std::ffi::c_void;

/// `EsUiTexts` of `es_rust_ui_texts.h`.
#[repr(C)]
pub struct TextHost {
    context: *mut c_void,
    translate: unsafe extern "C" fn(*mut c_void, Text, bool, *mut c_void, Append),
    plural: unsafe extern "C" fn(*mut c_void, Plural, i32, *mut c_void, Append),
    joystick: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
}

struct Host<'a> {
    host: &'a TextHost,
}

impl Texts for Host<'_> {
    fn translate(&mut self, text: &[u8], is_translated: bool) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback copies the text and `append_to_vec` accepts the vector
        unsafe {
            (self.host.translate)(
                self.host.context,
                text.into(),
                is_translated,
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn plural(&mut self, plural: Plural, count: i32) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback accepts the context and `append_to_vec` accepts the vector
        unsafe {
            (self.host.plural)(
                self.host.context,
                plural,
                count,
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn joystick(&mut self, text: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback accepts the context and `append_to_vec` accepts the vector
        unsafe {
            (self.host.joystick)(
                self.host.context,
                text.into(),
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }
}

fn with_host<R>(texts: &TextHost, run: impl FnOnce(&mut Host) -> R) -> R {
    let mut host = Host { host: texts };
    run(&mut host)
}

/// # Safety
/// `append` accepts `out`.
unsafe fn give(out: *mut c_void, append: Append, text: &[u8]) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(text) }
}

/// Writes the text of a period of a challenge.
///
/// # Safety
/// `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_period_message(
    ByValue(state): ByValue<challenge_page::State>,
    days: i64,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    let text = with_host(texts, |host| {
        challenge_page::period_message(state, days, host)
    });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes what says the end of a run of a challenge.
///
/// # Safety
/// `texts` is valid, and `append` accepts `out`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_challenge_session_message(
    readable: bool,
    saved: bool,
    valid: usize,
    runs: usize,
    timed: bool,
    best: i64,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    let text = with_host(texts, |host| {
        challenge_page::session_message(readable, saved, valid, runs, timed, best, host)
    });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes the description of a run: when and how long, then its reason.
///
/// # Safety
/// The texts are valid, `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_run_message(
    time: Text,
    seconds: Text,
    finished: bool,
    refused: Text,
    sent: bool,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (time, seconds, refused) = unsafe { (time.get(), seconds.get(), refused.get()) };
    let text = with_host(texts, |host| {
        challenge_page::run_message(time, seconds, finished, refused, sent, host)
    });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes the label of a score in the ranking.
///
/// # Safety
/// `player` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_rank_label(
    rank: i64,
    player: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let text = challenge_page::rank_label(rank, unsafe { player.get() });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes how many players wait, with the plural of gettext.
///
/// # Safety
/// `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_waiting_message(
    count: i32,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    let text = with_host(texts, |host| online_versus::waiting_message(count, host));
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes the ping of an opponent and the quality of its connection.
///
/// # Safety
/// `connection` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_opponent_ping_message(
    ping: i32,
    connection: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let text = online_versus::opponent_ping_message(ping, unsafe { connection.get() });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes how many seconds an opponent has left to answer.
///
/// # Safety
/// `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_opponent_seconds_message(
    seconds: i32,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    let text = with_host(texts, |host| {
        online_versus::opponent_seconds_message(seconds, host)
    });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Gives the three lines of the results of a challenge.
///
/// # Safety
/// `rank` and `texts` are valid, `add` accepts `out`, and it copies its texts before returning.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_online_challenge_result_rows(
    timed: bool,
    runs_count: usize,
    first_counts: bool,
    first_score: i64,
    rank: Text,
    texts: &TextHost,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Text, Text),
) {
    // SAFETY: guaranteed by the caller
    let rank = unsafe { rank.get() };
    let rows = with_host(texts, |host| {
        online_versus::challenge_result_rows(
            timed,
            runs_count,
            first_counts,
            first_score,
            rank,
            host,
        )
    });
    for row in rows {
        // SAFETY: guaranteed by the caller; the slices live during the call
        unsafe {
            add(
                out,
                row.label.as_slice().into(),
                row.value.as_slice().into(),
            )
        };
    }
}

/// Writes what the box of the end of a match says after its outcome.
///
/// # Safety
/// `outcome` and `texts` are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_versus_score_message(
    outcome: Text,
    won: u32,
    lost: u32,
    drawn: u32,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let outcome = unsafe { outcome.get() };
    let text = with_host(texts, |host| {
        online_versus::versus_score_message(outcome, won, lost, drawn, host)
    });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes the results of a player in the ranking.
///
/// # Safety
/// `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_ranking_results(
    won: u32,
    lost: u32,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    let text = with_host(texts, |host| {
        online_versus::ranking_results_message(won, lost, host)
    });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes the place of a player in the ranking, or the matches missing for one.
///
/// # Safety
/// `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_ranking_place(
    place: u32,
    missing: u32,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    let text = with_host(texts, |host| {
        online_versus::ranking_place_message(place, missing, host)
    });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes the points of a player in the ranking.
///
/// # Safety
/// `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_ranking_points(
    rating: i32,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    let text = with_host(texts, |host| {
        online_versus::ranking_points_message(rating, host)
    });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// The label of the empty lists of the installers.
#[no_mangle]
pub extern "C" fn es_installer_empty_label() -> Label {
    installer_rows::empty_text().into()
}

/// What the removal of a theme says.
///
/// # Safety
/// The texts are valid, and `say` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_remove_text(
    name: Text,
    error: Text,
    code: i32,
    context: *mut c_void,
    say: unsafe extern "C" fn(*mut c_void, Label),
) {
    // SAFETY: guaranteed by the caller
    let (name, error) = unsafe { (name.get(), error.get()) };
    // SAFETY: guaranteed by the caller
    let mut out = move |piece: es_utils::theme_page::Shown| {
        // SAFETY: guaranteed by the caller; the callback copies the text during the call
        unsafe { say(context, piece.into()) }
    };
    installer_rows::theme_remove_text(name, error, code, &mut out);
}

/// Writes what says the addition of an item to the download queue.
///
/// # Safety
/// `name` and `texts` are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_installer_queue_message(
    name: Text,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    let text = with_host(texts, |host| installer_rows::queue_message(name, host));
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes the line of a collection of the options of a game.
///
/// # Safety
/// The texts and `texts` are valid, and `append` accepts `out`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_game_collection_entry_message(
    label: Text,
    label_is_translated: bool,
    target: Text,
    target_is_translated: bool,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (label, target) = unsafe { (label.get(), target.get()) };
    let text = with_host(texts, |host| {
        option_menus::collection_entry_message(
            label,
            label_is_translated,
            target,
            target_is_translated,
            host,
        )
    });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// A button of a row of the keyboard mappings.
#[repr(C)]
pub struct KeyButton {
    name: Text,
    label: Text,
    picture: Text,
}

/// `EsUiKeySignsHost` of `es_rust_ui_texts.h`.
#[repr(C)]
pub struct KeySignsHost {
    context: *mut c_void,
    display_name: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    picture: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    joystick: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
}

/// # Safety
/// The callback accepts `context` and writes to `out` through `append`; `append_to_vec` accepts `out`.
unsafe fn collect(
    context: *mut c_void,
    callback: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
    text: &[u8],
) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: guaranteed by the caller
    unsafe {
        callback(context, text.into(), (&raw mut out).cast(), append_to_vec);
    }
    out
}

/// Writes the label and pictures of the buttons of a row of the keyboard mappings.
///
/// # Safety
/// The buttons, their texts and `host` are valid; `append_label` accepts `label_out`, and
/// `add_picture` accepts `pictures_out` and copies its text before returning.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_key_mapping_signs(
    buttons: *const KeyButton,
    count: usize,
    host: &KeySignsHost,
    label_out: *mut c_void,
    append_label: Append,
    pictures_out: *mut c_void,
    add_picture: unsafe extern "C" fn(*mut c_void, Text),
) {
    let buttons = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(buttons, count) }
    };
    let buttons: Vec<SignButton> = buttons
        .iter()
        .map(|button| {
            // SAFETY: the texts are valid during the call
            unsafe {
                SignButton {
                    name: button.name.get(),
                    label: button.label.get(),
                    picture: button.picture.get(),
                }
            }
        })
        .collect();
    let context = host.context;
    let signs = key_editor::signs(
        &buttons,
        |name| {
            // SAFETY: guaranteed by the caller
            unsafe { collect(context, host.display_name, name) }
        },
        |name| {
            // SAFETY: guaranteed by the caller
            unsafe { collect(context, host.picture, name) }
        },
        |text| {
            // SAFETY: guaranteed by the caller
            unsafe { collect(context, host.joystick, text) }
        },
    );
    // SAFETY: guaranteed by the caller
    unsafe { sink(label_out, append_label)(&signs.label) };
    for picture in signs.pictures {
        // SAFETY: guaranteed by the caller
        unsafe { add_picture(pictures_out, picture.as_slice().into()) };
    }
}

/// Writes the label of a player in the page of the controllers.
///
/// # Safety
/// `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_controller_player_title(
    player: i32,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    let text = with_host(texts, |host| inputs::player_title(player, host));
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes the label of the missing pad of a player.
///
/// # Safety
/// `chosen` and `texts` are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_controller_missing_label(
    chosen: Text,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let chosen = unsafe { chosen.get() };
    let text = with_host(texts, |host| inputs::missing_pad_label(chosen, host));
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes what the page of the scraper accounts says.
///
/// # Safety
/// `configured` points to `count` bytes, `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_accounts_state(
    configured: *const u8,
    count: usize,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    let configured = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(configured, count) }
    };
    let text = with_host(texts, |host| scraper::accounts_state(configured, host));
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes the information about a system. `kind` is an `EsSystemsInfoKind`; an unknown one writes nothing.
///
/// # Safety
/// `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_systems_information_text(
    kind: u8,
    count: i32,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    let kind = match kind {
        0 => InfoKind::Configuration,
        1 => InfoKind::Count,
        2 => InfoKind::Collections,
        3 => InfoKind::Items,
        4 => InfoKind::Games,
        _ => return,
    };
    let info = Info { kind, count };
    let text = with_host(texts, |host| {
        system_navigation::information_text(info, host)
    });
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}

/// Writes the description of a folder: how many games it has and the first ones.
///
/// # Safety
/// `names` is valid, `texts` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_folder_description(
    names: TextList,
    texts: &TextHost,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let names = unsafe { names.get() };
    let text = with_host(texts, |host| game_details::folder_description(&names, host));
    // SAFETY: guaranteed by the caller
    unsafe { give(out, append, &text) };
}
