//! The pages of ES-ONLINE.

use crate::settings_page::Label;
use crate::text::{sink, Append, ByValue, Text};
use es_utils::online_pages as page;
use es_utils::online_pages::{
    Filter, KeyActionInfo, KeyActionKind, KeyUse, Message, PanelKind, ProfileChoice, ProfileMove,
    ProfilePlace,
};
use es_utils::theme_page::Shown;
use std::ffi::c_void;

/// # Safety
/// The result points to a constant.
#[no_mangle]
pub extern "C" fn es_online_avatar_name(avatar: usize) -> Text {
    Text::from(page::avatar_name(avatar).as_bytes())
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_online_avatar_find(name: Text) -> usize {
    // SAFETY: guaranteed by the caller
    page::avatar_find(unsafe { name.get() })
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_avatar_file(name: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&page::avatar_file(name)) }
}

type AddLabel = unsafe extern "C" fn(out: *mut c_void, label: Label);

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_avatar_labels(out: *mut c_void, add: AddLabel) {
    for label in page::AVATAR_LABELS {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, label.into()) }
    }
}

#[no_mangle]
pub extern "C" fn es_online_profile_color(value: i32) -> usize {
    page::profile_color(value)
}

#[no_mangle]
pub extern "C" fn es_online_profile_background(color: usize) -> u32 {
    page::profile_background(color)
}

#[no_mangle]
pub extern "C" fn es_online_profile_color_count() -> usize {
    page::profile_color_count()
}

/// Creates the filter of a page. The games are borrowed during the call.
///
/// # Safety
/// `games` points to `count` valid texts.
#[no_mangle]
pub unsafe extern "C" fn es_online_filter_new(games: *const Text, count: usize) -> *mut Filter {
    let games = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(games, count) }
    };
    let games = games
        .iter()
        .map(|game| {
            // SAFETY: guaranteed by the caller
            unsafe { game.get() }.to_vec()
        })
        .collect();
    Box::into_raw(Box::new(Filter::new(games)))
}

/// # Safety
/// `filter` comes from `es_online_filter_new`.
#[no_mangle]
pub unsafe extern "C" fn es_online_filter_free(filter: *mut Filter) {
    if !filter.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(filter) });
    }
}

#[no_mangle]
pub extern "C" fn es_online_filter_genre_count(filter: &Filter) -> usize {
    filter.genre_count()
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_filter_genre(
    filter: &Filter,
    index: usize,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(filter.genre(index)) }
}

#[no_mangle]
pub extern "C" fn es_online_filter_chosen(filter: &Filter) -> usize {
    filter.chosen()
}

#[no_mangle]
pub extern "C" fn es_online_filter_is_useful(filter: &Filter) -> bool {
    filter.is_useful()
}

/// # Safety
/// `filter` comes from `es_online_filter_new`.
#[no_mangle]
pub unsafe extern "C" fn es_online_filter_choose(filter: &mut Filter, genre: usize) {
    filter.choose(genre);
}

#[no_mangle]
pub extern "C" fn es_online_filter_next(filter: &Filter, step: i32) -> usize {
    filter.next(step)
}

#[no_mangle]
pub extern "C" fn es_online_filter_shows(filter: &Filter, game: usize) -> bool {
    filter.shows(game)
}

type AddGame = unsafe extern "C" fn(out: *mut c_void, game: usize);

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_filter_shown(filter: &Filter, out: *mut c_void, add: AddGame) {
    for game in filter.shown() {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, game) }
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_online_genre_name(genre: Text) -> Label {
    // SAFETY: guaranteed by the caller
    page::genre_name(unsafe { genre.get() }).into()
}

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
pub unsafe extern "C" fn es_online_service_online(
    has_profile: bool,
    name: Text,
    friend_code: Text,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (name, friend_code, mut out) = unsafe { (name.get(), friend_code.get(), pieces(out, say)) };
    page::service_online(has_profile, name, friend_code, &mut out);
}

/// # Safety
/// The text is valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_online_service_challenges(url: Text, out: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), pieces(out, say)) };
    page::service_challenges(url, &mut out);
}

/// # Safety
/// The text is valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_online_service_achievements(
    username: Text,
    enabled: bool,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (username, mut out) = unsafe { (username.get(), pieces(out, say)) };
    page::service_achievements(username, enabled, &mut out);
}

