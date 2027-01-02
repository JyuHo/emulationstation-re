//! Downloads the games and the BIOS files of `RomM`, and removes what ES leaves of a game.

use crate::romm_server::RommHost;
use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::romm_bios;
use es_utils::romm_bios_files::{self as bios, Outcome, Wanted};
use es_utils::romm_game_files as files;
use std::ffi::c_void;
use std::sync::atomic::AtomicBool;

/// Downloads a game with its medias, and waits for the end. False with what to tell the player.
///
/// # Safety
/// The path is valid, `follow` accepts `follower`, and `append` accepts `out`. `cancel` can be null.
#[no_mangle]
pub unsafe extern "C" fn es_romm_game_download(
    host: &RommHost,
    path: Text,
    cancel: Option<&AtomicBool>,
    follower: *mut c_void,
    follow: unsafe extern "C" fn(*mut c_void, percent: i32, bytes: i64),
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let mut progress = |percent, bytes| unsafe { follow(follower, percent, bytes) };
    // SAFETY: guaranteed by the caller
    let result = files::download(host, unsafe { path.get() }, cancel, &mut progress);
    if let Err(error) = &result {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(error) };
    }
    result.is_ok()
}

/// Keeps that a game comes from `RomM`.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_game_downloaded(host: &RommHost, path: Text) {
    // SAFETY: guaranteed by the caller
    files::tell_downloaded(host, unsafe { path.get() });
}

/// Moves the medias of a game from the cache to its system. The medias are their places in the list, or -1 for the image
/// of the game.
///
/// # Safety
/// The path is valid, and both functions accept `game`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_game_place_medias(
    host: &RommHost,
    path: Text,
    game: *mut c_void,
    save_as: unsafe extern "C" fn(*mut c_void, media: i32, extension: Text, *mut c_void, Append),
    keep: unsafe extern "C" fn(*mut c_void, media: i32, file: Text),
) {
    let number = |media: Option<usize>| media.map_or(-1, |media| media as i32);
    let save_as = |media, extension: &[u8]| {
        let mut file = Vec::new();
        let out = (&raw mut file).cast();
        // SAFETY: guaranteed by the caller, and `append_to_vec` accepts a vector
        unsafe { save_as(game, number(media), extension.into(), out, append_to_vec) };
        file
    };
    // SAFETY: guaranteed by the caller
    let mut keep = |media, file: &[u8]| unsafe { keep(game, number(media), file.into()) };
    // SAFETY: guaranteed by the caller
    files::place_medias(host, unsafe { path.get() }, &save_as, &mut keep);
}

/// Before ES removes the files of a game: removes the ones that ES does not find.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_game_before_removal(host: &RommHost, path: Text) {
    // SAFETY: guaranteed by the caller
    files::before_removal(host, unsafe { path.get() });
}

/// Once it did. True if the game is offered again.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_game_after_removal(host: &RommHost, path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    files::after_removal(host, unsafe { path.get() })
}

/// Downloads the BIOS files that miss for a system, or for all of them if it is empty. `follow` is told of each file.
///
/// # Safety
/// The system is valid, and `follow` accepts `follower`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_download_missing(
    host: &RommHost,
    system: Text,
    has_report: bool,
    follower: *mut c_void,
    follow: unsafe extern "C" fn(*mut c_void, file: Text),
) -> Outcome {
    // SAFETY: guaranteed by the caller
    let system = unsafe { system.get() };
    let wanted = Wanted::Missing { system, has_report };
    // SAFETY: guaranteed by the caller
    bios::download(host, wanted, &mut |file| unsafe {
        follow(follower, file.into());
    })
}

/// Downloads all the BIOS files of the server.
///
/// # Safety
/// `follow` accepts `follower`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_download_all(
    host: &RommHost,
    follower: *mut c_void,
    follow: unsafe extern "C" fn(*mut c_void, file: Text),
) -> Outcome {
    // SAFETY: guaranteed by the caller
    bios::download(host, Wanted::All, &mut |file| unsafe {
        follow(follower, file.into());
    })
}

/// How many BIOS files the server has.
#[no_mangle]
pub extern "C" fn es_romm_bios_count(host: &RommHost) -> usize {
    bios::count(host)
}

/// Whether to look for the BIOS files before a game starts. `is_on` is the choice of the player.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_must_check(
    host: &RommHost,
    game: Text,
    system: Text,
    is_on: bool,
    has_report: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (game, system) = unsafe { (game.get(), system.get()) };
    bios::must_check(host, game, system, is_on, has_report)
}

/// The BIOS files of this game were checked: the next launch does not do it again.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_bios_checked(game: Text) {
    // SAFETY: guaranteed by the caller
    romm_bios::mark_launch_checked(unsafe { game.get() });
}
