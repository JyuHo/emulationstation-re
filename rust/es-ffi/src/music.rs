//! The background music: how loud it is, and the next song.

use crate::disk::cache;
use crate::text::{sink, Append, Text};
use es_utils::music::{self, Music};
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_music_volume(setting: i32) -> i32 {
    music::volume(setting)
}

/// Changes the volume after some milliseconds. False when it stays the same.
#[no_mangle]
pub extern "C" fn es_music_next_volume(
    volume: &mut f32,
    loudest: i32,
    is_video: bool,
    milliseconds: i32,
) -> bool {
    let next = music::next_volume(*volume, loudest, is_video, milliseconds);
    *volume = next.unwrap_or(*volume);
    next.is_some()
}

#[no_mangle]
pub extern "C" fn es_music_new() -> *mut Music {
    Box::into_raw(Box::default())
}

/// # Safety
/// `music` comes from `es_music_new` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_music_free(music: *mut Music) {
    if !music.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(music) });
    }
}

/// Looks for the songs of a folder. False if there is none.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_music_find(
    music: &mut Music,
    folder: Text,
    system: Option<&Text>,
    use_cache: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (folder, system) = unsafe { (folder.get(), system.map(|system| system.get())) };
    music.find(folder, system, use_cache.then(cache))
}

/// Gives the next song. `random` gives a number below the one it receives.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_music_choose(
    music: &Music,
    random: extern "C" fn(i32) -> i32,
    out: *mut c_void,
    append: Append,
) -> bool {
    let song = music.choose(|count| random(count as i32) as usize);
    if let Some(song) = song {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(song) };
    }
    song.is_some()
}

/// Forgets a song that cannot be played. False if it was the only one.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_music_drop(music: &mut Music, song: Text) -> bool {
    // SAFETY: guaranteed by the caller
    music.drop_song(unsafe { song.get() })
}

/// Remembers a song that plays, among `count` songs, or among those that were found when it is 0.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_music_remember(music: &mut Music, song: Text, count: usize) {
    let count = if count == 0 { music.count() } else { count };
    // SAFETY: guaranteed by the caller
    music.remember(unsafe { song.get() }, count);
}