/// # Safety
/// `say` accepts `out`. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_online_service_netplay(enabled: bool, out: *mut c_void, say: Say) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { pieces(out, say) };
    page::service_netplay(enabled, &mut out);
}

/// # Safety
/// The texts are valid. See `pieces`.
#[no_mangle]
pub unsafe extern "C" fn es_online_service_romm(
    url: Text,
    enabled: bool,
    paired: bool,
    username: Text,
    out: *mut c_void,
    say: Say,
) {
    // SAFETY: guaranteed by the caller
    let (url, username, mut out) = unsafe { (url.get(), username.get(), pieces(out, say)) };
    page::service_romm(url, enabled, paired, username, &mut out);
}

#[repr(C)]
pub struct PanelView {
    kind: PanelKind,
    name: Label,
    details: Label,
    color: u32,
}

#[no_mangle]
pub extern "C" fn es_online_home_panel_count() -> usize {
    page::PANELS.len()
}

#[no_mangle]
pub extern "C" fn es_online_home_panel(index: usize) -> PanelView {
    let panel = &page::PANELS[index.min(page::PANELS.len() - 1)];
    PanelView {
        kind: panel.kind,
        name: panel.name.into(),
        details: panel.details.into(),
        color: panel.color,
    }
}

#[no_mangle]
pub extern "C" fn es_online_home_move(cursor: usize, x: i32, y: i32, count: usize) -> usize {
    page::home_move(cursor, x, y, count)
}

/// # Safety
/// `openness` points to `count` floats.
#[no_mangle]
pub unsafe extern "C" fn es_online_home_openness(
    openness: *mut f32,
    count: usize,
    cursor: usize,
    delta: i32,
) {
    if count == 0 {
        return;
    }
    // SAFETY: guaranteed by the caller
    let openness = unsafe { std::slice::from_raw_parts_mut(openness, count) };
    page::home_openness_update(openness, cursor, delta);
}

#[no_mangle]
pub extern "C" fn es_online_profile_initial_place(name_empty: bool) -> ProfilePlace {
    page::profile_initial_place(name_empty)
}

#[no_mangle]
pub extern "C" fn es_online_profile_choose(ByValue(place): ByValue<ProfilePlace>) -> ProfileChoice {
    page::profile_choose(place)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_online_profile_after_name(
    cleaned: Text,
    ByValue(place): ByValue<ProfilePlace>,
) -> ProfilePlace {
    // SAFETY: guaranteed by the caller
    page::profile_after_name(unsafe { cleaned.get() }, place)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_online_profile_can_save(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    page::profile_can_save(unsafe { name.get() })
}

#[no_mangle]
pub extern "C" fn es_online_profile_move(
    ByValue(place): ByValue<ProfilePlace>,
    avatar: usize,
    color: usize,
    x: i32,
    y: i32,
    avatar_count: usize,
    color_count: usize,
) -> ProfileMove {
    page::profile_move(place, avatar, color, x, y, avatar_count, color_count)
}

#[repr(C)]
pub struct KeyActionView {
    kind: KeyActionKind,
    name: Label,
    details: Label,
}

impl From<&KeyActionInfo> for KeyActionView {
    fn from(action: &KeyActionInfo) -> Self {
        Self {
            kind: action.kind,
            name: action.name.into(),
            details: action.details.into(),
        }
    }
}

type AddAction = unsafe extern "C" fn(out: *mut c_void, action: *const KeyActionView);

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_key_actions(
    has_profile: bool,
    out: *mut c_void,
    add: AddAction,
) {
    for action in page::key_actions(has_profile) {
        let view = KeyActionView::from(&action);
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) }
    }
}

#[no_mangle]
pub extern "C" fn es_online_key_move(cursor: usize, y: i32, count: usize) -> usize {
    page::key_move(cursor, y, count)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_online_key_use(
    cleaned: Text,
    own_key: Text,
    has_profile: bool,
) -> KeyUse {
    // SAFETY: guaranteed by the caller
    let (cleaned, own_key) = unsafe { (cleaned.get(), own_key.get()) };
    page::key_use(cleaned, own_key, has_profile)
}

#[no_mangle]
pub extern "C" fn es_online_message(ByValue(message): ByValue<Message>) -> Label {
    page::message(message).into()
}
