// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! The transparent part of a decoration picture, from the Batocera `.info` next to it, and the pixels of the
//! overlays of the standalone emulators.

use es_utils::overlay_pixels::premultiplied_pixel;
use std::os::raw::c_long;

/// The size of a decoration, and the width of its borders around the game
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Cutout {
    pub width: i32,
    pub height: i32,
    pub left: i32,
    pub top: i32,
    pub right: i32,
    pub bottom: i32,
}

/// The place of the game on the screen
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Viewport {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
}

/// The text after `"key":`, or nothing when either is missing.
fn value_after_key<'a>(text: &'a [u8], key: &str) -> Option<&'a [u8]> {
    let name = format!("\"{key}\"");
    let start = text
        .windows(name.len())
        .position(|part| part == name.as_bytes())?;
    let after = &text[start + name.len()..];
    let colon = after.iter().position(|&byte| byte == b':')?;
    Some(&after[colon + 1..])
}

/// The number after `"key":`, for RetroArch. None when it is not there or too large for an `int`.
fn strict_number(text: &[u8], key: &str) -> Option<i32> {
    let value = value_after_key(text, key)?.trim_ascii_start();
    let sign = usize::from(matches!(value.first(), Some(b'+' | b'-')));
    let digits = value[sign..]
        .iter()
        .take_while(|byte| byte.is_ascii_digit());
    let value = &value[..sign + digits.count()];
    std::str::from_utf8(value).ok()?.parse().ok()
}

/// The number after `"key":` as the Wayland overlay read it: `std::strtol` then cast to `int`. A missing key
/// or colon gives `fallback`; anything else gives the digits at the start of the value (0 without one), and on
/// overflow the value of a C `long` (LONG_MIN or LONG_MAX) truncated to the low 32 bits.
fn lenient_number(text: &[u8], key: &str, fallback: i32) -> i32 {
    let Some(after) = value_after_key(text, key) else {
        return fallback;
    };
    // std::strtol stops at the first zero of the text
    let end = after
        .iter()
        .position(|&byte| byte == 0)
        .unwrap_or(after.len());
    let value = &after[..end];
    let start = value
        .iter()
        .position(|byte| !matches!(byte, b' ' | b'\t' | b'\n' | 0x0B | 0x0C | b'\r'))
        .unwrap_or(value.len());
    let rest = &value[start..];
    let (negative, digits) = match rest.split_first() {
        Some((b'-', rest)) => (true, rest),
        Some((b'+', rest)) => (false, rest),
        _ => (false, rest),
    };
    let limit = if negative {
        -(c_long::MIN as i128)
    } else {
        c_long::MAX as i128
    };
    let mut magnitude: i128 = 0;
    let mut overflow = false;
    for &digit in digits {
        if !digit.is_ascii_digit() {
            break;
        }
        let digit = i128::from(digit - b'0');
        if magnitude > (limit - digit) / 10 {
            overflow = true;
            break;
        }
        magnitude = magnitude * 10 + digit;
    }
    if overflow {
        let clamped: c_long = if negative { c_long::MIN } else { c_long::MAX };
        return clamped as i32;
    }
    let signed = if negative { -magnitude } else { magnitude };
    let clamped = signed.clamp(c_long::MIN as i128, c_long::MAX as i128) as c_long;
    clamped as i32
}

impl Cutout {
    /// Reads the `.info` of a decoration for RetroArch. None when it leaves no place for the game.
    pub fn parse(text: &[u8]) -> Option<Self> {
        let cutout = Cutout {
            width: strict_number(text, "width")?,
            height: strict_number(text, "height")?,
            left: strict_number(text, "left")?,
            top: strict_number(text, "top")?,
            right: strict_number(text, "right")?,
            bottom: strict_number(text, "bottom")?,
        };
        let has_room = |size: i32, before: i32, after: i32| {
            before >= 0 && after >= 0 && i64::from(size) > i64::from(before) + i64::from(after)
        };
        let is_usable = has_room(cutout.width, cutout.left, cutout.right)
            && has_room(cutout.height, cutout.top, cutout.bottom);
        is_usable.then_some(cutout)
    }

