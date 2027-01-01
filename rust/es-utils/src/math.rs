//! The maths of the components: limits, whole pixels, interpolation and easing.

/// `Math::min` of C++: the second value when they cannot be compared.
fn min(a: f32, b: f32) -> f32 {
    if a < b {
        a
    } else {
        b
    }
}

/// `Math::max` of C++: the second value when they cannot be compared.
fn max(a: f32, b: f32) -> f32 {
    if a > b {
        a
    } else {
        b
    }
}

/// `Math::clamp(min, max, number)`: `max(min(number, max), min)`.
pub fn clamp(low: f32, high: f32, number: f32) -> f32 {
    max(min(number, high), low)
}

/// `Math::round`: `(float)(int)(number + 0.5)`, where 0.5 is a double.
pub fn round(number: f32) -> f32 {
    crate::geometry::round(number) as f32
}

/// The size at which a texture is rasterized: an absolute size, NaN gives 0 and large values are capped.
pub fn raster_size(size: f32) -> u32 {
    const MAX_SIZE: f32 = 65536.0;
    let size = size.abs();
    if size < 0.5 || size.is_nan() {
        return 0;
    }
    if size >= MAX_SIZE {
        MAX_SIZE as u32
    } else {
        size.round() as u32
    }
}

pub fn lerp(start: f32, end: f32, fraction: f32) -> f32 {
    start + ((end - start) * clamp(0.0, 1.0, fraction))
}

pub fn smooth_step(left: f32, right: f32, x: f32) -> f32 {
    let x = clamp(0.0, 1.0, (x - left) / (right - left));
    x * x * (3.0 - (2.0 * x))
}

pub fn smoother_step(left: f32, right: f32, x: f32) -> f32 {
    let x = clamp(0.0, 1.0, (x - left) / (right - left));
    x * x * x * (x * ((x * 6.0) - 15.0) + 10.0)
}

/// Fast, then slower; it stops a little before the end, as the C++ code did.
pub fn ease_out_cubic(time: f32) -> f32 {
    crate::animation::ease_out_cubic(time)
}

pub fn ease_out_quint(time: f32) -> f32 {
    let fraction = (1.0 - f64::from(1.0 - time).powf(5.0)) as f32;
    finish_ease(fraction)
}

pub fn ease_out_expo(time: f32) -> f32 {
    let fraction = if time == 1.0 {
        1.0
    } else {
        let exponent = f64::from(-10.0 * time);
        (1.0 - 2.0f64.powf(exponent)) as f32
    };
    finish_ease(fraction)
}

fn finish_ease(fraction: f32) -> f32 {
    let value = lerp(0.0, 1.01, fraction);
    if value >= 1.0 {
        1.0
    } else {
        value
    }
}

/// `Math::Scroll::bounce`: wait, move forward, wait, move back, then wait again. Times in milliseconds.
pub fn scroll_bounce(
    delay_time: f32,
    scroll_time: f32,
    current_time: f32,
    scroll_length: f32,
) -> f32 {
    if current_time < delay_time {
        0.0
    } else if current_time < (delay_time + scroll_time) {
        let fraction = (current_time - delay_time) / scroll_time;
        lerp(0.0, scroll_length, smoother_step(0.0, 1.0, fraction))
    } else if current_time < (delay_time + scroll_time + delay_time) {
        scroll_length
    } else if current_time < (delay_time + scroll_time + delay_time + scroll_time) {
        let fraction = (current_time - delay_time - scroll_time - delay_time) / scroll_time;
        lerp(scroll_length, 0.0, smoother_step(0.0, 1.0, fraction))
    } else {
        0.0
    }
}

/// `Math::Scroll::loop`: wait, move forward, then snap back. Times in milliseconds.
pub fn scroll_loop(
    delay_time: f32,
    scroll_time: f32,
    current_time: f32,
    scroll_length: f32,
) -> f32 {
    if current_time < delay_time {
        0.0
    } else if current_time < (delay_time + scroll_time) {
        let fraction = (current_time - delay_time) / scroll_time;
        lerp(0.0, scroll_length, fraction)
    } else {
        0.0
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn limits_and_rounding() {
        assert_eq!(clamp(1.0, 9.0, 5.0), 5.0);
        assert_eq!(clamp(1.0, 9.0, 0.0), 1.0);
        assert_eq!(clamp(1.0, 9.0, 16.0), 9.0);
        assert_eq!(clamp(0.0, 1.0, f32::NAN), 1.0);
        assert_eq!(round(0.5), 1.0);
        assert_eq!(round(1.5), 2.0);
        assert_eq!(round(-1.5), -1.0);
        assert_eq!(round(127.5), 128.0);
    }

    #[test]
    fn raster_sizes() {
        assert_eq!(raster_size(128.0), 128);
        assert_eq!(raster_size(127.6), 128);
        assert_eq!(raster_size(127.4), 127);
        assert_eq!(raster_size(-64.0), 64);
        assert_eq!(raster_size(0.4), 0);
        assert_eq!(raster_size(f32::NAN), 0);
        assert_eq!(raster_size(f32::INFINITY), 65536);
        assert_eq!(raster_size(-1e30), 65536);
    }

    #[test]
    fn interpolations() {
        assert_eq!(lerp(0.0, 10.0, 0.25), 2.5);
        assert_eq!(lerp(0.0, 10.0, -1.0), 0.0);
        assert_eq!(lerp(0.0, 10.0, 2.0), 10.0);
        assert_eq!(smooth_step(0.0, 1.0, 0.5), 0.5);
        assert_eq!(smoother_step(0.0, 1.0, 0.5), 0.5);
        assert_eq!(smooth_step(0.0, 1.0, 0.0), 0.0);
        assert_eq!(smoother_step(0.0, 1.0, 1.0), 1.0);
    }

    #[test]
    fn easings() {
        assert_eq!(ease_out_cubic(0.0), 0.0);
        assert_eq!(ease_out_cubic(1.0), 1.0);
        assert_eq!(ease_out_quint(0.0), 0.0);
        assert_eq!(ease_out_quint(1.0), 1.0);
        assert_eq!(ease_out_expo(0.0), 0.0);
        assert_eq!(ease_out_expo(1.0), 1.0);
        assert!(ease_out_cubic(0.5) > 0.8);
        assert!(ease_out_quint(0.5) > ease_out_cubic(0.5));
    }

    #[test]
    fn scrolling() {
        assert_eq!(scroll_loop(10.0, 20.0, 5.0, 100.0), 0.0);
        assert_eq!(scroll_loop(10.0, 20.0, 20.0, 100.0), 50.0);
        assert_eq!(scroll_loop(10.0, 20.0, 30.0, 100.0), 0.0);
        assert_eq!(scroll_loop(10.0, 20.0, 40.0, 100.0), 0.0);
        assert_eq!(scroll_bounce(10.0, 20.0, 5.0, 100.0), 0.0);
        assert_eq!(scroll_bounce(10.0, 20.0, 20.0, 100.0), 50.0);
        assert_eq!(scroll_bounce(10.0, 20.0, 30.0, 100.0), 100.0);
        assert_eq!(scroll_bounce(10.0, 20.0, 40.0, 100.0), 100.0);
        assert_eq!(scroll_bounce(10.0, 20.0, 50.0, 100.0), 50.0);
        assert_eq!(scroll_bounce(10.0, 20.0, 70.0, 100.0), 0.0);
    }
}
