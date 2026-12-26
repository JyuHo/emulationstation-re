//! What the views show about the selected game.

use crate::text::{sink, Append, Text, Texts};
use es_utils::game_details::{self, Answer, Fact, MainPicture, BADGES, PICTURES};
use std::ffi::c_void;

#[repr(C)]
pub struct Badge {
    name: Text,
    fact: Fact,
    when: bool,
}

/// Gives a badge that a theme can show, or `false` after the last one.
#[no_mangle]
pub extern "C" fn es_game_badge(index: usize, out: &mut Badge) -> bool {
    let badge = BADGES.get(index);
    if let Some(badge) = badge {
        *out = Badge {
            name: badge.name.as_bytes().into(),
            fact: badge.fact,
            when: badge.when,
        };
    }
    badge.is_some()
}

#[no_mangle]
pub extern "C" fn es_game_badge_is_visible(when: bool, answer: Answer) -> bool {
    let badge = game_details::Badge { when, ..BADGES[0] };
    badge.is_visible(answer)
}

#[no_mangle]
pub extern "C" fn es_game_service(
    is_on: bool,
    is_supported: bool,
    has_several: bool,
    has: bool,
) -> Answer {
    game_details::of_service(is_on, is_supported, has_several, has)
}

#[repr(C)]
pub struct Picture {
    name: Text,
    /// Those of the game to try
    ids: [u8; 3],
    count: usize,
}

/// Gives a picture that a theme can show, or `false` after the last one.
#[no_mangle]
pub extern "C" fn es_game_picture(index: usize, out: &mut Picture) -> bool {
    let picture = PICTURES.get(index);
    if let Some((name, wanted)) = picture {
        let mut ids = [0; 3];
        for (id, wanted) in ids.iter_mut().zip(*wanted) {
            *id = *wanted as u8;
        }
        *out = Picture {
            name: name.as_bytes().into(),
            ids,
            count: wanted.len(),
        };
    }
    picture.is_some()
}

#[no_mangle]
pub extern "C" fn es_game_main_picture(is_video_view: bool, shows_thumbnail: bool) -> MainPicture {
    game_details::main_picture(is_video_view, shows_thumbnail)
}

/// Gives the first games of a folder.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_folder_games(names: Texts, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (names, mut out) = unsafe { (names.get(), sink(out, append)) };
    out(&game_details::folder_games(names.into_iter()));
}

/// Gives the files to try for the part of the theme for one game, one by call of `add`.
///
/// # Safety
/// The texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_extras_files(
    folder: Text,
    stem: Text,
    crc: Text,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (folder, stem, crc) = unsafe { (folder.get(), stem.get(), crc.get()) };
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for file in game_details::extras_files(folder, stem, crc) {
        add(&file);
    }
}

/// Gives the places of the names of the texts.
///
/// # Safety
/// `heights` and `places` have `count` elements.
#[no_mangle]
pub unsafe extern "C" fn es_game_label_places(
    screen: &[f32; 2],
    heights: *const f32,
    places: *mut [f32; 2],
    count: usize,
) {
    if count == 0 {
        return;
    }
    // SAFETY: guaranteed by the caller
    let heights = unsafe { std::slice::from_raw_parts(heights, count) };
    // SAFETY: guaranteed by the caller
    let places = unsafe { std::slice::from_raw_parts_mut(places, count) };
    places.copy_from_slice(&game_details::label_places(*screen, heights));
}

#[no_mangle]
pub extern "C" fn es_game_value_width(screen: &[f32; 2], label_width: f32) -> f32 {
    game_details::value_width(*screen, label_width)
}