    /// Reads the `.info` of a decoration for the Wayland overlay. Unlike `parse` (RetroArch), missing values keep
    /// the defaults of Batocera and a number follows `std::strtol` then the cast to `int` that the old code did.
    pub fn from_info(text: &[u8]) -> Self {
        const DEFAULTS: Cutout = Cutout {
            width: 1920,
            height: 1080,
            left: 240,
            top: 0,
            right: 240,
            bottom: 0,
        };
        Cutout {
            width: lenient_number(text, "width", DEFAULTS.width),
            height: lenient_number(text, "height", DEFAULTS.height),
            left: lenient_number(text, "left", DEFAULTS.left),
            top: lenient_number(text, "top", DEFAULTS.top),
            right: lenient_number(text, "right", DEFAULTS.right),
            bottom: lenient_number(text, "bottom", DEFAULTS.bottom),
        }
    }

    /// Where the game goes when the decoration fills the screen. None when the size of the screen is not known.
    pub fn viewport(&self, screen_width: i32, screen_height: i32) -> Option<Viewport> {
        if screen_width <= 0 || screen_height <= 0 {
            return None;
        }
        let scale_x = f64::from(screen_width) / f64::from(self.width);
        let scale_y = f64::from(screen_height) / f64::from(self.height);
        #[allow(clippy::cast_possible_truncation)] // never larger than the screen
        let scaled = |size: i32, scale: f64| (f64::from(size) * scale).round() as i32;
        Some(Viewport {
            x: scaled(self.left, scale_x),
            y: scaled(self.top, scale_y),
            width: scaled(self.width - self.left - self.right, scale_x),
            height: scaled(self.height - self.top - self.bottom, scale_y),
        })
    }

