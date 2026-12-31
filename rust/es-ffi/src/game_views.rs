//! The views of the lists of games.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::game_views::{self, Kind, Transition, View, Wanted};
use es_utils::metadata::Id;
use std::ffi::c_void;

/// `EsGameView` of `es_rust_views.h`.
#[repr(C)]
pub struct GameView {
    name: Text,
    base: Text,
}

/// `EsGameViewWanted` of `es_rust_views.h`.
#[repr(C)]
pub struct GameViewWanted {
    everywhere: Text,
    here: Text,
    default: Text,
}

/// `EsGameViewChoice` of `es_rust_views.h`.
#[repr(C)]
pub struct GameViewChoice {
    name: Text,
    kind: Kind,
    has_common_grid: bool,
    looks_for_videos: bool,
    looks_for_thumbnails: bool,
}

/// The view of a system. Its name is one of those that are wanted.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_view_choose(
    views: List<GameView>,
    wanted: &GameViewWanted,
) -> GameViewChoice {
    // SAFETY: guaranteed by the caller
    let views = unsafe { views.get() }.iter().map(|view| unsafe {
        View {
            name: view.name.get(),
            base: view.base.get(),
        }
    });
    // SAFETY: guaranteed by the caller
    let wanted = unsafe {
        Wanted {
            everywhere: wanted.everywhere.get(),
            here: wanted.here.get(),
            default: wanted.default.get(),
        }
    };
    let choice = game_views::choose(&views.collect::<Vec<_>>(), &wanted);
    GameViewChoice {
        name: choice.name.into(),
        kind: choice.kind,
        has_common_grid: choice.has_common_grid,
        looks_for_videos: choice.looks_for_videos,
        looks_for_thumbnails: choice.looks_for_thumbnails,
    }
}

/// How a view replaces another one.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_view_transition(
    chosen: Text,
    of_theme: Text,
    is_instant: bool,
) -> Transition {
    // SAFETY: guaranteed by the caller
    let (chosen, of_theme) = unsafe { (chosen.get(), of_theme.get()) };
    game_views::transition(chosen, of_theme, is_instant)
}

/// By how many places the lists turn, so that this one is in the middle.
#[no_mangle]
pub extern "C" fn es_game_lists_turn(current: i32, count: i32) -> i32 {
    game_views::turn(current, count)
}

/// Gives the pictures to try for a game, and returns their number.
///
/// # Safety
/// `ids` has room for 3 numbers.
#[no_mangle]
pub unsafe extern "C" fn es_game_pictures(source: usize, is_video: bool, ids: *mut Id) -> usize {
    let pictures = if is_video {
        game_views::video_pictures(source)
    } else {
        game_views::tile_pictures(source)
    };
    // SAFETY: guaranteed by the caller, there are never more than 3
    unsafe { std::ptr::copy_nonoverlapping(pictures.as_ptr(), ids, pictures.len()) };
    pictures.len()
}

/// `EsViewFiles` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct ViewFiles {
    context: *mut c_void,
    count: unsafe extern "C" fn(*mut c_void) -> usize,
    has_video: unsafe extern "C" fn(*mut c_void, usize) -> bool,
    has_thumbnail: unsafe extern "C" fn(*mut c_void, usize) -> bool,
}

/// The view that a system gets when its games show videos or pictures.
///
/// # Safety
/// `files` is valid, and its functions accept its context and the places of its games.
#[no_mangle]
pub unsafe extern "C" fn es_game_view_find_kind(
    looks_for_videos: bool,
    looks_for_thumbnails: bool,
    otherwise: Kind,
    files: &ViewFiles,
) -> Kind {
    // SAFETY: guaranteed by the caller
    let count = if looks_for_videos || looks_for_thumbnails {
        // SAFETY: guaranteed above
        unsafe { (files.count)(files.context) }
    } else {
        0
    };
    game_views::find_kind(
        looks_for_videos,
        looks_for_thumbnails,
        otherwise,
        count,
        |index| {
            // SAFETY: guaranteed by the caller
            unsafe { (files.has_video)(files.context, index) }
        },
        |index| {
            // SAFETY: guaranteed by the caller
            unsafe { (files.has_thumbnail)(files.context, index) }
        },
    )
}

/// Gives how many can play, in one digit.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_most_players(value: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (value, mut out) = unsafe { (value.get(), sink(out, append)) };
    out(game_views::most_players(value));
}
