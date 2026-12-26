//! The playing of the videos. VLC and the drawing stay in C++.

use crate::text::{sink, Append, Text};
use es_utils::video::{self, Effect, Interruption, Playback, Start, View};
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_video_interruption(video: &mut Playback, view: &View) -> Interruption {
    video.interruption(*view)
}

#[no_mangle]
pub extern "C" fn es_video_start(video: &mut Playback, delay: u32, now: u32) -> Start {
    video.start(delay, now)
}

#[no_mangle]
pub extern "C" fn es_video_is_due(video: &mut Playback, now: u32) -> bool {
    video.is_due(now)
}

#[no_mangle]
pub extern "C" fn es_video_settle(video: &mut Playback) {
    video.settle();
}

#[no_mangle]
pub extern "C" fn es_video_started(video: &mut Playback, has_delay: bool) {
    video.started(has_delay);
}

#[no_mangle]
pub extern "C" fn es_video_advance(video: &mut Playback, elapsed: i32) {
    video.advance(elapsed);
}

#[no_mangle]
pub extern "C" fn es_video_effect_scale(effect: Effect, fade: f32) -> f32 {
    video::effect_scale(effect, fade)
}

#[no_mangle]
pub extern "C" fn es_video_snapshot_opacity(fade: f32, own: u8, has_storyboard: bool) -> f32 {
    video::snapshot_opacity(fade, own, has_storyboard)
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_video_subtitles(
    game: Text,
    system: Text,
    end: i32,
    is_always: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&video::subtitles(game.get(), system.get(), end, is_always)) };
}
