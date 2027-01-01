//! The pure maths helpers of `Math` in C++.

use es_utils::math;

#[no_mangle]
pub extern "C" fn es_math_clamp(low: f32, high: f32, number: f32) -> f32 {
    math::clamp(low, high, number)
}

#[no_mangle]
pub extern "C" fn es_math_round(number: f32) -> f32 {
    math::round(number)
}

#[no_mangle]
pub extern "C" fn es_math_raster_size(size: f32) -> u32 {
    math::raster_size(size)
}

#[no_mangle]
pub extern "C" fn es_math_lerp(start: f32, end: f32, fraction: f32) -> f32 {
    math::lerp(start, end, fraction)
}

#[no_mangle]
pub extern "C" fn es_math_smooth_step(left: f32, right: f32, x: f32) -> f32 {
    math::smooth_step(left, right, x)
}

#[no_mangle]
pub extern "C" fn es_math_smoother_step(left: f32, right: f32, x: f32) -> f32 {
    math::smoother_step(left, right, x)
}

#[no_mangle]
pub extern "C" fn es_math_ease_out_cubic(time: f32) -> f32 {
    math::ease_out_cubic(time)
}

#[no_mangle]
pub extern "C" fn es_math_ease_out_quint(time: f32) -> f32 {
    math::ease_out_quint(time)
}

#[no_mangle]
pub extern "C" fn es_math_ease_out_expo(time: f32) -> f32 {
    math::ease_out_expo(time)
}

#[no_mangle]
pub extern "C" fn es_math_scroll_bounce(
    delay_time: f32,
    scroll_time: f32,
    current_time: f32,
    scroll_length: f32,
) -> f32 {
    math::scroll_bounce(delay_time, scroll_time, current_time, scroll_length)
}

#[no_mangle]
pub extern "C" fn es_math_scroll_loop(
    delay_time: f32,
    scroll_time: f32,
    current_time: f32,
    scroll_length: f32,
) -> f32 {
    math::scroll_loop(delay_time, scroll_time, current_time, scroll_length)
}
