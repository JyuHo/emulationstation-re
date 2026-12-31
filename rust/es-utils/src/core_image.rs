//! The decisions around reading pictures: the fast path of PNG, the frame of an animation, the
//! box filter that shrinks a picture and the bounds that stb needs.
//!
//! stb, SDL_image and the files stay in C++ (`ImageIOStb.cpp`, `ImageIO.cpp`).

use crate::pictures::{self, Limit, Pair};

/// Area average (box filter) of an RGBA32 image into a smaller one, as FreeImage's `FILTER_BOX` did.
/// The rows of `src` are `src_pitch` bytes apart; both images are `width * height * 4` bytes.
#[allow(clippy::too_many_arguments)]
pub fn downscale_box(
    src: &[u8],
    src_pitch: usize,
    src_width: usize,
    src_height: usize,
    dst: &mut [u8],
    dst_width: usize,
    dst_height: usize,
) {
    for dy in 0..dst_height {
        let y0 = dy * src_height / dst_height;
        let y1 = (y0 + 1).max(((dy + 1) * src_height).div_ceil(dst_height));

        for dx in 0..dst_width {
            let x0 = dx * src_width / dst_width;
            let x1 = (x0 + 1).max(((dx + 1) * src_width).div_ceil(dst_width));

            let mut sum = [0u64; 4];
            for y in y0..y1.min(src_height) {
                let row = y * src_pitch;
                for x in x0..x1.min(src_width) {
                    let pixel = &src[row + x * 4..row + x * 4 + 4];
                    for channel in 0..4 {
                        sum[channel] += u64::from(pixel[channel]);
                    }
                }
            }

            let count = ((y1.min(src_height) - y0) * (x1.min(src_width) - x0)) as u64;
            let out = &mut dst[(dy * dst_width + dx) * 4..(dy * dst_width + dx) * 4 + 4];
            for channel in 0..4 {
                out[channel] = ((sum[channel] + count / 2) / count) as u8;
            }
        }
    }
}

/// The bounds that `ImageIOStb::resizeRgba` checks before calling stb, so that its `int` and
/// destination stride arguments are valid.
pub fn can_resize_stb(
    src_width: usize,
    src_height: usize,
    src_pitch: usize,
    dst_width: usize,
    dst_height: usize,
) -> bool {
    let max_stride = i32::MAX as usize;
    if src_width == 0
        || src_height == 0
        || dst_width == 0
        || dst_height == 0
        || src_width > max_stride / 4
        || dst_width > max_stride / 4
        || src_pitch > max_stride
    {
        return false;
    }
    let destination_stride = dst_width * 4;
    destination_stride <= max_stride && dst_height <= usize::MAX / destination_stride
}

/// The size limit of the stb fast path of PNG: stbi loads with an `int` length.
pub fn png_size_ok(size: usize) -> bool {
    size <= i32::MAX as usize
}

/// Whether stb can be asked for this source size (it reads an `int` width and `int` stride).
pub fn png_source_ok(width: i32, height: i32) -> bool {
    width > 0 && height > 0 && width <= i32::MAX / 4
}

/// What the PNG fast path keeps of the picture in memory.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PngPlan {
    pub width: i32,
    pub height: i32,
    pub resized: bool,
}

/// Checks the source size, shrinks it as `ImageIO::getDecodedSize` does, and checks that the
/// destination has a valid size. None when stb or the allocation limits refuse it.
pub fn png_plan(
    source_width: i32,
    source_height: i32,
    limit: Option<Limit>,
    screen: Pair<i32>,
) -> Option<PngPlan> {
    if !png_source_ok(source_width, source_height) {
        return None;
    }
    let target = match limit {
        None => (source_width, source_height),
        Some(limit) => pictures::kept_size((source_width, source_height), limit, screen),
    };
    if target.0 <= 0 || target.1 <= 0 || target.0 > i32::MAX / 4 {
        return None;
    }
    let row_bytes = usize::try_from(target.0).ok()?.checked_mul(4)?;
    if usize::try_from(target.1).ok()? > usize::MAX / row_bytes {
        return None;
    }
    Some(PngPlan {
        width: target.0,
        height: target.1,
        resized: target != (source_width, source_height),
    })
}

/// What `ImageIO::loadFromMemoryRGBA32` does with a frame of an animation.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum AnimationStep {
    /// No frame was asked for: go directly to the single-image loader.
    NotRequested,
    /// The animation loaded and has this frame.
    UseFrame,
    /// The animation could not be loaded: seek back and load the single image.
    RetrySingle,
    /// The animation loaded but has no such frame: nothing can be read.
    MissingFrame,
}

