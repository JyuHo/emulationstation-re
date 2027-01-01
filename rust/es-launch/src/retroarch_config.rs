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

pub use crate::bezel::Cutout;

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
}
