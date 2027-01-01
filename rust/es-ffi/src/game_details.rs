//! What the views show about the selected game.

use crate::text::{sink, Append, ByValue, Text, Texts};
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
pub extern "C" fn es_game_badge_is_visible(when: bool, ByValue(answer): ByValue<Answer>) -> bool {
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

/// `EsFolderPictureFlags` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct FolderPictureFlags {
    has_video: bool,
    video_shows_snapshots: bool,
    has_thumbs: bool,
    is_video_view: bool,
    has_thumbnail: bool,
    thumbnail_has_image: bool,
}

/// `EsFolderPicturePlan` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct FolderPicturePlan {
    uses_video: bool,
    video_grid: bool,
    video_before_picture: bool,
    set_thumbnail: bool,
    set_image_main: bool,
}

#[no_mangle]
pub extern "C" fn es_folder_picture_plan(flags: &FolderPictureFlags) -> FolderPicturePlan {
    let plan = game_details::folder_pictures(&game_details::FolderPictureFlags {
        has_video: flags.has_video,
        video_shows_snapshots: flags.video_shows_snapshots,
        has_thumbs: flags.has_thumbs,
        is_video_view: flags.is_video_view,
        has_thumbnail: flags.has_thumbnail,
        thumbnail_has_image: flags.thumbnail_has_image,
    });
    FolderPicturePlan {
        uses_video: plan.uses_video,
        video_grid: plan.video_grid,
        video_before_picture: plan.video_before_picture,
        set_thumbnail: plan.set_thumbnail,
        set_image_main: plan.set_image_main,
    }
}

/// Gives the cells of the grid of the pictures of a folder, in their order, and returns their number (at most 6).
///
/// # Safety
/// `cells` has room for 6 cells.
#[no_mangle]
pub unsafe extern "C" fn es_folder_grid_cells(count: usize, cells: *mut [i32; 2]) -> usize {
    let found = game_details::folder_grid_cells(count);
    // SAFETY: guaranteed by the caller, there are never more than 6
    unsafe { std::ptr::copy_nonoverlapping(found.as_ptr(), cells, found.len()) };
    found.len()
}

/// Gives the size of a cell of the grid of the pictures of a folder.
///
/// # Safety
/// `target` and `size` have two numbers.
#[no_mangle]
pub unsafe extern "C" fn es_folder_grid_cell_size(target: &[f32; 2], size: &mut [f32; 2]) {
    *size = game_details::folder_grid_cell_size(*target);
}

#[no_mangle]
pub extern "C" fn es_game_launch_media(
    video: bool,
    image: bool,
    thumbnail: bool,
) -> game_details::LaunchMedia {
    game_details::launch_media(video, image, thumbnail)
}

/// `EsGameMediaHost` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct MediaHost {
    context: *mut c_void,
    is_preloaded: unsafe extern "C" fn(*mut c_void) -> bool,
    path_non_empty: unsafe extern "C" fn(*mut c_void) -> bool,
    exists: unsafe extern "C" fn(*mut c_void) -> bool,
}

struct MediaCallbacks<'a> {
    host: &'a MediaHost,
}

// SAFETY of the calls: the functions only use the context, in the order of the rule.
impl game_details::MediaProbe for MediaCallbacks<'_> {
    fn is_preloaded(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_preloaded)(self.host.context) }
    }
    fn path_non_empty(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.path_non_empty)(self.host.context) }
    }
    fn exists(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.exists)(self.host.context) }
    }
}

/// Whether a metadata that can hold a file has one.
///
/// # Safety
/// `host` is valid, and its functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_game_media_exists(host: &MediaHost) -> bool {
    game_details::media_exists(&MediaCallbacks { host })
}

/// `EsGameSaveStateHost` of `es_rust_ui_views.h`.
#[repr(C)]
pub struct SaveStateFactHost {
    context: *mut c_void,
    is_enabled: unsafe extern "C" fn(*mut c_void) -> bool,
    has_saves: unsafe extern "C" fn(*mut c_void) -> bool,
}

struct SaveStateFactCallbacks<'a> {
    host: &'a SaveStateFactHost,
}

// SAFETY of the calls: the functions only use the context.
impl game_details::SaveStateFactProbe for SaveStateFactCallbacks<'_> {
    fn is_enabled(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.is_enabled)(self.host.context) }
    }
    fn has_saves(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.has_saves)(self.host.context) }
    }
}

/// What is known of the saved states of a game.
///
/// # Safety
/// `host` is valid, and its functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_game_save_state_fact(host: &SaveStateFactHost) -> Answer {
    game_details::save_states_answer(&SaveStateFactCallbacks { host })
}

#[no_mangle]
pub extern "C" fn es_game_has_several_systems(is_collection: bool, is_game_system: bool) -> bool {
    game_details::has_several_systems(is_collection, is_game_system)
}

/// Gives a metadata text, or the unknown text when it is empty.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_value_or_unknown(
    value: Text,
    unknown: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (value, unknown) = unsafe { (value.get(), unknown.get()) };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(game_details::value_or_unknown(value, unknown));
}

/// Gives the text that tells whether a game is a favorite.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_favorite_text(
    favorite: bool,
    yes: Text,
    no: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (yes, no) = unsafe { (yes.get(), no.get()) };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(game_details::favorite_text(favorite, yes, no));
}

/// Gives how many can play, in one digit when the theme asks for it.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_players_text(
    value: Text,
    single_digit: bool,
    unknown: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (value, unknown) = unsafe { (value.get(), unknown.get()) };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&game_details::players_text(value, single_digit, unknown));
}
