//! The playlists of pictures and videos: M3U slideshows and animated GIF frames.

use crate::text::{sink, Append, Text};
use es_utils::playlist::{AnimatedGifPlaylist, M3uPlaylist};
use std::ffi::c_void;

/// # Safety
/// `file` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_m3u_playlist_new(file: Text) -> *mut M3uPlaylist {
    // SAFETY: guaranteed by the caller
    Box::into_raw(Box::new(M3uPlaylist::new(unsafe { file.get() })))
}

/// # Safety
/// `playlist` comes from [`es_m3u_playlist_new`], and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_m3u_playlist_next(
    playlist: *mut M3uPlaylist,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (playlist, mut out) = unsafe { (&mut *playlist, sink(out, append)) };
    out(playlist.next_item());
}

/// # Safety
/// `playlist` comes from [`es_m3u_playlist_new`].
#[no_mangle]
pub unsafe extern "C" fn es_m3u_playlist_delay(playlist: *const M3uPlaylist) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe { &*playlist }.delay()
}

/// # Safety
/// `playlist` comes from [`es_m3u_playlist_new`].
#[no_mangle]
pub unsafe extern "C" fn es_m3u_playlist_rotate_on_show(playlist: *const M3uPlaylist) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { &*playlist }.rotate_on_show()
}

/// # Safety
/// `playlist` comes from [`es_m3u_playlist_new`], or is null.
#[no_mangle]
pub unsafe extern "C" fn es_m3u_playlist_free(playlist: *mut M3uPlaylist) {
    // SAFETY: guaranteed by the caller
    if !playlist.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(playlist) });
    }
}

/// # Safety
/// `file` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_gif_playlist_new(
    file: Text,
    total_frames: i32,
    delay: i32,
) -> *mut AnimatedGifPlaylist {
    // SAFETY: guaranteed by the caller
    let file = unsafe { file.get() };
    Box::into_raw(Box::new(AnimatedGifPlaylist::new(
        file,
        total_frames,
        delay,
    )))
}

/// # Safety
/// `playlist` comes from [`es_gif_playlist_new`], and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gif_playlist_next(
    playlist: *mut AnimatedGifPlaylist,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (playlist, mut out) = unsafe { (&mut *playlist, sink(out, append)) };
    out(&playlist.next_item());
}

/// # Safety
/// `playlist` comes from [`es_gif_playlist_new`].
#[no_mangle]
pub unsafe extern "C" fn es_gif_playlist_delay(playlist: *const AnimatedGifPlaylist) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe { &*playlist }.delay()
}

/// # Safety
/// `playlist` comes from [`es_gif_playlist_new`].
#[no_mangle]
pub unsafe extern "C" fn es_gif_playlist_free(playlist: *mut AnimatedGifPlaylist) {
    // SAFETY: guaranteed by the caller
    if !playlist.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(playlist) });
    }
}
