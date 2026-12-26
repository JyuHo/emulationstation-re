// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! Writes the configurations of the emulators that are INI or TOML files.

use crate::launch::Settings;
use es_utils::ini::Ini;
use std::fs;
use std::path::Path;

/// A text of TOML, with its quotes
fn quoted(text: &[u8]) -> Vec<u8> {
    let mut out = vec![b'"'];
    for &byte in text {
        if matches!(byte, b'"' | b'\\') {
            out.push(b'\\');
        }
        out.push(byte);
    }
    out.push(b'"');
    out
}

/// A file that is not there is empty
pub fn load(file: &Path) -> Ini {
    Ini::parse(&fs::read(file).unwrap_or_default())
}

/// The value of a key
pub enum Value {
    /// The player cannot change it
    Fixed(&'static str),
    /// What the player chose for an option, or its usual value
    Chosen(&'static str, &'static str),
    /// An option that is on or off: "true" or "false"
    Switch(&'static str, bool),
    /// The same, written "True" or "False"
    Capital(&'static str, bool),
}

impl Value {
    pub fn text<'a>(&self, settings: &Settings<'a>) -> &'a [u8] {
        let text = match self {
            Value::Fixed(text) => text,
            Value::Chosen(option, usual) => return settings.text(option, usual),
            Value::Switch(option, usual) if settings.is_on(option, *usual) => "true",
            Value::Switch(..) => "false",
            Value::Capital(option, usual) if settings.is_on(option, *usual) => "True",
            Value::Capital(..) => "False",
        };
        text.as_bytes()
    }
}

/// A section of a file, to set several of its keys
pub struct Section<'a> {
    ini: &'a mut Ini,
    name: &'a str,
}

/// An empty name is for the keys before the first section
pub fn section<'a>(ini: &'a mut Ini, name: &'a str) -> Section<'a> {
    Section { ini, name }
}

impl Section<'_> {
    pub fn set(&mut self, key: &str, value: impl AsRef<[u8]>) -> &mut Self {
        let (section, key) = (self.name.as_bytes(), key.as_bytes());
        self.ini.set(section, key, value.as_ref());
        self
    }

    /// Writes the key once more, for the emulators that read several values
    pub fn add(&mut self, key: &str, value: impl AsRef<[u8]>) -> &mut Self {
        let (section, key) = (self.name.as_bytes(), key.as_bytes());
        self.ini.add(section, key, value.as_ref());
        self
    }

    /// Writes a text as TOML wants it
    pub fn set_text(&mut self, key: &str, text: impl AsRef<[u8]>) -> &mut Self {
        self.set(key, quoted(text.as_ref()))
    }

    pub fn set_all(&mut self, settings: &Settings, keys: &[(&str, Value)]) -> &mut Self {
        for (key, value) in keys {
            self.set(key, value.text(settings));
        }
        self
    }

    pub fn set_on(&mut self, key: &str, is_on: bool) -> &mut Self {
        self.set(key, if is_on { "true" } else { "false" })
    }

    pub fn set_number(&mut self, key: &str, number: i32) -> &mut Self {
        self.set(key, number.to_string())
    }

    pub fn remove(&mut self, key: &str) -> &mut Self {
        self.ini.remove(self.name.as_bytes(), key.as_bytes());
        self
    }
}

/// A value as the emulators made with Qt write it: without the second key, they would put their own back
pub fn set_qt(ini: &mut Ini, section: &str, key: &str, value: impl AsRef<[u8]>) {
    let (section, default) = (section.as_bytes(), format!("{key}\\default"));
    ini.set(section, key.as_bytes(), value.as_ref());
    ini.set(section, default.as_bytes(), b"false");
}

pub fn set_qt_on(ini: &mut Ini, section: &str, key: &str, is_on: bool) {
    set_qt(ini, section, key, if is_on { "true" } else { "false" });
}

/// Sets the keys that the player gives in ES as "`<start><section>.<key>`"
pub fn set_keys(ini: &mut Ini, settings: &Settings, start: &str) {
    for (name, value) in settings.starting_with(start) {
        let dot = name.iter().position(|c| *c == b'.');
        let parts = dot.map(|dot| (&name[..dot], &name[dot + 1..]));
        if let Some((section @ [_, ..], key @ [_, ..])) = parts {
            ini.set(section, key, value);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn texts_of_toml_have_quotes() {
        let mut ini = Ini::parse(b"[a]\nold = 1\n");
        section(&mut ini, "a")
            .remove("old")
            .set_text("text", r#"C:\"x""#)
            .set_on("on", true)
            .set_number("number", -1);
        section(&mut ini, "").set("first", "1");
        let expected = "first = 1\n\n[a]\ntext = \"C:\\\\\\\"x\\\"\"\non = true\nnumber = -1\n";
        assert_eq!(ini.to_text(), expected.as_bytes());
    }
}
