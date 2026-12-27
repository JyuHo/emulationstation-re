// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (LibretroConfig), Copyright (c) 2026 The Batocera Team.

//! The files of `RetroArch`: lines of `key = "value"`, and the place that a decoration leaves for the game.

use es_utils::text::trim_line;

/// Keys keep their order and new ones are added at the end, so what the player changed in the menu survives.
#[derive(Default)]
pub struct Config {
    entries: Vec<(Vec<u8>, Vec<u8>)>,
}

/// The key and the value of a line, without its quotes
fn entry(line: &[u8]) -> Option<(&[u8], &[u8])> {
    let line = trim_line(line);
    let equal = line.iter().position(|&byte| byte == b'=')?;
    let key = trim_line(&line[..equal]);
    if key.is_empty() || key[0] == b'#' {
        return None;
    }
    match trim_line(&line[equal + 1..]) {
        [b'"', value @ .., b'"'] => Some((key, value)),
        value => Some((key, value)),
    }
}

impl Config {
    pub fn parse(text: &[u8]) -> Self {
        let mut config = Config::default();
        for (key, value) in text.split(|&byte| byte == b'\n').filter_map(entry) {
            config.set(key, value);
        }
        config
    }

    pub fn set(&mut self, key: impl AsRef<[u8]>, value: impl AsRef<[u8]>) {
        let (key, value) = (key.as_ref(), value.as_ref().to_vec());
        match self.entries.iter_mut().find(|(other, _)| other == key) {
            Some((_, old)) => *old = value,
            None => self.entries.push((key.to_vec(), value)),
        }
    }

    pub fn set_on(&mut self, key: &str, is_on: bool) {
        self.set(key, if is_on { "true" } else { "false" });
    }

    pub fn set_number(&mut self, key: &str, number: i32) {
        self.set(key, number.to_string());
    }

    pub fn remove(&mut self, key: &str) {
        self.entries.retain(|(other, _)| other != key.as_bytes());
    }

    pub fn remove_starting_with(&mut self, start: &str) {
        let start = start.as_bytes();
        self.entries.retain(|(key, _)| !key.starts_with(start));
    }

    pub fn to_text(&self) -> Vec<u8> {
        let lines = self.entries.iter();
        lines
            .flat_map(|(key, value)| [&key[..], b" = \"", value, b"\"\n"].concat())
            .collect()
    }
}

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

/// The number after `"key":`. None when it is not there, or too large.
fn number(text: &[u8], key: &str) -> Option<i32> {
    let name = format!("\"{key}\"");
    let start = text
        .windows(name.len())
        .position(|part| part == name.as_bytes())?;
    let after = &text[start..];
    let colon = after.iter().position(|&byte| byte == b':')?;
    let value = after[colon + 1..].trim_ascii_start();
    let sign = usize::from(matches!(value.first(), Some(b'+' | b'-')));
    let digits = value[sign..]
        .iter()
        .take_while(|byte| byte.is_ascii_digit());
    let value = &value[..sign + digits.count()];
    std::str::from_utf8(value).ok()?.parse().ok()
}

impl Cutout {
    /// Reads the `.info` of a decoration. None when it leaves no place for the game.
    pub fn parse(text: &[u8]) -> Option<Self> {
        let cutout = Cutout {
            width: number(text, "width")?,
            height: number(text, "height")?,
            left: number(text, "left")?,
            top: number(text, "top")?,
            right: number(text, "right")?,
            bottom: number(text, "bottom")?,
        };
        let has_room = |size: i32, before: i32, after: i32| {
            before >= 0 && after >= 0 && i64::from(size) > i64::from(before) + i64::from(after)
        };
        let is_usable = has_room(cutout.width, cutout.left, cutout.right)
            && has_room(cutout.height, cutout.top, cutout.bottom);
        is_usable.then_some(cutout)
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
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn keeps_the_order_of_the_keys() {
        let mut config = Config::parse(b"# c\nb = \"1\"\r\na=2\nb = 3\n = 4\ntext\nx_1 = \"\"\n");
        config.set("a", "5");
        config.set("new", "6");
        config.remove_starting_with("x_");
        assert_eq!(config.to_text(), b"b = \"3\"\na = \"5\"\nnew = \"6\"\n");
        config.remove("b");
        assert_eq!(config.to_text(), b"a = \"5\"\nnew = \"6\"\n");
    }

    #[test]
    fn place_of_the_game() {
        let text = br#"{ "width": 1920, "height":1080, "left": 240, "top": 0, "right": 240, "bottom": 0 }"#;
        let cutout = Cutout::parse(text).unwrap();
        let (x, y, width, height) = (160, 0, 960, 720);
        let viewport = Viewport {
            x,
            y,
            width,
            height,
        };
        assert_eq!(cutout.viewport(1280, 720), Some(viewport));
        assert_eq!(cutout.viewport(0, 720), None);
        assert_eq!(Cutout::parse(&text[..60]), None);
        assert_eq!(number(b"\"a\": 99999999999", "a"), None);
    }
}
