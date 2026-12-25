//! The mix of the music and of the sounds, on the thread of SDL.

use crate::list::List;
use es_utils::sound::{self, Fade};

/// The samples to play, that C++ lends for the time of the call.
///
/// # Safety
/// `samples` points to `count` samples that nothing else uses during `'a`.
unsafe fn output<'a>(samples: *mut f32, count: usize) -> &'a mut [f32] {
    if count == 0 {
        return &mut [];
    }
    // SAFETY: guaranteed by the caller
    unsafe { std::slice::from_raw_parts_mut(samples, count) }
}

#[no_mangle]
pub extern "C" fn es_sound_start(milliseconds: i32) -> Fade {
    Fade::start(milliseconds)
}

#[no_mangle]
pub extern "C" fn es_sound_stop(fade: &mut Fade, milliseconds: i32) {
    fade.stop(milliseconds);
}

/// Adds the music to `out`. False once it has ended.
///
/// # Safety
/// `out` points to `count` samples, the list is valid and is not a part of them.
#[no_mangle]
pub unsafe extern "C" fn es_sound_add_music(
    out: *mut f32,
    count: usize,
    music: List<f32>,
    volume: f32,
    fade: &mut Fade,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (out, music) = unsafe { (output(out, count), music.get()) };
    sound::add_music(out, music, volume, fade)
}

/// Adds what follows `position` in a sound to `out`, and gives the new position.
///
/// # Safety
/// `out` points to `count` samples, the list is valid and is not a part of them.
#[no_mangle]
pub unsafe extern "C" fn es_sound_add(
    out: *mut f32,
    count: usize,
    sound: List<f32>,
    position: usize,
) -> usize {
    // SAFETY: guaranteed by the caller
    let (out, sound) = unsafe { (output(out, count), sound.get()) };
    sound::add_sound(out, sound, position)
}

/// # Safety
/// `out` points to `count` samples.
#[no_mangle]
pub unsafe extern "C" fn es_sound_limit(out: *mut f32, count: usize) {
    // SAFETY: guaranteed by the caller
    sound::limit(unsafe { output(out, count) });
}

#[no_mangle]
pub extern "C" fn es_sound_volume(setting: i32) -> f32 {
    sound::volume(setting)
}