    /// Fills the pixels of the Wayland overlay from a picture (RGBA, the top row first), scaling it so that the
    /// cutout covers the screen and cropping what falls outside. Every pixel is premultiplied by its alpha. This
    /// aspect-preserving cutout crop is specific to Wayland; X11 uses `overlay_pixels::fill_native` instead.
    pub fn fill_overlay(
        &self,
        picture: &[u8],
        picture_size: (i32, i32),
        output: &mut [u8],
        size: (i32, i32),
    ) {
        let (picture_width, picture_height) = picture_size;
        let (width, height) = size;
        if picture_width <= 0
            || picture_height <= 0
            || width <= 0
            || height <= 0
            || output.is_empty()
        {
            return;
        }
        let (width_usize, height_usize) = (width as usize, height as usize);
        let game_width = self.width.wrapping_sub(self.left).wrapping_sub(self.right);
        let game_height = self.height.wrapping_sub(self.top).wrapping_sub(self.bottom);
        if game_width <= 0 || game_height <= 0 {
            output.fill(0);
            return;
        }

        let fill_height =
            i64::from(width) * i64::from(game_height) > i64::from(height) * i64::from(game_width);
        let scale = if fill_height {
            f64::from(height) / f64::from(game_height)
        } else {
            f64::from(width) / f64::from(game_width)
        };
        let offset_x =
            (f64::from(width) - f64::from(game_width) * scale) / 2.0 - f64::from(self.left) * scale;
        let offset_y = (f64::from(height) - f64::from(game_height) * scale) / 2.0
            - f64::from(self.top) * scale;
        let picture_width_usize = picture_width as usize;

        for (y, row) in output
            .chunks_exact_mut(width_usize * 4)
            .take(height_usize)
            .enumerate()
        {
            let image_y = (y as f64 - offset_y) / scale;
            for (x, pixel) in row.chunks_exact_mut(4).enumerate() {
                let image_x = (x as f64 - offset_x) / scale;
                let source = if image_x < 0.0
                    || image_y < 0.0
                    || image_x >= f64::from(picture_width)
                    || image_y >= f64::from(picture_height)
                {
                    [0, 0, 0, 0]
                } else {
                    let source_x = image_x as usize;
                    let source_y = image_y as usize;
                    let place = (source_y * picture_width_usize + source_x) * 4;
                    match picture.get(place..place + 4) {
                        Some(&[red, green, blue, alpha]) => {
                            premultiplied_pixel(red, green, blue, alpha)
                        }
                        _ => [0, 0, 0, 0],
                    }
                };
                pixel.copy_from_slice(&source);
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn place_of_the_game() {
        let text = br#"{ "width": 1920, "height":1080, "left": 240, "top": 0, "right": 240, "bottom": 0 }"#;
        let cutout = Cutout::parse(text).unwrap();
        let viewport = Viewport {
            x: 160,
            y: 0,
            width: 960,
            height: 720,
        };
        assert_eq!(cutout.viewport(1280, 720), Some(viewport));
        assert_eq!(cutout.viewport(0, 720), None);
        assert_eq!(Cutout::parse(&text[..60]), None);
        assert_eq!(strict_number(b"\"a\": 99999999999", "a"), None);
        assert_eq!(strict_number(b"\"a\": +5", "a"), Some(5));
        assert_eq!(strict_number(b"\"a\": 5.5", "a"), Some(5));
        assert_eq!(strict_number(b"\"a\": -", "a"), None);
        assert_eq!(strict_number(b"\"a\": 2147483648", "a"), None);
    }

    #[test]
    fn the_wayland_info_keeps_its_defaults() {
        let cutout = Cutout::from_info(b"");
        assert_eq!(
            cutout,
            Cutout {
                width: 1920,
                height: 1080,
                left: 240,
                top: 0,
                right: 240,
                bottom: 0,
            }
        );
        let cutout = Cutout::from_info(
            b"{\"width\": 100, \"height\": +50x, \"left\": -1, \"top\":   +2, \"right\": -, \"bottom\": 7}",
        );
        assert_eq!(
            cutout,
            Cutout {
                width: 100,
                height: 50,
                left: -1,
                top: 2,
                right: 0,
                bottom: 7,
            }
        );
        // std::strtol saturates to LONG_MIN/LONG_MAX, whose width is the one of `long` on the target.
        let long_is_64 = c_long::BITS == 64;
        assert_eq!(
            lenient_number(b"\"a\": 2147483648", "a", 9),
            if long_is_64 { i32::MIN } else { i32::MAX }
        );
        assert_eq!(
            lenient_number(b"\"a\": 4294967296", "a", 9),
            if long_is_64 { 0 } else { i32::MAX }
        );
        assert_eq!(
            lenient_number(b"\"a\": 99999999999", "a", 9),
            if long_is_64 { 1_215_752_191 } else { i32::MAX }
        );
        assert_eq!(
            lenient_number(b"\"a\": -99999999999", "a", 9),
            if long_is_64 { -1_215_752_191 } else { i32::MIN }
        );
        assert_eq!(
            lenient_number(format!("\"a\": {}", "9".repeat(30)).as_bytes(), "a", 9),
            if long_is_64 { -1 } else { i32::MAX }
        );
        assert_eq!(
            lenient_number(format!("\"a\": -{}", "9".repeat(30)).as_bytes(), "a", 9),
            if long_is_64 { 0 } else { i32::MIN }
        );
        assert_eq!(lenient_number(b"\"a\": 12\0" as &[u8], "a", 9), 12);
        assert_eq!(lenient_number(b"\"a\": \0 12" as &[u8], "a", 9), 0);
        assert_eq!(lenient_number(b"\"b\": 1", "a", 9), 9);
    }

    #[test]
    fn the_wayland_overlay_crops_around_the_cutout() {
        // a 2x2 picture: red, green on top; blue, white below, with a half transparent white pixel
        let picture = [
            255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 128,
        ];
        let cutout = Cutout {
            width: 2,
            height: 2,
            left: 1,
            right: 0,
            top: 0,
            bottom: 1,
        };
        let mut output = [0xAA; 4 * 4 * 2];
        // the cutout is the first column of the first row: red, then green, then cropped
        cutout.fill_overlay(&picture, (2, 2), &mut output, (4, 2));
        let row = [0, 0, 255, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 0, 0, 0];
        assert_eq!(output.as_slice(), [row, row].concat().as_slice());

        let invalid = Cutout {
            width: 2,
            height: 2,
            left: 1,
            right: 1,
            top: 0,
            bottom: 0,
        };
        let mut output = [0xAA; 4 * 4];
        invalid.fill_overlay(&picture, (2, 2), &mut output, (2, 2));
        assert_eq!(output, [0; 16]);
    }
}