pub fn animation_step(sub_index: i32, animation_loaded: bool, frame_count: i32) -> AnimationStep {
    if sub_index < 0 {
        return AnimationStep::NotRequested;
    }
    if !animation_loaded {
        return AnimationStep::RetrySingle;
    }
    if sub_index < frame_count {
        AnimationStep::UseFrame
    } else {
        AnimationStep::MissingFrame
    }
}

/// Whether the PNG fast path is tried before SDL_image (only when no animation frame is asked).
pub fn try_png_fast_path(sub_index: i32) -> bool {
    sub_index < 0
}

/// What `ImageIO::getMultiBitmapInformation` reports for an animation.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MultiBitmapPlan {
    pub total_frames: i32,
    pub frame_time: i32,
    pub has_animation: bool,
}

pub fn multi_bitmap_plan(frame_count: i32, first_delay: i32) -> MultiBitmapPlan {
    if frame_count > 1 {
        let frame_time = if first_delay <= 0 { 100 } else { first_delay };
        MultiBitmapPlan {
            total_frames: frame_count,
            frame_time,
            has_animation: true,
        }
    } else {
        MultiBitmapPlan {
            total_frames: 1,
            frame_time: 0,
            has_animation: false,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_box_filter_averages_blocks_with_rounding() {
        // 2x2 -> 1x1: the average of the four pixels, rounded to nearest.
        let src = [
            0, 0, 0, 0, 255, 0, 0, 255, //
            0, 255, 0, 128, 0, 0, 255, 255,
        ];
        let mut dst = [0u8; 4];
        downscale_box(&src, 8, 2, 2, &mut dst, 1, 1);
        // sums: (255,255,255,638) / 4 = (63,63,63,159) after +2: (257,257,257,640)/4 -> 64,64,64,160?
        // rounded: (255 + 2) / 4 = 64; alpha (0+255+128+255=638 +2)/4 = 160.
        assert_eq!(dst, [64, 64, 64, 160]);

        // A 3x1 strip into 1x1 averages all three.
        let strip = [10, 20, 30, 40, 20, 30, 40, 50, 30, 40, 50, 60];
        let mut one = [0u8; 4];
        downscale_box(&strip, 12, 3, 1, &mut one, 1, 1);
        assert_eq!(one, [20, 30, 40, 50]);

        // A 3x2 into 2x2: each destination pixel takes a range of source pixels.
        let mut out = [0u8; 16];
        downscale_box(&strip, 12, 3, 1, &mut out[..8], 2, 1);
        // dy 0: y0=0, y1=1; dx 0: x0=0, x1=max(1, (3+1)/2=2) -> avg pixels 0,1 = 15,25,35,45
        // dx 1: x0=1*3/2=1, x1=max(2, (2*3+1)/2=3) -> pixels 1,2 = 25,35,45,55
        assert_eq!(&out[..8], &[15, 25, 35, 45, 25, 35, 45, 55]);
    }

    #[test]
    fn the_box_filter_honours_the_source_pitch_and_ignores_padding() {
        // 1x2 source with 8 bytes of pitch and garbage after each pixel.
        let src = [
            10, 20, 30, 40, 200, 200, 200, 200, //
            30, 40, 50, 60, 200, 200, 200, 200,
        ];
        let mut dst = [0u8; 4];
        downscale_box(&src, 8, 1, 2, &mut dst, 1, 1);
        assert_eq!(dst, [20, 30, 40, 50]);
    }

    #[test]
    fn stb_resize_bounds_reject_overflowing_sizes() {
        let max = i32::MAX as usize;
        assert!(can_resize_stb(2, 2, 8, 1, 1));
        assert!(can_resize_stb(4, 4, 16, 2, 2));

        // A zero side refuses.
        assert!(!can_resize_stb(0, 2, 0, 1, 1));
        assert!(!can_resize_stb(2, 0, 8, 1, 1));
        assert!(!can_resize_stb(2, 2, 8, 0, 1));
        assert!(!can_resize_stb(2, 2, 8, 1, 0));

        // A stride over INT_MAX refuses; exactly INT_MAX is accepted.
        assert!(!can_resize_stb(2, 2, max + 1, 1, 1));
        assert!(can_resize_stb(2, 2, max, 1, 1));

        // Widths over INT_MAX / 4 refuse; exactly INT_MAX / 4 is accepted for the width check.
        assert!(!can_resize_stb(max / 4 + 1, 1, 4, 1, 1));
        assert!(!can_resize_stb(1, 1, 4, max / 4 + 1, 1));
        assert!(can_resize_stb(max / 4, 1, max / 4 * 4, max / 4, 1));

        // dst_height must fit in a usize divided by the destination stride; on 64 bits this passes
        // unless the destination stride is huge, which is already refused, so check a huge height.
        assert!(!can_resize_stb(1, 1, 4, 1, usize::MAX));
    }

    #[test]
    fn png_sizes_and_plans_follow_the_old_checks() {
        assert!(png_size_ok(0));
        assert!(png_size_ok(i32::MAX as usize));
        assert!(!png_size_ok(i32::MAX as usize + 1));

        assert!(png_source_ok(2, 2));
        assert!(!png_source_ok(0, 2));
        assert!(!png_source_ok(2, 0));
        assert!(!png_source_ok(-1, 2));
        assert!(!png_source_ok(i32::MAX / 4 + 1, 1));
        assert!(png_source_ok(i32::MAX / 4, 1));

        let screen = (1920, 1080);
        let whole = |width, height| Limit {
            size: (width, height),
            covers: false,
        };

        // No limit: untouched.
        assert_eq!(
            png_plan(400, 200, None, screen),
            Some(PngPlan {
                width: 400,
                height: 200,
                resized: false
            })
        );
        // Limit shrinks and reports the resize, like getDecodedSize.
        assert_eq!(
            png_plan(400, 200, Some(whole(100.0, 100.0)), screen),
            Some(PngPlan {
                width: 100,
                height: 50,
                resized: true
            })
        );
        // Invalid source sizes return None before computing the target.
        assert_eq!(png_plan(0, 200, None, screen), None);
        assert_eq!(png_plan(400, -1, None, screen), None);
        assert_eq!(png_plan(i32::MAX / 4 + 1, 1, None, screen), None);
        // An empty limit leaves the size unchanged, as getDecodedSize did.
        assert_eq!(
            png_plan(400, 200, Some(whole(0.0, 0.0)), screen),
            Some(PngPlan {
                width: 400,
                height: 200,
                resized: false
            })
        );
        // Very wide image whose kept size is refused if the target width exceeds INT_MAX/4:
        // kept_size never grows an image, so the source check is the one that refuses above;
        // a huge limit still keeps the source size.
        assert_eq!(
            png_plan(i32::MAX / 4, 1, Some(whole(1.0e9, 1.0e9)), screen),
            Some(PngPlan {
                width: i32::MAX / 4,
                height: 1,
                resized: false
            })
        );
    }

    #[test]
    fn the_animation_step_matches_the_sdl_image_flow() {
        assert_eq!(animation_step(-1, false, 0), AnimationStep::NotRequested);
        assert_eq!(animation_step(-5, true, 3), AnimationStep::NotRequested);
        // sub >= 0 and no animation loaded: seek back and read the single image.
        assert_eq!(animation_step(0, false, 0), AnimationStep::RetrySingle);
        assert_eq!(animation_step(2, false, 5), AnimationStep::RetrySingle);
        // Loaded animation: sub < count is a frame.
        assert_eq!(animation_step(0, true, 1), AnimationStep::UseFrame);
        assert_eq!(animation_step(2, true, 3), AnimationStep::UseFrame);
        // sub == count or more is missing: no single image fallback.
        assert_eq!(animation_step(1, true, 1), AnimationStep::MissingFrame);
        assert_eq!(animation_step(3, true, 3), AnimationStep::MissingFrame);
        assert_eq!(animation_step(0, true, 0), AnimationStep::MissingFrame);
        assert_eq!(animation_step(0, true, -1), AnimationStep::MissingFrame);
    }

    #[test]
    fn only_a_single_image_uses_the_png_fast_path() {
        for sub in [-2, -1] {
            assert!(try_png_fast_path(sub));
        }
        for sub in [0, 1, 42] {
            assert!(!try_png_fast_path(sub));
        }
    }

    #[test]
    fn multi_bitmap_information_follows_count_and_delay() {
        assert_eq!(
            multi_bitmap_plan(0, 0),
            MultiBitmapPlan {
                total_frames: 1,
                frame_time: 0,
                has_animation: false
            }
        );
        assert_eq!(
            multi_bitmap_plan(1, 500),
            MultiBitmapPlan {
                total_frames: 1,
                frame_time: 0,
                has_animation: false
            }
        );
        assert_eq!(
            multi_bitmap_plan(3, 250),
            MultiBitmapPlan {
                total_frames: 3,
                frame_time: 250,
                has_animation: true
            }
        );
        // A null or zero/negative delay becomes 100 ms.
        for delay in [0, -1, -1000] {
            assert_eq!(
                multi_bitmap_plan(2, delay),
                MultiBitmapPlan {
                    total_frames: 2,
                    frame_time: 100,
                    has_animation: true
                }
            );
        }
    }
}
