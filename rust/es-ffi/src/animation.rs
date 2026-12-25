//! The animations of the themes.

use es_utils::animation::{self, Progress, Rules};
use es_utils::theme::storyboard::Easing;

/// `EsAnimationRules` of `es_rust.h`.
#[repr(C)]
pub struct RulesData {
    duration: i32,
    repeat: i32,
    auto_reverse: bool,
    easing: u8,
}

/// `EsAnimationProgress` of `es_rust.h`.
#[repr(C)]
pub struct ProgressData {
    time: i32,
    repeats: i32,
    is_reversed: bool,
}

/// Moves an animation, and tells how far it is. False once it is over.
#[no_mangle]
pub extern "C" fn es_animation_update(
    progress: &mut ProgressData,
    rules: &RulesData,
    elapsed: i32,
    value: &mut f32,
) -> bool {
    let mut current = Progress {
        time: progress.time,
        repeats: progress.repeats,
        is_reversed: progress.is_reversed,
    };
    let rules = Rules {
        duration: rules.duration,
        repeat: rules.repeat,
        auto_reverse: rules.auto_reverse,
        easing: Easing::from_number(rules.easing),
    };
    let shown = current.update(elapsed, &rules);
    *value = shown.value;
    *progress = ProgressData {
        time: current.time,
        repeats: current.repeats,
        is_reversed: current.is_reversed,
    };
    !shown.is_ended
}

#[no_mangle]
pub extern "C" fn es_color_mix(first: u32, second: u32, percent: f32) -> u32 {
    animation::mix_colors(first, second, percent)
}
